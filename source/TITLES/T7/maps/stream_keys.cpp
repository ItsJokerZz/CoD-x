#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/asset_pools.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"

using namespace t7_stream;

EMBED_FILE(t7_pc_keys, "source/data/T7/pc_keys.bin");

static constexpr uint32_t IMAGE_COUNT = 45979;
static constexpr uintptr_t IMAGE_SIZE = 304;
static constexpr uint32_t MESH_COUNT = 0x8000;
static constexpr uintptr_t MESH_SIZE = 120;
static constexpr uint32_t WRAPPED_COUNT = 350;
static constexpr uintptr_t WRAPPED_SIZE = 56;
static constexpr uintptr_t WRAPPED_USED = 32;
static constexpr uintptr_t WRAPPED_ITEM = 48;
static constexpr uintptr_t ITEM_VALID = 49;
static constexpr int SETS = 8;
static constexpr int STREAM_ZONES_MAX = 64;

struct pair_t
{
    uint64_t pc;
    uint64_t ps4;
    int      set;
};

struct built_t
{
    char                 zone[NAME_SIZE];
    const port_stream_t* items;
    uint32_t             count;
};

static built_t g_built[SETS] = {};
static pair_t* g_pairs = nullptr;
static uint32_t g_pair_count = 0;

static int compare_stem(const void* left, const void* right)
{
    const stem_t* const a = (const stem_t*)left;
    const stem_t* const b = (const stem_t*)right;

    return a->stem < b->stem ? -1 : (a->stem > b->stem ? 1 : 0);
}

static int compare_wanted(const void* left, const void* right)
{
    const wanted_t* const a = (const wanted_t*)left;
    const wanted_t* const b = (const wanted_t*)right;

    if (a->name_only != b->name_only)
        return a->name_only < b->name_only ? -1 : 1;

    return a->pc_key < b->pc_key ? -1 : (a->pc_key > b->pc_key ? 1 : 0);
}

static int compare_pair(const void* left, const void* right)
{
    const pair_t* const a = (const pair_t*)left;
    const pair_t* const b = (const pair_t*)right;

    return a->pc < b->pc ? -1 : (a->pc > b->pc ? 1 : 0);
}

static constexpr size_t KEY_LINK_SIZE = 16;

static uint64_t link_word(uint32_t index, size_t at)
{
    uint64_t value;

    memcpy(&value, t7_pc_keys + (size_t)index * KEY_LINK_SIZE + at, sizeof(value));
    return value;
}

static uint64_t find_link(uint64_t pc)
{
    const uint32_t count = (uint32_t)((size_t)(t7_pc_keys_end - t7_pc_keys) / KEY_LINK_SIZE);
    uint32_t low = 0;
    uint32_t high = count;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (link_word(middle, 0) < pc)
            low = middle + 1;
        else
            high = middle;
    }

    return low < count && link_word(low, 0) == pc ? link_word(low, sizeof(uint64_t)) : 0;
}

static bool add_pairs(const wanted_t* wanted, uint32_t count, int set)
{
    uint32_t keep = 0;

    for (uint32_t i = 0; i < g_pair_count; ++i)
        if (g_pairs[i].set != set)
            g_pairs[keep++] = g_pairs[i];

    g_pair_count = keep;

    uint32_t mapped = 0;

    for (uint32_t i = 0; i < count; ++i)
        if (wanted[i].tier)
            ++mapped;

    if (!mapped)
        return true;

    pair_t* const grown = (pair_t*)codx_heap_realloc(g_pairs, sizeof(pair_t) * (g_pair_count + mapped));

    if (!grown)
        return false;

    g_pairs = grown;

    for (uint32_t i = 0; i < count; ++i)
        if (wanted[i].tier)
            g_pairs[g_pair_count++] = { wanted[i].pc_key, wanted[i].best, set };

    qsort(g_pairs, g_pair_count, sizeof(pair_t), compare_pair);

    return true;
}

uint64_t t7_stream::find_pair(uint64_t pc)
{
    uint32_t low = 0;
    uint32_t high = g_pair_count;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (g_pairs[middle].pc == pc)
            return g_pairs[middle].ps4;

        if (g_pairs[middle].pc < pc)
            low = middle + 1;
        else
            high = middle;
    }

    return 0;
}

static constexpr uint64_t SEEN_MIX = 0x9E3779B97F4A7C15ull;
static constexpr int SEEN_SHIFT = 32;
static constexpr uint32_t SEEN_MIN = 16;

static uint32_t seen_size_for(uint32_t count)
{
    uint32_t size = SEEN_MIN;

    while (size < count * 2u && size < 0x80000000u)
        size <<= 1;

    return size;
}

static bool seen_insert(uint64_t* table, uint32_t mask, uint64_t key)
{
    for (uint32_t slot = (uint32_t)((key * SEEN_MIX) >> SEEN_SHIFT) & mask;; slot = (slot + 1) & mask)
    {
        if (table[slot] == key)
            return false;

        if (!table[slot])
        {
            table[slot] = key;
            return true;
        }
    }
}

static int64_t planned_size(const port_stream_t& s)
{
    return s.kind == PORT_STREAM_IMAGE ? port_stream_ps4_size(&s) : (s.kind == PORT_STREAM_MESH ? s.pc_size : s.ps4_size);
}

static constexpr char DELTA_XPAK_SUFFIX[] = "_d";

struct delta_index_t
{
    xpak_t   xpak;
    int      fd;
    bool     opened;
};

static void open_delta_index(const char* zone, const char* xpak_zone, bool scratch, delta_index_t* d)
{
    memset(d, 0, sizeof(*d));
    d->fd = -1;

    const char* const owners[2] = { zone, xpak_zone };

    for (const char* owner : owners)
    {
        char file[NAME_SIZE + 16];

        snprintf(file, sizeof(file), "%s%s.xpak", owner, DELTA_XPAK_SUFFIX);

        const char* const path = t7_usermaps_file_path(file);

        if (!path)
            continue;

        char error[XPAK_ERROR_SIZE];

        d->fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

        if (d->fd < 0)
            continue;

        const bool opened = scratch ? t7_xpak_open_scratch(&d->xpak, read_fd, (void*)(intptr_t)d->fd, error, sizeof(error))
                                    : t7_xpak_open(&d->xpak, read_fd, (void*)(intptr_t)d->fd, error, sizeof(error));

        if (opened && t7_xpak_load_index(&d->xpak, error, sizeof(error)))
        {
            d->opened = true;
            return;
        }

        log_warning("maps", "Couldn't read %s: %s", path, error);

        if (opened)
            t7_xpak_close(&d->xpak);

        sceKernelClose(d->fd);
        d->fd = -1;
    }
}

static void close_delta_index(delta_index_t* d)
{
    if (d->opened)
        t7_xpak_close(&d->xpak);

    if (d->fd >= 0)
        sceKernelClose(d->fd);

    d->opened = false;
    d->fd = -1;
}

static void build_map_with(const char* zone, const port_stream_t* items, uint32_t count, int set, const char* xpak_zone, bool scratch)
{
    char file[NAME_SIZE + 8];
    char path[PATH_SIZE];

    snprintf(file, sizeof(file), "%s.xpak", zone);

    const char* served = t7_usermaps_file_path(file);

    if (!served && xpak_zone != zone)
    {
        snprintf(file, sizeof(file), "%s.xpak", xpak_zone);
        served = t7_usermaps_file_path(file);
    }

    if (served)
        str_copy(path, sizeof(path), served);
    else if (!t7_usermaps_picture(zone, file, path, sizeof(path)) && !t7_usermaps_picture(xpak_zone, file, path, sizeof(path)))
    {
        log_warning("maps", "Couldn't find %s, some textures and models stay low detail", file);
        add_pairs(nullptr, 0, set);
        return;
    }

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);
    xpak_t pc;
    char error[XPAK_ERROR_SIZE];

    const bool opened = fd >= 0 && (scratch ? t7_xpak_open_scratch(&pc, read_fd, (void*)(intptr_t)fd, error, sizeof(error))
                                            : t7_xpak_open(&pc, read_fd, (void*)(intptr_t)fd, error, sizeof(error)));

    if (!opened || !t7_xpak_load_index(&pc, error, sizeof(error)))
    {
        log_warning("maps", "Couldn't read %s: %s", path, fd < 0 ? "open failed" : error);

        if (fd >= 0)
        {
            t7_xpak_close(&pc);
            sceKernelClose(fd);
        }

        add_pairs(nullptr, 0, set);
        return;
    }

    delta_index_t delta;

    open_delta_index(zone, xpak_zone, scratch, &delta);

    wanted_t* const wanted = (wanted_t*)codx_calloc(count ? count : 1, sizeof(wanted_t));
    const uint32_t seen_size = seen_size_for(count);
    uint64_t* const seen = (uint64_t*)codx_calloc(seen_size, sizeof(uint64_t));
    uint8_t* const buffer = (uint8_t*)codx_malloc(WINDOW);
    uint32_t wanted_count = 0;
    bool open[SOURCES_MAX];

    load_sources();
    open_sources(open);

    if (!wanted || !seen || !buffer)
    {
        log_error("maps", "%s: out of memory for its streamed items", zone);
        codx_free(wanted);
        codx_free(seen);
        codx_free(buffer);
        close_delta_index(&delta);
        t7_xpak_close(&pc);
        sceKernelClose(fd);
        add_pairs(nullptr, 0, set);
        return;
    }

    for (uint32_t i = 0; i < count; ++i)
    {
        const port_stream_t& s = items[i];
        xpak_entry_t entry;

        if (!s.key || !seen_insert(seen, seen_size - 1, s.key))
            continue;

        if (t7_xpak_find(&pc, s.key, &entry))
            continue;

        const xpak_index_entry_t* record = t7_xpak_index_find(&pc, s.key);

        if (!record && delta.opened)
            record = t7_xpak_index_find(&delta.xpak, s.key);

        if (!record)
            continue;

        record_t r;
        wanted_t& w = wanted[wanted_count++];

        w.from_source = source_of(s.key, open) >= 0;

        parse_record(record->text, record->length, &r);
        w.pc_key = s.key;
        w.full = identity(&r, s.key, true);
        w.name_only = identity(&r, s.key, false);
        w.stem = stem_identity(&r, s.key);
        w.size = planned_size(s);
        w.stored = s.kind == PORT_STREAM_WRAPPED ? port_wrapped_stored_size(s.wrapped_kind, s.images, s.image_count) : 0;
        w.shape = shape_of(&r);
    }

    qsort(wanted, wanted_count, sizeof(wanted_t), compare_wanted);

    stem_t* const stems = (stem_t*)codx_malloc(sizeof(stem_t) * (wanted_count ? wanted_count : 1));
    uint32_t stem_count = 0;

    for (uint32_t i = 0; stems && i < wanted_count; ++i)
        if (wanted[i].stem)
            stems[stem_count++] = stem_t { wanted[i].stem, i };

    if (stems)
        qsort(stems, stem_count, sizeof(stem_t), compare_stem);

    scan_t scan = { wanted, wanted_count, stems, stem_count };

    for (int slot = 0; slot < SLOT_COUNT && wanted_count; ++slot)
    {
        char leaf[NAME_SIZE];
        uint32_t pc_count = 0;

        if (!slot_leaf(slot, leaf, sizeof(leaf)) || t7_zoneload_streams(leaf, &pc_count) || source_named(leaf) >= 0)
            continue;

        char xpak_path[PATH_SIZE];

        if (snprintf(xpak_path, sizeof(xpak_path), "%s/%s.xpak", folder_for(leaf), leaf) >= (int)sizeof(xpak_path))
            continue;

        const char* const leaf_name = strrchr(xpak_path, '/');
        const char* const served = t7_usermaps_file_path(leaf_name ? leaf_name + 1 : xpak_path);

        if (served)
            str_copy(xpak_path, sizeof(xpak_path), served);

        if (served || !scan_matches(xpak_path, &scan))
            scan_xpak(xpak_path, &scan, buffer, scratch);
    }

    for (uint32_t i = 0; i < wanted_count; ++i)
    {
        wanted_t& w = wanted[i];

        if (w.tier == TIER_FULL && w.size_ok)
            continue;

        const uint64_t console = find_link(w.pc_key);

        if (console)
        {
            w.best = console;
            w.tier = TIER_FULL;
            w.size_ok = true;
        }
        else if (w.from_source)
        {
            w.tier = 0;
        }
    }

    if (!add_pairs(wanted, wanted_count, set))
        log_error("maps", "%s: out of memory for its streamed items", zone);

    codx_free(stems);
    codx_free(wanted);
    codx_free(seen);
    codx_free(buffer);
    close_delta_index(&delta);
    t7_xpak_close(&pc);
    sceKernelClose(fd);
}

static void rewrite_pools()
{
    const uintptr_t base = base_address();
    const uintptr_t images = (uintptr_t)q(base + t7_addr::stream::streamImages);

    if (images)
    {
        for (uint32_t i = 0; i < IMAGE_COUNT; ++i)
        {
            const uintptr_t image = images + IMAGE_SIZE * i;
            const int parts = *(const uint8_t*)(image + IMAGE_PART_COUNT);

            for (int p = 0; p < parts && p < IMAGE_PARTS; ++p)
            {
                uint64_t* const key = (uint64_t*)(image + PART_SIZE * (uintptr_t)p + PART_KEY);

                const uint64_t ps4 = *key ? find_pair(*key) : 0;

                if (ps4)
                    *key = ps4;
            }
        }
    }

    for (uint32_t i = t7_pool_room_first_mesh(); i < MESH_COUNT; ++i)
    {
        uint64_t* const key = (uint64_t*)(base + t7_addr::stream::streamMeshes + MESH_SIZE * i + MESH_KEY);

        const uint64_t ps4 = *key ? find_pair(*key) : 0;

        if (ps4)
            *key = ps4;
    }

    for (uint32_t i = 0; i < WRAPPED_COUNT; ++i)
    {
        const uintptr_t slot = base + t7_addr::stream::streamWrapped + WRAPPED_SIZE * i;
        const uintptr_t item = (uintptr_t)q(slot + WRAPPED_ITEM);

        if (!d(slot + WRAPPED_USED) || !item || !readable(item, ITEM_HANDLE) || !*(const uint8_t*)(item + ITEM_VALID))
            continue;

        uint64_t* const key = (uint64_t*)(item + ITEM_KEY);

        const uint64_t ps4 = *key ? find_pair(*key) : 0;

        if (ps4)
            *key = ps4;
    }
}

static void build_map(const char* zone, const port_stream_t* items, uint32_t count, int set, const char* xpak_zone)
{
    load_sources();

    const bool scratch = t7_zoneload_try_borrow_block();

    build_map_with(zone, items, count, set, xpak_zone, scratch);

    if (scratch)
        t7_zoneload_return_block();
}

void t7_stream::prepare_keys()
{
    for (int slot = 0; slot < SLOT_COUNT; ++slot)
    {
        char leaf[NAME_SIZE];
        uint32_t count = 0;

        if (!slot_leaf(slot, leaf, sizeof(leaf)))
            continue;

        const port_stream_t* const items = t7_zoneload_streams(leaf, &count);

        if (!items || !count)
            continue;

        int set = -1;
        int free_set = -1;

        for (int i = 0; i < SETS; ++i)
        {
            if (g_built[i].zone[0] && !strcasecmp(g_built[i].zone, leaf))
                set = i;
            else if (!g_built[i].zone[0] && free_set < 0)
                free_set = i;
        }

        if (set >= 0 && g_built[set].items == items && g_built[set].count == count)
            continue;

        if (set < 0)
            set = free_set >= 0 ? free_set : slot % SETS;

        str_copy(g_built[set].zone, sizeof(g_built[set].zone), leaf);
        g_built[set].items = items;
        g_built[set].count = count;
        g_active = true;
        build_map(leaf, items, count, set, leaf);
    }

    for (int slot = 0; slot < SLOT_COUNT; ++slot)
    {
        char leaf[NAME_SIZE];
        uint32_t main_count = 0;

        if (!slot_leaf(slot, leaf, sizeof(leaf)) || !t7_zoneload_streams(leaf, &main_count))
            continue;

        for (int index = 0; index < STREAM_ZONES_MAX; ++index)
        {
            const char* const language = t7_zoneload_stream_zone(index);

            if (!language)
                continue;

            uint32_t count = 0;
            const port_stream_t* const items = t7_zoneload_streams(language, &count);

            if (!items || !count || !t7_zoneload_language_of(language, leaf))
                continue;

            int set = -1;
            int free_set = -1;

            for (int i = 0; i < SETS; ++i)
            {
                if (g_built[i].zone[0] && !strcasecmp(g_built[i].zone, language))
                    set = i;
                else if (!g_built[i].zone[0] && free_set < 0)
                    free_set = i;
            }

            if (set >= 0 && g_built[set].items == items && g_built[set].count == count)
                continue;

            if (set < 0)
                set = free_set >= 0 ? free_set : (slot + 1) % SETS;

            str_copy(g_built[set].zone, sizeof(g_built[set].zone), language);
            g_built[set].items = items;
            g_built[set].count = count;
            g_active = true;
            build_map(language, items, count, set, leaf);
        }
    }

    if (g_pair_count)
        rewrite_pools();
}
