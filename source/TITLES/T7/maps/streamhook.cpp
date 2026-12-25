#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/parallel.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_stream;

static constexpr uintptr_t IMAGE_HANDLE = 256;
static constexpr uintptr_t IMAGE_TOTAL = 272;
static constexpr uintptr_t PART_FLAGS = 32;
static constexpr uintptr_t MESH_FLAGS = 96;
static constexpr uintptr_t MESH_MEMORY = 112;
static constexpr uintptr_t MESH_MEMORY_HANDLE = 16;
static constexpr uintptr_t MESH_MEMORY_SIZE = 24;
static constexpr uintptr_t ITEM_FLAGS = 32;
static constexpr uintptr_t ITEM_BYTES = 52;
static constexpr size_t SLOT_NAME = 64;
static constexpr uintptr_t HANDLE_BLOCK = 8;
static constexpr int HANDLE_SHIFT = 33;
static constexpr uint64_t BLOCK_UNIT = 16;
static constexpr uintptr_t MEMORY_BASE = 8;
static constexpr uint64_t FLAG_SLOT = 0x3F;
static constexpr uint64_t FLAG_RESOLVED = 0x80;
static constexpr uintptr_t ENTRY_INDEX = 4;
static constexpr uintptr_t ENTRY_ITEM = 8;
static constexpr uintptr_t ENTRY_STATE = 20;
static constexpr uint32_t ENTRY_DECODE = 3;
static constexpr int FOLDERS = 128;
static constexpr uint32_t MOD_XPAK_NAMES = 128;

struct folder_t
{
    char name[NAME_SIZE];
    char folder[PATH_SIZE];
};

static void* DB_OpenXPak_s = nullptr;
static void* KeyValue_Next_s = nullptr;
static void* Stream_ResolveXPakItems_s = nullptr;
static void* Stream_CommitItem_s = nullptr;

static constexpr uint8_t WRAPPED_SST = 2;

static folder_t g_folders[FOLDERS] = {};
static int g_folder_count = 0;
static volatile int g_lock = 0;
volatile bool t7_stream::g_active = false;

static uint8_t* memory_of(uintptr_t handle)
{
    if (!handle || handle == ~(uintptr_t)0 || !readable(handle, HANDLE_BLOCK + sizeof(uint64_t)))
        return nullptr;

    const uint64_t block = q(handle + HANDLE_BLOCK) >> HANDLE_SHIFT;
    const uintptr_t pool = (uintptr_t)q(base_address() + t7_addr::stream::streamMemory);

    if (!block || !pool)
        return nullptr;

    return (uint8_t*)(BLOCK_UNIT * block + q(pool + MEMORY_BASE) - BLOCK_UNIT);
}

static bool leaf_of(const char* name, char* out, size_t size)
{
    const size_t length = strnlen(name, SLOT_NAME);

    if (!length || length >= SLOT_NAME)
        return false;

    const char* start = name;

    for (size_t i = 0; i < length; ++i)
        if (name[i] == '/' || name[i] == '\\')
            start = name + i + 1;

    size_t used = 0;

    while (start[used] && start[used] != '!' && used + 1 < size)
    {
        out[used] = start[used];
        ++used;
    }

    out[used] = 0;

    return used > 0;
}

void t7_stream::collapse_slashes(char* path)
{
    char* out = path;
    bool slash = false;

    for (const char* in = path; *in; ++in)
    {
        const bool is_slash = *in == '/' || *in == '\\';

        if (is_slash && slash)
            continue;

        *out++ = is_slash ? '/' : *in;
        slash = is_slash;
    }

    *out = 0;
}

bool t7_stream::slot_leaf(int slot, char* out, size_t size)
{
    const uintptr_t at = base_address() + t7_addr::stream::xpakSlots + SLOT_SIZE * (uintptr_t)slot;

    if ((int32_t)d(at + SLOT_REFS) <= 0)
        return false;

    return leaf_of((const char*)at, out, size);
}

static const port_stream_t* slot_streams(int slot, uint32_t* count)
{
    char leaf[NAME_SIZE];

    *count = 0;

    if (!slot_leaf(slot, leaf, sizeof(leaf)))
        return nullptr;

    return t7_zoneload_streams(leaf, count);
}

const char* t7_stream::folder_for(const char* leaf)
{
    const char* known = nullptr;
    int known_at = -1;
    char path[PATH_SIZE];
    SceKernelStat st;

    for (int i = 0; i < g_folder_count && !known; ++i)
        if (!strcasecmp(g_folders[i].name, leaf))
        {
            known = g_folders[i].folder;
            known_at = i;
        }

    if (!known)
        known = (const char*)(base_address() + t7_addr::assets::zoneFolder);

    if (snprintf(path, sizeof(path), "%s/%s.xpak", known, leaf) < (int)sizeof(path))
    {
        collapse_slashes(path);

        if (sceKernelStat(path, &st) == SCE_OK)
            return known;
    }

    static char s_dlc_folders[DLC_FOLDERS][PATH_SIZE] = {};

    for (int dlc = 0; dlc < DLC_FOLDERS; ++dlc)
    {
        if (snprintf(path, sizeof(path), DLC_ZONE_FOLDER, dlc) >= (int)sizeof(path))
            continue;

        char probe[PATH_SIZE];

        if (snprintf(probe, sizeof(probe), "%s/%s.xpak", path, leaf) >= (int)sizeof(probe) || sceKernelStat(probe, &st) != SCE_OK)
            continue;

        if (known_at < 0 && g_folder_count < FOLDERS)
        {
            known_at = g_folder_count;
            str_copy(g_folders[known_at].name, sizeof(g_folders[known_at].name), leaf);
            __sync_synchronize();
            ++g_folder_count;
        }

        if (known_at < 0)
        {
            if (!s_dlc_folders[dlc][0])
                str_copy(s_dlc_folders[dlc], sizeof(s_dlc_folders[dlc]), path);

            return s_dlc_folders[dlc];
        }

        folder_t& found = g_folders[known_at];

        str_copy(found.folder, sizeof(found.folder), path);
        __sync_synchronize();
        return found.folder;
    }

    return known;
}

static uint64_t Stream_ResolveXPakItems_d(HOOK_ARGS)
{
    const bool dirty = *(volatile const uint8_t*)(base_address() + t7_addr::stream::xpakItemsDirty) & 1;

    if (dirty)
    {
        while (__sync_lock_test_and_set(&g_lock, 1))
            sceKernelUsleep(100);

        prepare_keys();
        __sync_lock_release(&g_lock);
    }

    return ((hook_passthrough_t)Stream_ResolveXPakItems_s)(HOOK_FORWARD);
}

static const char* mod_xpak(const char* name)
{
    static char names[MOD_XPAK_NAMES][NAME_SIZE + 8];
    static uint32_t next = 0;

    char served[NAME_SIZE + 8];
    char file[NAME_SIZE + 16];
    const int index = name && readable((uintptr_t)name, 1) ? t7_usermaps_loading_mod() : -1;

    if (index <= 0 || strlen(name) >= NAME_SIZE || !t7_usermap::stacked_name(index, name, served, sizeof(served)))
        return nullptr;

    snprintf(file, sizeof(file), "%s.xpak", served);

    if (!t7_usermaps_file_path(file))
        return nullptr;

    char* const kept = names[next++ % MOD_XPAK_NAMES];

    str_copy(kept, sizeof(names[0]), served);

    return kept;
}

static uint64_t open_xpak(HOOK_ARGS)
{
    if (const char* const own = mod_xpak((const char*)a1))
        a1 = (uint64_t)own;

    const char* const name = (const char*)a1;
    const char* const folder = (const char*)a2;
    char leaf[NAME_SIZE];

    if (name && folder && leaf_of(name, leaf, sizeof(leaf)))
    {
        int at = -1;

        for (int i = 0; i < g_folder_count && at < 0; ++i)
            if (!strcasecmp(g_folders[i].name, leaf))
                at = i;

        if (at < 0 && g_folder_count < FOLDERS)
            at = g_folder_count++;

        if (at >= 0)
        {
            str_copy(g_folders[at].folder, sizeof(g_folders[at].folder), folder);
            str_copy(g_folders[at].name, sizeof(g_folders[at].name), leaf);
        }

        char file[NAME_SIZE + 8];
        const bool served = snprintf(file, sizeof(file), "%s.xpak", leaf) < (int)sizeof(file) && t7_usermaps_file_path(file);
        const char* const real = served ? nullptr : folder_for(leaf);

        if (real && strcmp(real, folder))
        {
            char asked[PATH_SIZE];
            SceKernelStat st;

            if (snprintf(asked, sizeof(asked), "%s/%s.xpak", folder, leaf) < (int)sizeof(asked))
            {
                collapse_slashes(asked);

                if (sceKernelStat(asked, &st) != SCE_OK)
                    return ((hook_passthrough_t)DB_OpenXPak_s)(a1, (uint64_t)real, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
            }
        }
    }

    return ((hook_passthrough_t)DB_OpenXPak_s)(HOOK_FORWARD);
}

static uint64_t DB_OpenXPak_d(HOOK_ARGS)
{
    t7_xpaks_t before;

    t7_output_xpaks_note(&before);

    const uint64_t result = open_xpak(HOOK_FORWARD);

    t7_output_xpaks_report(before, (const char*)a1, (const char*)a2);

    return result;
}

static constexpr char XPAK_READ[] = "xpak_read";

static uint64_t KeyValue_Next_d(HOOK_ARGS)
{
    const char* const key = (const char*)a1;
    const char* const zone = (const char*)a2;
    const char** const cursor = (const char**)a3;
    extra_t* const e = key && zone && cursor && !strcmp(key, XPAK_READ) ? extras_for(zone) : nullptr;

    if (e)
    {
        for (int i = 0; i < e->count; ++i)
            if (*cursor == e->names[i])
            {
                *cursor = i + 1 < e->count ? e->names[i + 1] : nullptr;
                return *cursor ? 1 : 0;
            }

        const uint64_t found = ((hook_passthrough_t)KeyValue_Next_s)(HOOK_FORWARD);

        if ((found & 0xFF) && *cursor)
        {
            if (!e->computed && e->listed_count < LISTED_MAX)
                str_copy(e->listed[e->listed_count++], NAME_SIZE, *cursor);

            return found;
        }

        if (!e->computed)
            compute_extras(e);

        if (e->count)
        {
            *cursor = e->names[0];
            return 1;
        }

        return found;
    }

    return ((hook_passthrough_t)KeyValue_Next_s)(HOOK_FORWARD);
}

static constexpr uint32_t PRINT_FAILURES = 8;

static uint32_t g_failed_printed = 0;

static bool convert_entry(uintptr_t entry)
{
    const uint32_t kind = d(entry);
    const uintptr_t item = (uintptr_t)q(entry + ENTRY_ITEM);

    if (d(entry + ENTRY_STATE) != ENTRY_DECODE || !item || item == ~(uintptr_t)0 || kind >= (uint32_t)KINDS)
        return false;

    uint64_t key = 0;
    uint64_t flags = 0;
    uint8_t* dest = nullptr;
    int64_t size = 0;

    if (kind == KIND_IMAGE)
    {
        int part = (int32_t)d(entry + ENTRY_INDEX) % IMAGE_PARTS;

        if (part < 0)
            part = *(const uint8_t*)(item + IMAGE_PART_COUNT) - part;

        if (part < 0 || part >= IMAGE_PARTS)
            return false;

        const uintptr_t record = item + PART_SIZE * (uintptr_t)part;
        const uint32_t cumulative = d(record) >> 4;
        const uint32_t previous = part ? d(record - PART_SIZE) >> 4 : 0;

        key = q(record + PART_KEY);
        flags = q(record + PART_FLAGS);
        size = (int64_t)cumulative - (int64_t)previous;
        dest = memory_of((uintptr_t)q(item + IMAGE_HANDLE));

        if (dest)
            dest += d(item + IMAGE_TOTAL) - cumulative;
    }
    else if (kind == KIND_MESH)
    {
        const uintptr_t memory = (uintptr_t)q(item + MESH_MEMORY);

        key = q(item + MESH_KEY);
        flags = q(item + MESH_FLAGS);

        if (memory && readable(memory, MESH_MEMORY_SIZE + sizeof(uint32_t)))
        {
            size = d(memory + MESH_MEMORY_SIZE);
            dest = memory_of((uintptr_t)q(memory + MESH_MEMORY_HANDLE));
        }
    }
    else
    {
        key = q(item + ITEM_KEY);
        flags = q(item + ITEM_FLAGS);
        size = d(item + ITEM_BYTES);
        dest = memory_of((uintptr_t)q(item + ITEM_HANDLE));
    }

    if (!(flags & FLAG_RESOLVED))
        return false;

    uint32_t count = 0;
    const int slot = (int)(flags & FLAG_SLOT);
    const port_stream_t* const items = slot_streams(slot, &count);
    char main[NAME_SIZE];
    const bool named = slot_leaf(slot, main, sizeof(main));
    const bool source = !items && named && source_named(main) >= 0;

    if (!items && !source)
        return false;

    fit_t fit = { kind, item, size };
    const port_stream_t* stream = nullptr;
    const port_stream_t* first = nullptr;

    if (items)
        stream = t7_zoneload_lookup_stream(items, count, key, stream_fits, &fit, &first);

    if (!stream && !first && named)
        stream = t7_zoneload_find_stream(source ? nullptr : main, key, stream_fits, &fit);

    if (!stream)
        stream = first;

    if (stream && stream->kind == PORT_STREAM_WRAPPED && stream->wrapped_kind == WRAPPED_SST)
        return false;

    char error[XPAK_ERROR_SIZE];

    error[0] = 0;

    if (!stream)
        snprintf(error, sizeof(error), "the converter planned no item with this key; the PC bytes are used as they are");
    else if (!dest || size <= 0)
        snprintf(error, sizeof(error), "no destination memory");
    else if (stream->ps4_size != size)
        snprintf(error, sizeof(error), "the destination is %lld bytes, the converter planned %lld", (long long)size, (long long)stream->ps4_size);
    else if (stream->pc_size <= 0 || stream->pc_size > size)
        snprintf(error, sizeof(error), "the PC payload is %lld bytes, the destination %lld", (long long)stream->pc_size, (long long)size);

    const uint64_t kept_id = !error[0] && !stream->passthrough ? t7_itemcache_id(stream) : 0;
    bool from_kept = false;

    if (kept_id && t7_itemcache_copy(kept_id, dest, (size_t)size))
    {
        from_kept = true;
        defer_forget(kept_id);
    }

    if (!error[0] && !stream->passthrough && !from_kept && kept_id)
    {
        const int state = defer_state(kept_id);

        if (state == DEFER_PENDING)
            return true;

        if (state == DEFER_DONE)
            defer_forget(kept_id);
        else if (!g_level_loading && defer_start(stream, kept_id, dest, size))
            return true;
    }

    if (!error[0] && !stream->passthrough && !from_kept)
    {
        const bool borrowed = t7_zoneload_stream_begin();
        uint8_t* const input = (uint8_t*)codx_malloc((size_t)stream->pc_size);

        if (!input)
        {
            snprintf(error, sizeof(error), "out of memory for %lld bytes", (long long)stream->pc_size);
        }
        else
        {
            if (!run_copy(dest, (size_t)size, input, (size_t)stream->pc_size))
                parallel_copy_from_gpu(input, dest, (size_t)stream->pc_size);

            uint64_t kept_pos = 0;
            uint8_t* const kept = kept_id ? t7_itemcache_begin((size_t)size, &kept_pos) : nullptr;

            if (kept)
            {
                parallel_copy(kept, input, (size_t)stream->pc_size);
                parallel_zero(kept + stream->pc_size, (size_t)(size - stream->pc_size));
            }

            if (!port_stream_convert(stream, input, (size_t)stream->pc_size, kept ? kept : dest, (size_t)size, error, sizeof(error)) && !error[0])
                snprintf(error, sizeof(error), "conversion failed");

            if (kept && !error[0])
                parallel_copy(dest, kept, (size_t)size);

            t7_itemcache_end(kept_id, kept_pos, kept, (size_t)size, !error[0]);
            codx_free(input);
        }

        if (borrowed)
            t7_zoneload_stream_end();
    }

    if (error[0] && g_failed_printed < PRINT_FAILURES)
    {
        ++g_failed_printed;
        log_strict("maps", "Streamed item %016llx (%lld bytes): %s", (unsigned long long)key, (long long)size, error);
    }

    return false;
}

static void* CL_GetLoadProgress_s = nullptr;

static constexpr uint64_t FASTFILE_STALL_US = 5000000;
static constexpr int32_t FASTFILE_SLOTS = 4;
static constexpr float SOUND_DONE = 0.996f;

static float g_stall_progress = -1.0f;
static uint64_t g_stall_since = 0;

static bool finish_stalled_fastfiles(float progress)
{
    const uintptr_t base = base_address();
    const uint64_t now = sceKernelGetProcessTime();

    if (progress != g_stall_progress)
    {
        g_stall_progress = progress;
        g_stall_since = now;
        return false;
    }

    if (now - g_stall_since < FASTFILE_STALL_US)
        return false;

    const float streamer = ((float (*)())(base + t7_addr::stream::Stream_GetLoadProgress))();
    const float sound = *(const float*)(base + t7_addr::stream::soundLoadProgress);
    const int32_t count = (int32_t)d(base + t7_addr::stream::fastfileCount);

    if (streamer < 1.0f || sound < SOUND_DONE || count <= 0 || count > FASTFILE_SLOTS)
        return false;

    bool fixed = false;

    for (int32_t i = 0; i < count; ++i)
    {
        int32_t* const total = (int32_t*)(base + t7_addr::stream::fastfileTotals + 4 * (uintptr_t)i);
        int32_t* const loaded = (int32_t*)(base + t7_addr::stream::fastfileLoaded + 4 * (uintptr_t)i);

        if (*total <= 0 || *loaded < *total)
        {
            if (*total <= 0)
                *total = 1;

            *loaded = *total;
            fixed = true;
        }
    }

    g_stall_since = now;
    return fixed;
}

static float CL_GetLoadProgress_d()
{
    float progress = ((float (*)())CL_GetLoadProgress_s)();

    g_level_loading = progress < 1.0f;

    if (progress < 1.0f && finish_stalled_fastfiles(progress))
        progress = ((float (*)())CL_GetLoadProgress_s)();

    return progress;
}

static uint64_t Stream_CommitItem_d(HOOK_ARGS)
{
    if (g_active && a2 && convert_entry((uintptr_t)a2))
        return 0;

    return ((hook_passthrough_t)Stream_CommitItem_s)(HOOK_FORWARD);
}

bool t7_streamhook_install()
{
    const uintptr_t base = base_address();
    const bool opens = HOOK(DB_OpenXPak, base + t7_addr::stream::DB_OpenXPak);
    HOOK(KeyValue_Next, base + t7_addr::stream::KeyValue_Next);
    const bool resolves = HOOK(Stream_ResolveXPakItems, base + t7_addr::stream::Stream_ResolveXPakItems);
    const bool commits = HOOK(Stream_CommitItem, base + t7_addr::stream::Stream_CommitItem);
    HOOK(CL_GetLoadProgress, base + t7_addr::stream::CL_GetLoadProgress);
    const bool reads = install_virtual_reads();
    g_inflate_return = base + t7_addr::stream::Stream_DecodeJob_inflateReturn;
    const bool decoded = hook_mid("Stream_DecodeJob_lz4Copy", base + t7_addr::stream::Stream_DecodeJob_lz4Copy, DecodeCopy_mid) &&
                         hook_mid("Stream_DecodeJob_rawCopy", base + t7_addr::stream::Stream_DecodeJob_rawCopy, DecodeCopy_mid) &&
                         HOOK(Zip_Inflate, base + t7_addr::stream::Zip_Inflate);

    if (!opens || !resolves || !commits || !reads || !decoded)
        log_error("maps", "Couldn't hook the game's streaming, custom maps may miss textures and models");

    return opens && resolves && commits;
}
