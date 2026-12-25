#include "includes.hpp"
#include "SHARED/download/internal.hpp"

using namespace download;

static constexpr size_t STACK_SIZE = 128 * 1024;
static constexpr size_t STACK_ALIGN = 16 * 1024;
static constexpr unsigned ANSWER_POLL_US = 50 * 1000;
static constexpr uint64_t SPARE_DATA = 512ull * 1024 * 1024;
static constexpr uint64_t SPARE_DRIVE = 64ull * 1024 * 1024;
static constexpr uint64_t SMALL_FILE_MAX = 0xFFFFFFFFull;
static constexpr char STAGE_FOLDER[] = "downloads";
static constexpr char MARK_FILE[] = "list.txt";
static constexpr char WORKSHOP_FILE[] = "workshop.json";
static constexpr size_t WORKSHOP_MAX = 256 * 1024;
static constexpr int NAME_TRIES = 50;
static constexpr uint64_t STAT_BLOCK = 512;
static constexpr size_t FORGET_STACK = 64 * 1024;

struct job_t
{
    volatile int      lock;
    volatile bool     running;
    volatile bool     accepted;
    volatile bool     cancelled;
    volatile bool     keep;
    counters_t        counters;
    char              title_folder[64];
    download_fill_t   fill;
    download_status_t status;
    list_t            lists[DOWNLOAD_ITEMS_MAX];
    ScePthread        thread;
};

static job_t g_job = {};
static uint8_t* g_stacks[THREADS] = {};

bool download::begin_thread(ScePthread* thread, void* (*entry)(void*), const char* name, int slot)
{
    if (!g_stacks[slot])
        g_stacks[slot] = (uint8_t*)codx_malloc(STACK_SIZE + STACK_ALIGN);

    if (!g_stacks[slot])
        return false;

    void* const stack = (void*)(((uintptr_t)g_stacks[slot] + STACK_ALIGN - 1) & ~(uintptr_t)(STACK_ALIGN - 1));

    return thread_start_background(thread, entry, name, stack, STACK_SIZE);
}

static bool cancelled()
{
    return g_job.cancelled;
}

static void set_state(download_state state, download_error error = download_error::None)
{
    spin_lock(&g_job.lock);
    g_job.status.state = state;
    g_job.status.error = error;
    spin_unlock(&g_job.lock);
}

bool download_drive(const char* wanted, char* out, size_t size)
{
    drive_space_t space;
    const char* const names[] = { wanted, sandbox_is_external(wanted) && str_starts_with_nocase(wanted, "/mnt/") ? wanted + 4 : nullptr };

    for (const char* const name : names)
    {
        if (!name || !dir_exists(name))
            continue;

        drive_space(name, &space);

        if (!space.mounted)
            continue;

        str_copy(out, size, name);

        return true;
    }

    str_copy(out, size, wanted);

    return false;
}

static bool stage_path(const download_item_t& item, char* out, size_t size)
{
    return snprintf(out, size, "%s/%s/%s/%s_%s", g_job.status.drive, g_job.title_folder, STAGE_FOLDER, item.leaf, item.name) < (int)size;
}

static uint32_t list_mark(const list_t& list)
{
    uint32_t mark = (uint32_t)list.kind + 1;

    for (int i = 0; i < list.file_count; ++i)
    {
        const uint32_t part[2] = { fnv1a(list.files[i].name, strlen(list.files[i].name)), fnv1a(&list.files[i].size, sizeof(uint64_t)) };

        mark = (mark * 16777619u) ^ fnv1a(part, sizeof(part));
    }

    return mark;
}

static bool mark_matches(const char* stage, const list_t& list, bool write)
{
    char path[DOWNLOAD_PATH_SIZE];
    char wanted[16];
    char found[16] = "";
    size_t size = 0;

    snprintf(path, sizeof(path), "%s/%s", stage, MARK_FILE);
    snprintf(wanted, sizeof(wanted), "%08x", (unsigned)list_mark(list));

    if (write)
        return file_write(path, wanted, strlen(wanted));

    return file_read(path, found, sizeof(found) - 1, &size) && !strcmp(found, wanted);
}

static uint64_t find_kept(const download_item_t& item, list_t* list)
{
    char stage[DOWNLOAD_PATH_SIZE];
    uint64_t total = 0;

    if (!stage_path(item, stage, sizeof(stage)) || !dir_exists(stage) || !mark_matches(stage, *list, false))
        return 0;

    for (int i = 0; i < list->file_count; ++i)
    {
        file_t& file = list->files[i];
        char path[DOWNLOAD_PATH_SIZE + 256];
        SceKernelStat info;

        if (file.folder || snprintf(path, sizeof(path), "%s/%s", stage, file.name) >= (int)sizeof(path) || sceKernelStat(path, &info) != SCE_OK)
            continue;

        if (parts_read(path, &file))
        {
            for (uint32_t part = 0; part < file.part_count; ++part)
                total += file.parts[part] ? part_length(file, part) : 0;

            continue;
        }

        const uint64_t stored = (uint64_t)info.st_blocks * STAT_BLOCK;

        file.kept = (uint64_t)info.st_size < file.size ? (uint64_t)info.st_size : file.size;
        total += stored < file.kept ? stored : file.kept;
    }

    return total;
}

static download_error look()
{
    download_status_t& status = g_job.status;
    int count = 0;
    download_item_t items[DOWNLOAD_ITEMS_MAX] = {};
    download_error error = g_job.fill(items, &count, cancelled);

    spin_lock(&g_job.lock);
    memcpy(status.items, items, sizeof(items));
    status.item_count = count;
    spin_unlock(&g_job.lock);

    if (error != download_error::None)
        return error;

    http_t* const http = http_create(cancelled);

    if (!http)
        return download_error::Memory;

    char drive[SANDBOX_PATH_SIZE];
    const bool present = download_drive(status.drive, drive, sizeof(drive));
    uint64_t size = 0;
    uint64_t kept = 0;
    uint64_t largest = 0;

    spin_lock(&g_job.lock);
    str_copy(status.drive, sizeof(status.drive), drive);
    spin_unlock(&g_job.lock);

    for (int i = 0; i < count && error == download_error::None; ++i)
    {
        error = find_list(http, &items[i], &g_job.lists[i], cancelled);

        if (error != download_error::None)
        {
            if (i && error != download_error::Cancelled)
            {
                log_warning("download", "%s is left out, it could not be found", items[i].title);
                error = download_error::None;
                count = i;
            }

            break;
        }

        size += items[i].size;
        kept += find_kept(items[i], &g_job.lists[i]);

        for (int j = 0; j < g_job.lists[i].file_count; ++j)
            if (!g_job.lists[i].files[j].folder && g_job.lists[i].files[j].size > largest)
                largest = g_job.lists[i].files[j].size;
    }

    http_free(http);

    if (error == download_error::None)
        log_info("download", "found %s: %d download(s), %llu KB", items[0].title, count, (unsigned long long)(size >> 10));

    drive_space_t space = {};
    const bool known = present && drive_space(drive, &space);
    const uint64_t spare = sandbox_is_external(drive) ? SPARE_DRIVE : SPARE_DATA;

    spin_lock(&g_job.lock);
    memcpy(status.items, items, sizeof(items));
    status.item_count = count;
    status.size = size;
    status.needed = (size > kept ? size - kept : 0) + spare;
    status.available = space.available;
    status.available_known = known;
    spin_unlock(&g_job.lock);

    if (error != download_error::None)
        return error;

    if (!present)
        return download_error::NoDrive;

    if (known && space.small_files && largest > SMALL_FILE_MAX)
        return download_error::BigFiles;

    if (known && space.available < status.needed)
        return download_error::NoSpace;

    return download_error::None;
}

static bool make_folders(const char* stage, const list_t& list)
{
    char path[DOWNLOAD_PATH_SIZE + 256];

    for (int i = 0; i < list.file_count; ++i)
    {
        const file_t& file = list.files[i];

        if (file.folder)
            continue;

        if (snprintf(path, sizeof(path), "%s/%s", stage, file.name) >= (int)sizeof(path))
            return false;

        char* const slash = strrchr(path, '/');

        *slash = 0;

        if (!dir_exists(path) && !dir_make_all(path))
            return false;

        *slash = '/';

        if (!file.size && !file_write(path, "", 0))
            return false;
    }

    return true;
}

static bool all_there(const char* stage, const list_t& list)
{
    char path[DOWNLOAD_PATH_SIZE + 256];

    for (int i = 0; i < list.file_count; ++i)
    {
        const file_t& file = list.files[i];
        uint64_t size = 0;

        if (file.folder)
            continue;

        if (snprintf(path, sizeof(path), "%s/%s", stage, file.name) >= (int)sizeof(path) || !file_size(path, &size) || size != file.size)
        {
            log_warning("download", "%s has the wrong size, %llu instead of %llu", file.name, (unsigned long long)size, (unsigned long long)file.size);
            return false;
        }
    }

    return true;
}

static void name_inside(const char* stage, download_item_t* item, char* out, size_t size)
{
    char path[DOWNLOAD_PATH_SIZE];
    char key[64];
    char name[DOWNLOAD_NAME_SIZE] = "";
    char type[32] = "";
    size_t length = 0;

    snprintf(path, sizeof(path), "%s/%s", stage, WORKSHOP_FILE);

    uint8_t* const text = file_read_all(path, WORKSHOP_MAX, &length);

    if (!text)
        return;

    json_t json;

    json_init(&json, (const char*)text, length);

    if (json_object(&json))
    {
        while (json_member(&json, key, sizeof(key)))
        {
            const bool read = !strcmp(key, "FolderName") ? json_string(&json, name, sizeof(name)) : !strcmp(key, "Type") && json_string(&json, type, sizeof(type));

            if (!read && !json_skip(&json))
                break;
        }
    }

    codx_free(text);

    for (int i = 0; i < item->kind_count; ++i)
        if (!strcasecmp(item->kinds[i].type, type))
            str_copy(item->leaf, sizeof(item->leaf), item->kinds[i].leaf);

    if (download_safe_name(name) && !strchr(name, '/'))
        str_copy(out, size, name);
}

static download_error put_in_place(download_item_t* item, const char* stage)
{
    char parent[DOWNLOAD_PATH_SIZE];
    char target[DOWNLOAD_PATH_SIZE];
    char mark[DOWNLOAD_PATH_SIZE + 16];
    char base[DOWNLOAD_NAME_SIZE];

    str_copy(base, sizeof(base), item->folder[0] ? item->folder : item->name);

    if (item->named_inside)
        name_inside(stage, item, base, sizeof(base));

    snprintf(mark, sizeof(mark), "%s/%s", stage, MARK_FILE);
    snprintf(parent, sizeof(parent), "%s/%s/%s", g_job.status.drive, g_job.title_folder, item->leaf);

    if (!dir_exists(parent) && !dir_make_all(parent))
        return download_error::Write;

    for (int i = 1; i <= NAME_TRIES; ++i)
    {
        if (i == 1)
            str_copy(item->folder, sizeof(item->folder), base);
        else
            snprintf(item->folder, sizeof(item->folder), "%.56s (%d)", base, i);

        if (snprintf(target, sizeof(target), "%s/%s", parent, item->folder) >= (int)sizeof(target))
            return download_error::Write;

        if (dir_exists(target) && sceKernelRmdir(target) != SCE_OK)
            continue;

        file_remove(mark);

        const int result = sceKernelRename(stage, target);

        if (result == SCE_OK)
        {
            log_info("download", "%s is in %s", item->name, target);
            return download_error::None;
        }

        log_warning("download", "%s could not be moved to %s: 0x%08X", stage, target, (unsigned)result);

        return download_error::Write;
    }

    return download_error::Write;
}

static download_error fetch_item(int index)
{
    download_item_t item = g_job.status.items[index];
    list_t& list = g_job.lists[index];
    char stage[DOWNLOAD_PATH_SIZE];

    if (!stage_path(item, stage, sizeof(stage)))
        return download_error::Write;

    if (dir_exists(stage) && !mark_matches(stage, list, false))
        remove_folder(stage);

    if ((!dir_exists(stage) && !dir_make_all(stage)) || !mark_matches(stage, list, true) || !make_folders(stage, list))
        return download_error::Write;

    download_error error = fetch_all(list, stage, &g_job.counters, cancelled);

    if (error == download_error::None && !all_there(stage, list))
        error = download_error::Damaged;

    if (error == download_error::None)
        error = put_in_place(&item, stage);

    if ((error == download_error::Cancelled && !g_job.keep) || error == download_error::Damaged)
        remove_folder(stage);

    spin_lock(&g_job.lock);
    g_job.status.items[index] = item;
    spin_unlock(&g_job.lock);

    return error;
}

static void* job_thread(void*)
{
    download_error error = look();

    if (error == download_error::None && !cancelled())
    {
        set_state(download_state::Asking);

        while (!g_job.accepted && !cancelled())
            sceKernelUsleep(ANSWER_POLL_US);

        if (!cancelled())
            set_state(download_state::Running);

        for (int i = 0; i < g_job.status.item_count && error == download_error::None && !cancelled(); ++i)
        {
            spin_lock(&g_job.lock);
            g_job.status.item = i;
            spin_unlock(&g_job.lock);
            error = fetch_item(i);
        }
    }

    if (cancelled())
        error = download_error::Cancelled;

    for (list_t& list : g_job.lists)
        list_free(&list);

    set_state(download_state::Ended, error);

    return nullptr;
}

bool download_start(const char* drive, const char* title_folder, download_fill_t fill)
{
    if (g_job.running)
        return false;

    memset(&g_job.status, 0, sizeof(g_job.status));
    str_copy(g_job.status.drive, sizeof(g_job.status.drive), drive);
    str_copy(g_job.title_folder, sizeof(g_job.title_folder), title_folder);
    g_job.fill = fill;
    g_job.accepted = false;
    g_job.cancelled = false;
    g_job.keep = false;
    g_job.counters = {};
    g_job.status.state = download_state::Looking;
    g_job.running = true;

    if (begin_thread(&g_job.thread, job_thread, "codx_download", 0))
        return true;

    g_job.running = false;
    g_job.status.state = download_state::Idle;

    return false;
}

void download_accept()
{
    g_job.accepted = true;
}

void download_cancel()
{
    if (!g_job.running)
        return;

    g_job.keep = false;
    g_job.cancelled = true;
}

void download_pause()
{
    if (!g_job.running || g_job.cancelled)
        return;

    g_job.keep = true;
    __sync_synchronize();
    g_job.cancelled = true;
}

static bool kept_path(const char* root, const char* title_folder, const char* leaf, const char* name, char* out, size_t size)
{
    return snprintf(out, size, "%s/%s/%s/%s_%s", root, title_folder, STAGE_FOLDER, leaf, name) < (int)size && dir_exists(out);
}

bool download_kept(const char* title_folder, const char* leaf, const char* name, char* drive, size_t size)
{
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int count = sandbox_roots(roots, SANDBOX_ROOT_COUNT);
    char path[DOWNLOAD_PATH_SIZE];

    for (int i = 0; i < count; ++i)
        if (kept_path(roots[i].path, title_folder, leaf, name, path, sizeof(path)))
            return str_copy(drive, size, roots[i].path) > 0;

    return false;
}

static void* forget_thread(void* user)
{
    char* const path = (char*)user;

    remove_folder(path);
    codx_free(path);

    return nullptr;
}

void download_forget(const char* title_folder, const char* leaf, const char* name)
{
    char drive[SANDBOX_PATH_SIZE];

    if (!name || !name[0] || !download_safe_name(name) || !download_kept(title_folder, leaf, name, drive, sizeof(drive)))
        return;

    char stage[DOWNLOAD_PATH_SIZE];
    char* const old = (char*)codx_malloc(DOWNLOAD_PATH_SIZE + 8);

    if (!old)
        return;

    kept_path(drive, title_folder, leaf, name, stage, sizeof(stage));
    snprintf(old, DOWNLOAD_PATH_SIZE + 8, "%s.old", stage);

    ScePthread thread;

    if (sceKernelRename(stage, old) != SCE_OK || !thread_start(&thread, forget_thread, "codx_download_old", FORGET_STACK, true))
        codx_free(old);
}

void download_status(download_status_t* out)
{
    spin_lock(&g_job.lock);
    *out = g_job.status;
    spin_unlock(&g_job.lock);
    out->done = g_job.counters.done;
    out->fetched = g_job.counters.fetched;
    out->received = g_job.counters.received;
    out->written = g_job.counters.written;
}

bool download_active()
{
    return g_job.running;
}

bool download_finish()
{
    if (!g_job.running || g_job.status.state != download_state::Ended)
        return false;

    scePthreadJoin(g_job.thread, nullptr);
    g_job.running = false;
    g_job.status.state = download_state::Idle;

    return true;
}
