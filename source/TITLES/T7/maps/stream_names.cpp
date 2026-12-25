#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"

using namespace t7_stream;

static constexpr int SLOT_RESERVE = 4;
static constexpr int CONSOLE_EXTRA_MAX = 8;
static constexpr int EXTRA_ZONES = 48;
static constexpr char XPAK_SUFFIX[] = ".xpak";

struct console_xpak_t
{
    char      name[NAME_SIZE];
    uint32_t* hits;
    uint32_t  hit_count;
    bool      chosen;
    bool      present;
};

struct xpak_list_t
{
    console_xpak_t* items;
    uint32_t        count;
    uint32_t        capacity;
};

static extra_t g_extra[EXTRA_ZONES] = {};

static uint64_t name_hash(const field_t& name)
{
    return fnv(FNV_BASIS, name.text, name.length);
}

static int32_t wanted_index(const uint64_t* wanted, uint32_t count, uint64_t hash)
{
    uint32_t low = 0;
    uint32_t high = count;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (wanted[middle] < hash)
            low = middle + 1;
        else
            high = middle;
    }

    return low < count && wanted[low] == hash ? (int32_t)low : -1;
}

static bool collect_xpak(const char* name, bool is_dir, void* user)
{
    xpak_list_t* const list = (xpak_list_t*)user;
    const size_t length = strlen(name);
    const size_t suffix = sizeof(XPAK_SUFFIX) - 1;

    if (is_dir || length <= suffix || length - suffix >= NAME_SIZE || strcasecmp(name + length - suffix, XPAK_SUFFIX))
        return true;

    if (list->count == list->capacity)
    {
        const uint32_t grown_capacity = list->capacity ? list->capacity * 2 : 256;
        console_xpak_t* const grown = (console_xpak_t*)codx_heap_realloc(list->items, sizeof(console_xpak_t) * grown_capacity);

        if (!grown)
            return false;

        list->items = grown;
        list->capacity = grown_capacity;
    }

    console_xpak_t& x = list->items[list->count++];

    memset(&x, 0, sizeof(x));
    snprintf(x.name, sizeof(x.name), "%.*s", (int)(length - suffix), name);
    return true;
}

bool t7_stream::xpak_is_open(const char* leaf)
{
    for (int slot = 0; slot < SLOT_COUNT; ++slot)
    {
        char open[NAME_SIZE];

        if (slot_leaf(slot, open, sizeof(open)) && !strcasecmp(open, leaf))
            return true;
    }

    return false;
}

static bool xpak_listed(const extra_t* e, const char* leaf)
{
    for (int i = 0; i < e->listed_count; ++i)
        if (!strcasecmp(e->listed[i], leaf) || (strlen(leaf) > 3 && leaf[2] == '_' && !strcasecmp(e->listed[i], leaf + 3)))
            return true;

    return false;
}

static bool pc_xpak_path(const char* zone, char* path, size_t size)
{
    char file[NAME_SIZE + 8];

    snprintf(file, sizeof(file), "%s.xpak", zone);

    const char* const served = t7_usermaps_file_path(file);

    if (served)
    {
        str_copy(path, size, served);
        return true;
    }

    return t7_usermaps_picture(zone, file, path, size);
}

static bool open_xpak_file(const char* asked, xpak_t* xpak, int* fd)
{
    char error[XPAK_ERROR_SIZE];
    char path[PATH_SIZE];

    str_copy(path, sizeof(path), asked);
    collapse_slashes(path);
    *fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (*fd < 0)
        return false;

    if (t7_xpak_open(xpak, read_fd, (void*)(intptr_t)*fd, error, sizeof(error)) && t7_xpak_load_index(xpak, error, sizeof(error)))
        return true;

    t7_xpak_close(xpak);
    sceKernelClose(*fd);
    *fd = -1;
    return false;
}

static uint64_t* missing_names(const char* zone, uint32_t* count, const bool* usable, uint32_t* source_hits)
{
    uint32_t planned = 0;
    const port_stream_t* const items = t7_zoneload_streams(zone, &planned);
    char path[PATH_SIZE];
    xpak_t pc;
    int fd = -1;

    *count = 0;

    if (!items || !planned)
        return nullptr;

    load_sources();

    const bool own = pc_xpak_path(zone, path, sizeof(path)) && open_xpak_file(path, &pc, &fd);
    uint64_t* const wanted = own ? (uint64_t*)codx_heap_alloc(sizeof(uint64_t) * planned) : nullptr;
    int fds[SOURCES_MAX];

    for (int i = 0; i < SOURCES_MAX; ++i)
        fds[i] = -1;

    for (uint32_t i = 0; i < planned; ++i)
    {
        xpak_entry_t entry;

        if (!items[i].key || (own && t7_xpak_find(&pc, items[i].key, &entry)))
            continue;

        const int source = usable ? source_of(items[i].key, usable) : usable_source(items[i].key, fds);

        if (source >= 0)
        {
            ++source_hits[source];
            continue;
        }

        if (!wanted)
            continue;

        const xpak_index_entry_t* const record = t7_xpak_index_find(&pc, items[i].key);

        if (!record)
            continue;

        record_t r;

        parse_record(record->text, record->length, &r);

        if (r.name.length)
            wanted[(*count)++] = name_hash(r.name);
    }

    for (int i = 0; i < SOURCES_MAX; ++i)
        if (fds[i] >= 0)
            sceKernelClose(fds[i]);

    if (own)
    {
        t7_xpak_close(&pc);
        sceKernelClose(fd);
    }

    if (!wanted)
        return nullptr;

    qsort(wanted, *count, sizeof(uint64_t), compare_u64);

    uint32_t unique = 0;

    for (uint32_t i = 0; i < *count; ++i)
        if (!unique || wanted[unique - 1] != wanted[i])
            wanted[unique++] = wanted[i];

    *count = unique;
    return wanted;
}

static void scan_console_xpak(console_xpak_t* x, const uint64_t* wanted, uint32_t wanted_count, uint8_t* seen)
{
    char path[PATH_SIZE];
    xpak_t xp;
    int fd = -1;

    if (snprintf(path, sizeof(path), "%s/%s.xpak", folder_for(x->name), x->name) >= (int)sizeof(path) || !open_xpak_file(path, &xp, &fd))
        return;

    memset(seen, 0, wanted_count);

    for (size_t i = 0; i < xp.index_count; ++i)
    {
        xpak_entry_t entry;
        const xpak_index_entry_t& record = xp.index[i];

        if (!t7_xpak_find(&xp, record.key, &entry))
            continue;

        record_t r;

        parse_record(record.text, record.length, &r);

        const int32_t at = r.name.length ? wanted_index(wanted, wanted_count, name_hash(r.name)) : -1;

        if (at >= 0 && !seen[at])
        {
            seen[at] = 1;
            ++x->hit_count;
        }
    }

    if (x->hit_count)
    {
        x->hits = (uint32_t*)codx_heap_alloc(sizeof(uint32_t) * x->hit_count);
        x->hit_count = 0;

        for (uint32_t k = 0; x->hits && k < wanted_count; ++k)
            if (seen[k])
                x->hits[x->hit_count++] = k;
    }

    t7_xpak_close(&xp);
    sceKernelClose(fd);
}

struct name_entry_t
{
    uint64_t hash;
    uint32_t xpak;
    uint32_t unused;
};

static constexpr uint32_t NAME_XPAKS_MAX = 1024;
static constexpr size_t NAMES_SHARE = 4;
static constexpr size_t NAME_STACK = 256 * 1024;

static uint8_t g_names_stack[NAME_STACK] __attribute__((aligned(16 * 1024)));
static ScePthread g_names_thread;
static volatile bool g_names_started = false;
static volatile bool g_names_ready = false;
static char (*g_name_xpaks)[NAME_SIZE] = nullptr;
static uint32_t g_name_xpak_count = 0;
static name_entry_t* g_names = nullptr;
static uint32_t g_names_count = 0;

static int compare_names(const void* a, const void* b)
{
    const name_entry_t* const x = (const name_entry_t*)a;
    const name_entry_t* const y = (const name_entry_t*)b;

    if (x->hash != y->hash)
        return x->hash < y->hash ? -1 : 1;

    return x->xpak < y->xpak ? -1 : x->xpak > y->xpak ? 1 : 0;
}

static int compare_order(const void* a, const void* b)
{
    const size_t x = (*(const xpak_index_entry_t* const*)a)->order;
    const size_t y = (*(const xpak_index_entry_t* const*)b)->order;

    return x < y ? -1 : x > y ? 1 : 0;
}

static bool add_matches(const xpak_t* xp, match_t* matches, uint32_t capacity, uint32_t* count)
{
    const xpak_index_entry_t** const ordered = (const xpak_index_entry_t**)codx_heap_alloc(sizeof(void*) * (xp->index_count ? xp->index_count : 1));

    if (!ordered)
        return false;

    for (size_t i = 0; i < xp->index_count; ++i)
        ordered[i] = &xp->index[i];

    qsort(ordered, xp->index_count, sizeof(*ordered), compare_order);

    bool fits = true;

    for (size_t i = 0; i < xp->index_count && fits; ++i)
    {
        const xpak_index_entry_t& record = *ordered[i];
        xpak_entry_t entry;
        record_t r;

        if (!t7_xpak_find(xp, record.key, &entry))
            continue;

        parse_record(record.text, record.length, &r);

        if (!r.name.length)
            continue;

        const uint64_t shape = shape_of(&r);
        size_t at = 0;
        field_t name;

        while (next_name(record.text, record.length, &at, &name))
        {
            if (*count == capacity)
            {
                fits = false;
                break;
            }

            r.name = name;
            matches[(*count)++] = match_t { record.key, identity(&r, record.key, false), identity(&r, record.key, true), stem_identity(&r, record.key), shape, r.size };
        }
    }

    codx_free(ordered);
    return fits;
}

static void collect_console_xpaks(xpak_list_t* list, uint32_t* folder_ends = nullptr)
{
    dir_each((const char*)(base_address() + t7_addr::assets::zoneFolder), collect_xpak, list);

    if (folder_ends)
        folder_ends[0] = list->count;

    for (int dlc = 0; dlc < DLC_FOLDERS; ++dlc)
    {
        char folder[PATH_SIZE];

        if (snprintf(folder, sizeof(folder), DLC_ZONE_FOLDER, dlc) < (int)sizeof(folder))
            dir_each(folder, collect_xpak, list);

        if (folder_ends)
            folder_ends[dlc + 1] = list->count;
    }
}

static void* names_main(void*)
{
    size_t size = 0;
    uint8_t* const block = (uint8_t*)t7_zoneload_cache(&size);
    const size_t names_bytes = sizeof(char[NAME_SIZE]) * NAME_XPAKS_MAX;
    xpak_list_t list = {};
    uint32_t folder_ends[DLC_FOLDERS + 1] = {};

    collect_console_xpaks(&list, folder_ends);

    if (!block || size <= names_bytes || list.count > NAME_XPAKS_MAX)
    {
        codx_free(list.items);
        return nullptr;
    }

    char (*const xpaks)[NAME_SIZE] = (char (*)[NAME_SIZE])block;
    name_entry_t* const entries = (name_entry_t*)(block + names_bytes);
    const size_t names_end = (size / NAMES_SHARE) & ~(size_t)(alignof(match_t) - 1);
    match_xpak_t* const match_xpaks = (match_xpak_t*)(block + names_end);
    match_t* const matches = (match_t*)(match_xpaks + NAME_XPAKS_MAX);
    const uint32_t match_capacity = (uint32_t)((size - names_end - sizeof(match_xpak_t) * NAME_XPAKS_MAX) / sizeof(match_t));
    const uint32_t capacity = (uint32_t)((names_end - names_bytes) / sizeof(name_entry_t));
    uint32_t match_count = 0;
    uint32_t match_xpak_count = 0;
    bool matches_fit = true;
    uint32_t count = 0;
    bool full = false;

    for (uint32_t i = 0; i < list.count && !full; ++i)
    {
        char path[PATH_SIZE];
        xpak_t xp;
        int fd = -1;

        char folder[PATH_SIZE];
        int at = 0;

        while (at < DLC_FOLDERS && i >= folder_ends[at])
            ++at;

        if (at)
            snprintf(folder, sizeof(folder), DLC_ZONE_FOLDER, at - 1);
        else
            str_copy(folder, sizeof(folder), (const char*)(base_address() + t7_addr::assets::zoneFolder));

        str_copy(xpaks[i], NAME_SIZE, list.items[i].name);

        if (snprintf(path, sizeof(path), "%s/%s.xpak", folder, list.items[i].name) >= (int)sizeof(path) || !open_xpak_file(path, &xp, &fd))
            continue;

        if (matches_fit)
        {
            match_xpak_t& x = match_xpaks[match_xpak_count];

            collapse_slashes(path);
            str_copy(x.path, sizeof(x.path), path);
            x.first = match_count;
            matches_fit = add_matches(&xp, matches, match_capacity, &match_count);
            x.count = match_count - x.first;
            match_xpak_count += matches_fit;
        }

        for (size_t r = 0; r < xp.index_count; ++r)
        {
            xpak_entry_t entry;
            const xpak_index_entry_t& record = xp.index[r];

            if (!t7_xpak_find(&xp, record.key, &entry))
                continue;

            record_t parsed;

            parse_record(record.text, record.length, &parsed);

            if (!parsed.name.length)
                continue;

            if (count == capacity)
            {
                full = true;
                break;
            }

            entries[count].hash = name_hash(parsed.name);
            entries[count].xpak = i;
            entries[count].unused = 0;
            ++count;
        }

        t7_xpak_close(&xp);
        sceKernelClose(fd);
    }

    const uint32_t xpak_count = list.count;

    codx_free(list.items);

    g_matches = matches;
    g_match_xpaks = match_xpaks;
    g_match_xpak_count = match_xpak_count;
    __sync_synchronize();
    g_matches_ready = match_xpak_count != 0;

    if (full)
        return nullptr;

    qsort(entries, count, sizeof(name_entry_t), compare_names);

    uint32_t unique = 0;

    for (uint32_t i = 0; i < count; ++i)
        if (!unique || entries[unique - 1].hash != entries[i].hash || entries[unique - 1].xpak != entries[i].xpak)
            entries[unique++] = entries[i];

    g_name_xpaks = xpaks;
    g_name_xpak_count = xpak_count;
    g_names = entries;
    g_names_count = unique;
    __sync_synchronize();
    g_names_ready = true;
    return nullptr;
}

void t7_stream_names_prepare()
{
    size_t size = 0;

    if (g_names_started || !t7_zoneload_cache(&size))
        return;

    g_names_started = thread_start_background(&g_names_thread, names_main, "codx_xpaknames", g_names_stack, sizeof(g_names_stack));
}

static bool names_from_index(xpak_list_t* list, const uint64_t* wanted, uint32_t wanted_count)
{
    if (!g_names_ready)
        return false;

    list->items = (console_xpak_t*)codx_heap_calloc(g_name_xpak_count ? g_name_xpak_count : 1, sizeof(console_xpak_t));

    if (!list->items)
        return false;

    list->count = g_name_xpak_count;
    list->capacity = g_name_xpak_count;

    for (uint32_t i = 0; i < g_name_xpak_count; ++i)
        str_copy(list->items[i].name, NAME_SIZE, g_name_xpaks[i]);

    for (int pass = 0; pass < 2; ++pass)
    {
        for (uint32_t k = 0; k < wanted_count; ++k)
        {
            uint32_t lo = 0;
            uint32_t hi = g_names_count;

            while (lo < hi)
            {
                const uint32_t mid = lo + (hi - lo) / 2;

                if (g_names[mid].hash < wanted[k])
                    lo = mid + 1;
                else
                    hi = mid;
            }

            for (uint32_t j = lo; j < g_names_count && g_names[j].hash == wanted[k]; ++j)
            {
                console_xpak_t& x = list->items[g_names[j].xpak];

                if (pass)
                {
                    if (x.hits)
                        x.hits[x.hit_count++] = k;
                }
                else
                {
                    ++x.hit_count;
                }
            }
        }

        if (pass)
            break;

        for (uint32_t i = 0; i < list->count; ++i)
        {
            console_xpak_t& x = list->items[i];

            x.hits = x.hit_count ? (uint32_t*)codx_heap_alloc(sizeof(uint32_t) * x.hit_count) : nullptr;
            x.hit_count = 0;
        }
    }

    return true;
}

void t7_stream::compute_extras(extra_t* e)
{
    uint32_t wanted_count = 0;
    uint32_t source_hits[SOURCES_MAX] = {};
    uint32_t used_hits[SOURCES_MAX] = {};
    bool usable[SOURCES_MAX] = {};
    bool found = false;
    int budget = free_slots() - SLOT_RESERVE;

    codx_free(missing_names(e->zone, &wanted_count, nullptr, source_hits));
    e->computed = true;

    for (int i = 0; i < SOURCES_MAX && !found; ++i)
        found = source_hits[i] != 0;

    if (found)
    {
        const bool present = xpak_listed(e, SOURCE_SLOT);
        const bool added = !present && budget > 0 && e->count < EXTRA_MAX;

        if (added)
        {
            str_copy(e->names[e->count++], NAME_SIZE, SOURCE_SLOT);
            --budget;
        }
        else if (!present)
        {
            log_warning("maps", "%s: too many xpaks are open, some textures and models stay low detail", e->zone);
        }

        for (int i = 0; i < g_source_count; ++i)
        {
            usable[i] = (present || added) && source_hits[i];
        }
    }

    uint64_t* const wanted = missing_names(e->zone, &wanted_count, usable, used_hits);

    if (!wanted || !wanted_count)
    {
        codx_free(wanted);
        return;
    }

    xpak_list_t list = {};
    uint8_t* const covered = (uint8_t*)codx_heap_calloc(wanted_count, 1);
    uint8_t* const seen = (uint8_t*)codx_heap_alloc(wanted_count);

    const bool indexed = covered && seen && names_from_index(&list, wanted, wanted_count);

    if (covered && seen && !indexed)
        collect_console_xpaks(&list);

    for (uint32_t i = 0; covered && seen && i < list.count; ++i)
    {
        console_xpak_t& x = list.items[i];

        x.present = xpak_is_open(x.name) || xpak_listed(e, x.name) || !strcasecmp(x.name, e->zone);

        if (!indexed)
            scan_console_xpak(&x, wanted, wanted_count, seen);

        if (x.present)
            for (uint32_t k = 0; k < x.hit_count; ++k)
                covered[x.hits[k]] = 1;
    }

    const int console_limit = e->count + (budget < CONSOLE_EXTRA_MAX ? (budget > 0 ? budget : 0) : CONSOLE_EXTRA_MAX);

    while (covered && e->count < EXTRA_MAX && e->count < console_limit)
    {
        int32_t best = -1;
        uint32_t best_gain = 0;

        for (uint32_t i = 0; i < list.count; ++i)
        {
            const console_xpak_t& x = list.items[i];
            uint32_t gain = 0;

            if (x.present || x.chosen)
                continue;

            for (uint32_t k = 0; k < x.hit_count; ++k)
                gain += covered[x.hits[k]] ? 0 : 1;

            if (gain > best_gain)
            {
                best_gain = gain;
                best = (int32_t)i;
            }
        }

        if (best < 0)
            break;

        console_xpak_t& x = list.items[best];

        x.chosen = true;

        for (uint32_t k = 0; k < x.hit_count; ++k)
            covered[x.hits[k]] = 1;

        str_copy(e->names[e->count++], NAME_SIZE, x.name);
    }

    for (uint32_t i = 0; i < list.count; ++i)
        codx_free(list.items[i].hits);

    codx_free(list.items);
    codx_free(covered);
    codx_free(seen);
    codx_free(wanted);
}

extra_t* t7_stream::extras_for(const char* zone)
{
    uint32_t planned = 0;

    if (!t7_zoneload_streams(zone, &planned) || !planned)
        return nullptr;

    for (int i = 0; i < EXTRA_ZONES; ++i)
        if (g_extra[i].zone[0] && !strcasecmp(g_extra[i].zone, zone))
            return &g_extra[i];

    for (int i = 0; i < EXTRA_ZONES; ++i)
        if (!g_extra[i].zone[0])
        {
            str_copy(g_extra[i].zone, sizeof(g_extra[i].zone), zone);
            return &g_extra[i];
        }

    return nullptr;
}
