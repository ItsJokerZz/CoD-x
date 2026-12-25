#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr int PLACES_MAX = 32;
static constexpr uint64_t PLACE_KEEP_US = 30ull * 1000 * 1000;
static constexpr uint64_t LOOK_EVERY_US = 30ull * 1000 * 1000;
static constexpr int FILES_MAX = 4096;
static constexpr int FILES_START = 64;
static constexpr int DEPTH_MAX = 6;
static constexpr size_t FILE_NAME_SIZE = 232;
static constexpr size_t ROW_EXTRA = SHA1_SIZE * 2 + 40;
static constexpr size_t HASH_STEP = 1024 * 1024;
static constexpr char MAPS_URL[] = "/usermaps/";
static constexpr char MODS_URL[] = "/mods/";
static constexpr char PC_LIST_FILE[] = "manifest.json";
static constexpr char WORKSHOP_FILE[] = "workshop.json";

enum class place_state_t : uint8_t
{
    Asked,
    Missing,
    Found
};

struct place_t
{
    char          name[64];
    char          path[SANDBOX_PATH_SIZE + 64];
    uint64_t      at;
    bool          mod;
    bool          pc;
    bool          used;
    place_state_t state;
};

struct shared_file_t
{
    char     name[FILE_NAME_SIZE];
    uint64_t size;
    uint8_t  sha1[SHA1_SIZE];
};

struct shared_list_t
{
    shared_file_t* files;
    int            count;
    int            capacity;
};

struct walk_t
{
    shared_list_t* list;
    const char*    root;
    char           rel[FILE_NAME_SIZE];
    int            depth;
};

struct hashing_t
{
    char          path[SANDBOX_PATH_SIZE + 64];
    shared_list_t list;
    int           file;
    int           fd;
    uint64_t      at;
    sha1_t        hash;
    uint8_t*      buffer;
    bool          finished;
};

static place_t g_places[PLACES_MAX] = {};
static volatile int g_lock = 0;
static hashing_t g_hashing = {};
static bool g_tried = false;
static uint64_t g_looked_at = 0;
static char g_checked_map[64] = "";
static bool g_checked_pc = false;
static volatile bool g_sharing = false;

static bool has_extension(const char* name, const char* extension)
{
    const size_t length = strlen(name);
    const size_t tail = strlen(extension);

    return length > tail && !strcasecmp(name + length - tail, extension);
}

static bool add_file_row(const char* name, bool is_dir, void* user)
{
    walk_t* const walk = (walk_t*)user;
    char path[SANDBOX_PATH_SIZE + 64 + FILE_NAME_SIZE];
    char rel[FILE_NAME_SIZE];

    if (name[0] == '.' || strpbrk(name, "\"\\") || has_extension(name, ".dll") || has_extension(name, ".exe"))
        return true;

    if (snprintf(rel, sizeof(rel), "%s%s%s", walk->rel, walk->rel[0] ? "/" : "", name) >= (int)sizeof(rel) || snprintf(path, sizeof(path), "%s/%s", walk->root, rel) >= (int)sizeof(path))
        return true;

    if (is_dir)
    {
        if (walk->depth >= DEPTH_MAX)
            return true;

        walk_t inner = { walk->list, walk->root, "", walk->depth + 1 };

        str_copy(inner.rel, sizeof(inner.rel), rel);
        dir_each(path, add_file_row, &inner);

        return true;
    }

    shared_list_t* const list = walk->list;

    if (!strcmp(rel, DOWNLOAD_LIST_FILE) || !strcmp(rel, PC_LIST_FILE) || list->count >= FILES_MAX)
        return true;

    if (list->count == list->capacity)
    {
        const int next = list->capacity ? list->capacity * 2 : FILES_START;
        shared_file_t* const grown = (shared_file_t*)codx_realloc(list->files, sizeof(shared_file_t) * (size_t)next);

        if (!grown)
            return false;

        list->files = grown;
        list->capacity = next;
    }

    shared_file_t* const file = &list->files[list->count];

    memset(file, 0, sizeof(*file));
    str_copy(file->name, sizeof(file->name), rel);

    if (file_size(path, &file->size))
        ++list->count;

    return true;
}

static void list_free(shared_list_t* list)
{
    codx_free(list->files);
    memset(list, 0, sizeof(*list));
}

static bool list_files(const char* root, shared_list_t* list)
{
    walk_t walk = { list, root, "", 0 };

    memset(list, 0, sizeof(*list));

    return dir_each(root, add_file_row, &walk) && list->count;
}

static bool write_list(const shared_list_t& list, bool hashed, fileshare_answer_t* out)
{
    const size_t capacity = 3 + (size_t)list.count * (FILE_NAME_SIZE + ROW_EXTRA);
    char* const text = (char*)codx_malloc(capacity);
    size_t used = 1;

    if (!text)
        return false;

    text[0] = '[';

    for (int i = 0; i < list.count; ++i)
    {
        const shared_file_t& file = list.files[i];

        used += (size_t)snprintf(text + used, capacity - used, "%s[\"%s\",%llu", i ? "," : "", file.name, (unsigned long long)file.size);

        if (hashed)
        {
            used += (size_t)snprintf(text + used, capacity - used, ",\"");

            for (const uint8_t byte : file.sha1)
                used += (size_t)snprintf(text + used, capacity - used, "%02x", byte);

            used += (size_t)snprintf(text + used, capacity - used, "\"");
        }

        used += (size_t)snprintf(text + used, capacity - used, "]");
    }

    used += (size_t)snprintf(text + used, capacity - used, "]");
    out->text = text;
    out->text_size = used;

    return true;
}

static void hashing_stop()
{
    if (g_hashing.path[0] && g_hashing.fd >= 0)
        sceKernelClose(g_hashing.fd);

    codx_free(g_hashing.buffer);
    list_free(&g_hashing.list);
    memset(&g_hashing, 0, sizeof(g_hashing));
    g_hashing.fd = -1;
}

static bool same_files(const shared_list_t& a, const shared_list_t& b)
{
    if (a.count != b.count)
        return false;

    for (int i = 0; i < a.count; ++i)
        if (a.files[i].size != b.files[i].size || strcmp(a.files[i].name, b.files[i].name))
            return false;

    return true;
}

static bool hash_step()
{
    hashing_t& job = g_hashing;

    if (job.file >= job.list.count)
    {
        job.finished = true;
        codx_free(job.buffer);
        job.buffer = nullptr;

        return true;
    }

    shared_file_t& file = job.list.files[job.file];

    if (job.fd < 0)
    {
        char path[SANDBOX_PATH_SIZE + 64 + FILE_NAME_SIZE];

        snprintf(path, sizeof(path), "%s/%s", job.path, file.name);
        job.fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);
        job.at = 0;
        sha1_begin(&job.hash);

        if (job.fd < 0)
            return false;
    }

    const uint64_t left = file.size - job.at;

    if (left)
    {
        const ssize_t got = sceKernelRead(job.fd, job.buffer, left < HASH_STEP ? (size_t)left : HASH_STEP);

        if (got <= 0)
            return false;

        sha1_add(&job.hash, job.buffer, (size_t)got);
        job.at += (uint64_t)got;

        return true;
    }

    sha1_end(&job.hash, file.sha1);
    sceKernelClose(job.fd);
    job.fd = -1;
    ++job.file;

    return true;
}

static bool pc_list(const char* path, fileshare_answer_t* out)
{
    hashing_t& job = g_hashing;

    if (strcmp(job.path, path) || job.finished)
    {
        shared_list_t now;

        if (!list_files(path, &now))
        {
            list_free(&now);
            return false;
        }

        if (!strcmp(job.path, path) && same_files(job.list, now))
        {
            list_free(&now);
            return write_list(job.list, true, out);
        }

        hashing_stop();
        str_copy(job.path, sizeof(job.path), path);
        job.list = now;
        job.buffer = (uint8_t*)codx_malloc(HASH_STEP);

        if (!job.buffer)
        {
            hashing_stop();
            return false;
        }

        log_info("share", "reading the files of %s for a PC player", path);
    }

    if (!hash_step())
    {
        log_warning("share", "%s could not be read for a PC player", path);
        hashing_stop();
        return false;
    }

    if (job.finished)
        return write_list(job.list, true, out);

    out->wait = true;

    return true;
}

static place_state_t find_place(const char* name, bool mod, place_t* out)
{
    const uint64_t now = sceKernelGetProcessTime();
    place_t* oldest = &g_places[0];
    place_state_t state = place_state_t::Asked;

    spin_lock(&g_lock);

    for (place_t& place : g_places)
    {
        if (place.used && place.mod == mod && !strcasecmp(place.name, name))
        {
            state = place.state;
            *out = place;

            if (state != place_state_t::Asked && time_since(now, place.at) > PLACE_KEEP_US)
            {
                place.state = place_state_t::Asked;
                place.at = now;
            }

            spin_unlock(&g_lock);

            return state;
        }

        if (!place.used || (oldest->used && place.at < oldest->at))
            oldest = &place;
    }

    memset(oldest, 0, sizeof(*oldest));
    str_copy(oldest->name, sizeof(oldest->name), name);
    oldest->mod = mod;
    oldest->at = now;
    oldest->used = true;

    spin_unlock(&g_lock);

    return state;
}

static bool find_file(const char* url, fileshare_answer_t* out)
{
    const bool mod = !strncmp(url, MODS_URL, sizeof(MODS_URL) - 1);

    if (!mod && strncmp(url, MAPS_URL, sizeof(MAPS_URL) - 1))
        return false;

    const char* const start = url + (mod ? sizeof(MODS_URL) : sizeof(MAPS_URL)) - 1;
    const char* const slash = strchr(start, '/');
    char name[64];

    if (!slash || slash == start || (size_t)(slash - start) >= sizeof(name))
        return false;

    snprintf(name, sizeof(name), "%.*s", (int)(slash - start), start);

    const char* const file = slash + 1;
    place_t place;

    if (!download_safe_name(name) || !download_safe_name(file))
        return false;

    const place_state_t state = find_place(name, mod, &place);

    if (state == place_state_t::Asked)
    {
        out->wait = true;
        return true;
    }

    if (state == place_state_t::Missing)
        return false;

    if (!strcmp(file, DOWNLOAD_LIST_FILE))
    {
        shared_list_t list;
        const bool written = list_files(place.path, &list) && write_list(list, false, out);

        list_free(&list);

        return written;
    }

    if (!strcmp(file, PC_LIST_FILE))
        return place.pc && pc_list(place.path, out);

    return snprintf(out->path, sizeof(out->path), "%s/%s", place.path, file) < (int)sizeof(out->path);
}

static bool pc_can_use(const usermap_t& map)
{
    char path[SANDBOX_PATH_SIZE + 128];

    if (map.ported)
        return false;

    snprintf(path, sizeof(path), "%s/%s/%s", map.root, map.folder, WORKSHOP_FILE);

    if (file_exists(path))
        return true;

    snprintf(path, sizeof(path), "%s/%s/%s/%s", map.root, map.folder, ZONE_SUBFOLDER, WORKSHOP_FILE);

    return file_exists(path);
}

static void answer_places()
{
    for (place_t& place : g_places)
    {
        spin_lock(&g_lock);
        place_t wanted = place;
        spin_unlock(&g_lock);

        if (!wanted.used || wanted.state != place_state_t::Asked)
            continue;

        wanted.state = place_state_t::Missing;

        if (wanted.mod)
        {
            const char* const path = t7_gsc_mod_path(wanted.name);

            if (path && str_copy(wanted.path, sizeof(wanted.path), path))
                wanted.state = place_state_t::Found;
        }
        else
        {
            const usermap_t* const map = map_named(wanted.name);

            if (map && !map->stock && map->folder[0])
            {
                snprintf(wanted.path, sizeof(wanted.path), "%s/%s", map->root, map->folder);
                wanted.pc = pc_can_use(*map);
                wanted.state = place_state_t::Found;
            }
        }

        spin_lock(&g_lock);

        if (place.used && place.mod == wanted.mod && !strcmp(place.name, wanted.name))
            place = wanted;

        spin_unlock(&g_lock);
    }
}

void t7_share_info(const char* map, char* out, size_t size)
{
    char mods[T7_MODS_WIRE] = "";
    net_adr_t local;
    size_t used = 0;

    out[0] = 0;

    if (!g_sharing || !net_local_address(&local))
        return;

    t7_mods_share(mods, sizeof(mods));

    const usermap_t* const custom = map ? map_named(map) : nullptr;

    if (!mods[0] && (!custom || custom->stock))
        return;

    used = (size_t)snprintf(out, size, "\\%s\\%u", T7_SHARE_KEY, T7_SHARE_PORT);

    if (mods[0] && used < size)
        used += (size_t)snprintf(out + used, size - used, "\\%s\\%s", T7_SHARE_MOD_KEY, mods);

    if (!custom || custom->stock || used >= size)
        return;

    if (strcmp(g_checked_map, custom->name))
    {
        str_copy(g_checked_map, sizeof(g_checked_map), custom->name);
        g_checked_pc = pc_can_use(*custom);
    }

    if (g_checked_pc)
        snprintf(out + used, size - used, "\\sv_wwwBaseURL\\http://%u.%u.%u.%u:%u", local.ip[0], local.ip[1], local.ip[2], local.ip[3], T7_SHARE_PORT);
}

void t7_share_frame()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (!g_tried && (!g_looked_at || time_since(now, g_looked_at) > LOOK_EVERY_US))
    {
        g_looked_at = now;
        g_tried = g_map_count || t7_gsc_scan_mods();

        if (!g_tried)
            return;

        g_hashing.fd = -1;
        g_sharing = fileshare_start(T7_SHARE_PORT, find_file);
    }

    if (g_sharing)
        answer_places();
}
