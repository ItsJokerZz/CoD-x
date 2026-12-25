#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/pcpatch.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/console/command_shared.hpp"
#include "SHARED/memory/arena.hpp"
#include "SHARED/memory/heap.hpp"
#include "SHARED/core/utilities.hpp"

static constexpr int ENTRIES = 48;
static constexpr size_t NAME_SIZE = 64;
static constexpr size_t PATH_SIZE = 288;
static constexpr size_t PIECE_ALIGN = 64;
static constexpr size_t EXTRA_NEEDED = 2048ull * 1024 * 1024;
static constexpr size_t SHARE_NUMERATOR = 2;
static constexpr size_t SHARE_DENOMINATOR = 5;
static constexpr size_t SIZE_MINIMUM = 512ull * 1024 * 1024;
static constexpr size_t SIZE_MAXIMUM = 2048ull * 1024 * 1024;
static constexpr size_t SIZE_ALIGN = 2ull * 1024 * 1024;
static constexpr size_t COPY_CHUNK = 8ull * 1024 * 1024;

static constexpr size_t ITEM_EXTRA_NEEDED = 2048ull * 1024 * 1024;
static constexpr size_t ITEM_SHARE_DENOMINATOR = 5;
static constexpr size_t ITEM_SIZE_MINIMUM = 256ull * 1024 * 1024;
static constexpr size_t ITEM_SIZE_MAXIMUM = 2048ull * 1024 * 1024;
static constexpr uint32_t ITEM_SLOTS = 131072;
static constexpr uint32_t ITEM_PROBES = 32;
static constexpr int ITEM_FLIGHTS = 64;
static constexpr size_t ITEM_ALIGN = 256;
static constexpr uint64_t ITEM_FNV_OFFSET = 0xcbf29ce484222325ull;
static constexpr uint64_t ITEM_FNV_PRIME = 0x100000001b3ull;
static constexpr int ITEM_CLEAR_WAITS = 2000;
static constexpr uint32_t ITEM_CLEAR_WAIT_US = 1000;
static constexpr size_t ITEM_MAP_SIZE = 64;
static constexpr size_t FILE_EXTRA_NEEDED = 2048ull * 1024 * 1024;
static constexpr size_t FILE_SHARE_DENOMINATOR = 6;
static constexpr size_t FILE_SIZE_MINIMUM = 256ull * 1024 * 1024;
static constexpr size_t FILE_SIZE_MAXIMUM = 1536ull * 1024 * 1024;
static constexpr uint32_t FILE_SLOTS = 65536;
static constexpr uint32_t FILE_PROBES = 8;
static constexpr int FILE_FLIGHTS = 64;
static constexpr uint64_t FILE_LARGEST_SHARE = 8;
static constexpr uint64_t FILE_ALIGN = 64;

struct file_id_t
{
    uint64_t size;
    int64_t  seconds;
    int64_t  nanoseconds;
};

struct entry_t
{
    char           zone[NAME_SIZE];
    char           path[PATH_SIZE];
    bool           empty;
    uint64_t       context;
    file_id_t      file;
    file_id_t      patch;
    uint8_t*       memory;
    uint64_t       size;
    uint8_t        header[PCWALK_HEADER_SIZE];
    port_stream_t* streams;
    uint32_t       stream_count;
    uint64_t*      console_sets;
    uint32_t       console_count;
    uint8_t*       state;
    size_t         state_size;
    uint64_t       stamp;
    bool           pinned;
};

static heap_t g_heap = {};
static bool g_ready = false;
static size_t g_capacity = 0;
static entry_t g_entries[ENTRIES] = {};
static uint64_t g_stamp = 0;
static volatile int g_lock = 0;

static void lock()
{
    while (__sync_lock_test_and_set(&g_lock, 1))
        sceKernelUsleep(50);
}

static void unlock()
{
    __sync_lock_release(&g_lock);
}

static size_t align_up(size_t value, size_t step)
{
    return (value + step - 1) / step * step;
}

static size_t items_wanted(size_t extra);
static bool items_attach(uint8_t* block, size_t size);
static size_t files_wanted(size_t extra);
static void files_attach(uint8_t* block, size_t size);

size_t t7_zonecache_reserve(size_t extra)
{
    if (g_ready || extra < EXTRA_NEEDED)
        return 0;

    size_t wanted = extra / SHARE_DENOMINATOR * SHARE_NUMERATOR;

    if (wanted < SIZE_MINIMUM)
        wanted = SIZE_MINIMUM;

    if (wanted > SIZE_MAXIMUM)
        wanted = SIZE_MAXIMUM;

    wanted &= ~(SIZE_ALIGN - 1);

    const size_t items = items_wanted(extra);
    const size_t files = files_wanted(extra);
    char info[ARENA_INFO_SIZE];
    size_t mapped = 0;
    void* const block = arena_map_block(wanted + items + files, wanted + items + files, &mapped, info, sizeof(info));

    if (!block)
        return 0;

    const size_t zones = mapped > items + files ? mapped - items - files : mapped;

    heap_init(&g_heap, block, zones);
    g_capacity = zones;
    g_ready = true;

    if (mapped > zones)
    {
        items_attach((uint8_t*)block + zones, items);
        files_attach((uint8_t*)block + zones + items, mapped - zones - items);
    }

    return mapped;
}

bool t7_zonecache_ready()
{
    return g_ready;
}

static void file_id(const char* path, file_id_t* id)
{
    memset(id, 0, sizeof(*id));

    SceKernelStat st;

    if (!path || sceKernelStat(path, &st) != SCE_OK)
        return;

    id->size = (uint64_t)st.st_size;
    id->seconds = (int64_t)st.st_mtim.tv_sec;
    id->nanoseconds = (int64_t)st.st_mtim.tv_nsec;
}

static void patch_id(const char* path, file_id_t* id)
{
    char patch[PATH_SIZE];

    memset(id, 0, sizeof(*id));

    if (t7_pcpatch_path(path, patch, sizeof(patch)))
        file_id(patch, id);
}

static bool same_id(const file_id_t& a, const file_id_t& b)
{
    return a.size == b.size && a.seconds == b.seconds && a.nanoseconds == b.nanoseconds;
}

static void drop(entry_t& e)
{
    if (e.memory)
        heap_free(&g_heap, e.memory);

    memset(&e, 0, sizeof(e));
}

static void fill_view(const entry_t& e, zonecache_view_t* view)
{
    view->data = e.memory;
    view->size = e.size;
    view->header = e.header;
    view->streams = e.streams;
    view->stream_count = e.stream_count;
    view->console_sets = e.console_sets;
    view->console_count = e.console_count;
    view->state = e.state;
    view->state_size = e.state_size;
}

static bool same_zone(const entry_t& e, const char* zone, const char* path, bool empty)
{
    return e.memory && e.empty == empty && !strcasecmp(e.zone, zone) && !strcmp(e.path, path);
}

bool t7_zonecache_find(const char* zone, const char* path, bool empty, uint64_t context, zonecache_view_t* view)
{
    if (!g_ready || !zone || !path)
        return false;

    file_id_t file;
    file_id_t patch;

    file_id(path, &file);
    patch_id(path, &patch);

    if (!file.size)
        return false;

    lock();

    bool found = false;

    for (entry_t& e : g_entries)
    {
        if (!same_zone(e, zone, path, empty))
            continue;

        if (e.context != context || !same_id(e.file, file) || !same_id(e.patch, patch))
        {
            drop(e);
            continue;
        }

        e.stamp = ++g_stamp;
        e.pinned = true;
        fill_view(e, view);
        found = true;
        break;
    }

    unlock();

    return found;
}

static int oldest_unpinned()
{
    int oldest = -1;

    for (int i = 0; i < ENTRIES; ++i)
        if (g_entries[i].memory && !g_entries[i].pinned && (oldest < 0 || g_entries[i].stamp < g_entries[oldest].stamp))
            oldest = i;

    return oldest;
}

static bool copy_output(const zb_output_t* output, uint8_t* out)
{
    zb_output_t reader = *output;

    for (uint64_t at = 0; at < output->size; at += COPY_CHUNK)
    {
        const uint64_t left = output->size - at;
        const size_t take = (size_t)(left < COPY_CHUNK ? left : COPY_CHUNK);

        if (!zb_output_read(&reader, at, out + at, take))
            return false;
    }

    return true;
}

bool t7_zonecache_store(const char* zone, const char* path, bool empty, uint64_t context, const zb_output_t* output, const uint8_t* header,
    const port_stream_t* streams, uint32_t stream_count, const uint64_t* console_sets, uint32_t console_count, const uint8_t* state, size_t state_size,
    zonecache_view_t* view)
{
    if (!g_ready || !zone || !path || !output || !header)
        return false;

    if (strlen(zone) >= NAME_SIZE || strlen(path) >= PATH_SIZE)
        return false;

    const size_t data_size = align_up((size_t)output->size, PIECE_ALIGN);
    const size_t streams_size = align_up(sizeof(port_stream_t) * (size_t)stream_count, PIECE_ALIGN);
    const size_t sets_size = align_up(sizeof(uint64_t) * (size_t)console_count, PIECE_ALIGN);
    const size_t total = data_size + streams_size + sets_size + state_size;

    if (!total || total > g_capacity)
        return false;

    file_id_t file;
    file_id_t patch;

    file_id(path, &file);
    patch_id(path, &patch);

    if (!file.size)
        return false;

    lock();

    for (entry_t& e : g_entries)
        if (same_zone(e, zone, path, empty) && !e.pinned)
            drop(e);

    uint8_t* memory = (uint8_t*)heap_alloc(&g_heap, total);

    while (!memory)
    {
        const int oldest = oldest_unpinned();

        if (oldest < 0)
            break;

        drop(g_entries[oldest]);
        memory = (uint8_t*)heap_alloc(&g_heap, total);
    }

    int slot = -1;

    for (int i = 0; i < ENTRIES && slot < 0 && memory; ++i)
        if (!g_entries[i].memory)
            slot = i;

    if (slot < 0 && memory)
    {
        slot = oldest_unpinned();

        if (slot >= 0)
            drop(g_entries[slot]);
    }

    if (!memory || slot < 0)
    {
        if (memory)
            heap_free(&g_heap, memory);

        unlock();
        return false;
    }

    if (!copy_output(output, memory))
    {
        heap_free(&g_heap, memory);
        unlock();
        return false;
    }

    entry_t& e = g_entries[slot];

    memset(&e, 0, sizeof(e));
    str_copy(e.zone, sizeof(e.zone), zone);
    str_copy(e.path, sizeof(e.path), path);
    e.empty = empty;
    e.context = context;
    e.file = file;
    e.patch = patch;
    e.memory = memory;
    e.size = output->size;
    memcpy(e.header, header, PCWALK_HEADER_SIZE);
    e.streams = stream_count ? (port_stream_t*)(memory + data_size) : nullptr;
    e.stream_count = stream_count;
    e.console_sets = console_count ? (uint64_t*)(memory + data_size + streams_size) : nullptr;
    e.console_count = console_count;
    e.state = state_size ? memory + data_size + streams_size + sets_size : nullptr;
    e.state_size = state_size;
    e.stamp = ++g_stamp;
    e.pinned = true;

    if (stream_count)
        memcpy(e.streams, streams, sizeof(port_stream_t) * stream_count);

    if (console_count)
        memcpy(e.console_sets, console_sets, sizeof(uint64_t) * console_count);

    if (state_size)
        memcpy(e.state, state, state_size);

    fill_view(e, view);

    unlock();

    return true;
}

void t7_zonecache_release()
{
    if (!g_ready)
        return;

    lock();

    for (entry_t& e : g_entries)
        e.pinned = false;

    unlock();
}

struct item_slot_t
{
    uint64_t id;
    uint64_t pos;
    uint64_t size;
};

static uint8_t* g_items = nullptr;
static uint64_t g_items_capacity = 0;
static uint64_t g_items_head = 0;
static item_slot_t* g_item_slots = nullptr;
static uint64_t g_item_flights[ITEM_FLIGHTS] = {};
static bool g_item_flight_used[ITEM_FLIGHTS] = {};
static volatile int g_item_lock = 0;
static volatile int g_items_in_flight = 0;
static char g_items_map[ITEM_MAP_SIZE] = "";

static void item_lock()
{
    while (__sync_lock_test_and_set(&g_item_lock, 1))
        sceKernelUsleep(10);
}

static void item_unlock()
{
    __sync_lock_release(&g_item_lock);
}

static size_t items_wanted(size_t extra)
{
    if (extra < ITEM_EXTRA_NEEDED)
        return 0;

    size_t wanted = extra / ITEM_SHARE_DENOMINATOR;

    if (wanted < ITEM_SIZE_MINIMUM)
        wanted = ITEM_SIZE_MINIMUM;

    if (wanted > ITEM_SIZE_MAXIMUM)
        wanted = ITEM_SIZE_MAXIMUM;

    return wanted & ~(SIZE_ALIGN - 1);
}

static bool items_attach(uint8_t* block, size_t size)
{
    const size_t table = align_up(sizeof(item_slot_t) * ITEM_SLOTS, ITEM_ALIGN);

    if (g_items || !block || size <= table)
        return false;

    g_item_slots = (item_slot_t*)block;
    memset(g_item_slots, 0, sizeof(item_slot_t) * ITEM_SLOTS);
    g_items = block + table;
    g_items_capacity = size - table;
    g_items_head = 0;

    return true;
}

static uint64_t item_mix(uint64_t hash, const void* data, size_t size)
{
    const uint8_t* const bytes = (const uint8_t*)data;

    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * ITEM_FNV_PRIME;

    return hash;
}

uint64_t t7_itemcache_id(const port_stream_t* s)
{
    uint64_t hash = ITEM_FNV_OFFSET;

    hash = item_mix(hash, &s->key, sizeof(s->key));
    hash = item_mix(hash, &s->pc_size, sizeof(s->pc_size));
    hash = item_mix(hash, &s->ps4_size, sizeof(s->ps4_size));
    hash = item_mix(hash, &s->kind, sizeof(s->kind));
    hash = item_mix(hash, &s->wrapped_kind, sizeof(s->wrapped_kind));
    hash = item_mix(hash, &s->image_count, sizeof(s->image_count));
    hash = item_mix(hash, &s->first_mip, sizeof(s->first_mip));
    hash = item_mix(hash, &s->end_mip, sizeof(s->end_mip));
    hash = item_mix(hash, s->data, sizeof(s->data));

    for (uint8_t i = 0; i < s->image_count && i < PORT_WRAPPED_IMAGES; ++i)
        hash = item_mix(hash, &s->images[i], sizeof(s->images[i]));

    return hash ? hash : 1;
}

static bool item_live(const item_slot_t& slot)
{
    return slot.id && g_items_head <= slot.pos + g_items_capacity;
}

static const item_slot_t* item_find(uint64_t id)
{
    for (uint32_t i = 0; i < ITEM_PROBES; ++i)
    {
        const item_slot_t& slot = g_item_slots[(id + i) & (ITEM_SLOTS - 1)];

        if (!slot.id)
            return nullptr;

        if (slot.id == id && item_live(slot))
            return &slot;
    }

    return nullptr;
}

bool t7_itemcache_copy(uint64_t id, uint8_t* dest, size_t size)
{
    if (!g_items)
        return false;

    bool found = false;

    item_lock();

    const item_slot_t* const slot = item_find(id);

    if (slot && slot->size == size)
    {
        memcpy(dest, g_items + slot->pos % g_items_capacity, size);
        found = true;
    }

    item_unlock();

    return found;
}

uint8_t* t7_itemcache_begin(size_t size, uint64_t* pos)
{
    if (!g_items || !size || size > g_items_capacity / 8)
        return nullptr;

    const uint64_t need = align_up(size, ITEM_ALIGN);
    uint8_t* buffer = nullptr;

    item_lock();

    uint64_t start = g_items_head;
    const uint64_t at = start % g_items_capacity;

    if (at + need > g_items_capacity)
        start += g_items_capacity - at;

    const uint64_t end = start + need;
    int free_flight = -1;
    bool blocked = false;

    for (int i = 0; i < ITEM_FLIGHTS && !blocked; ++i)
    {
        if (!g_item_flight_used[i])
        {
            if (free_flight < 0)
                free_flight = i;
        }
        else if (end > g_item_flights[i] + g_items_capacity)
        {
            blocked = true;
        }
    }

    if (!blocked && free_flight >= 0)
    {
        g_item_flights[free_flight] = start;
        g_item_flight_used[free_flight] = true;
        g_items_head = end;
        *pos = start;
        buffer = g_items + start % g_items_capacity;
        __sync_fetch_and_add(&g_items_in_flight, 1);
    }

    item_unlock();

    return buffer;
}

void t7_itemcache_end(uint64_t id, uint64_t pos, uint8_t* buffer, size_t size, bool keep)
{
    if (!buffer)
        return;

    item_lock();

    for (int i = 0; i < ITEM_FLIGHTS; ++i)
        if (g_item_flight_used[i] && g_item_flights[i] == pos)
        {
            g_item_flight_used[i] = false;
            break;
        }

    if (keep && g_items_head <= pos + g_items_capacity)
    {
        item_slot_t* target = nullptr;

        for (uint32_t i = 0; i < ITEM_PROBES && !target; ++i)
        {
            item_slot_t* const slot = &g_item_slots[(id + i) & (ITEM_SLOTS - 1)];

            if (slot->id == id || !item_live(*slot))
                target = slot;
        }

        if (!target)
        {
            target = &g_item_slots[id & (ITEM_SLOTS - 1)];

            for (uint32_t i = 1; i < ITEM_PROBES; ++i)
            {
                item_slot_t* const slot = &g_item_slots[(id + i) & (ITEM_SLOTS - 1)];

                if (slot->pos < target->pos)
                    target = slot;
            }
        }

        target->pos = pos;
        target->size = size;
        target->id = id;
    }

    item_unlock();

    __sync_fetch_and_sub(&g_items_in_flight, 1);
}

void t7_itemcache_level(const char* map)
{
    if (!g_items || !map || !map[0] || !strcasecmp(map, t7_cmd::FRONTEND_MAP))
        return;

    const bool same = !strcasecmp(g_items_map, map);

    str_copy(g_items_map, sizeof(g_items_map), map);

    if (same)
        return;

    for (int i = 0; i < ITEM_CLEAR_WAITS && g_items_in_flight; ++i)
        sceKernelUsleep(ITEM_CLEAR_WAIT_US);

    item_lock();

    if (!g_items_in_flight)
    {
        memset(g_item_slots, 0, sizeof(item_slot_t) * ITEM_SLOTS);
        memset(g_item_flight_used, 0, sizeof(g_item_flight_used));
        g_items_head = 0;
    }

    item_unlock();
}

struct file_slot_t
{
    uint64_t id;
    uint64_t pos;
    uint64_t size;
};

static file_slot_t* g_file_slots = nullptr;
static uint8_t* g_files = nullptr;
static uint64_t g_files_capacity = 0;
static uint64_t g_files_head = 0;
static uint64_t g_file_flights[FILE_FLIGHTS] = {};
static bool g_file_flight_used[FILE_FLIGHTS] = {};
static volatile int g_file_lock = 0;

static void file_lock()
{
    while (__sync_lock_test_and_set(&g_file_lock, 1))
        sceKernelUsleep(10);
}

static void file_unlock()
{
    __sync_lock_release(&g_file_lock);
}

static size_t files_wanted(size_t extra)
{
    if (extra < FILE_EXTRA_NEEDED)
        return 0;

    size_t wanted = extra / FILE_SHARE_DENOMINATOR;

    if (wanted < FILE_SIZE_MINIMUM)
        wanted = FILE_SIZE_MINIMUM;

    if (wanted > FILE_SIZE_MAXIMUM)
        wanted = FILE_SIZE_MAXIMUM;

    return wanted & ~(SIZE_ALIGN - 1);
}

static void files_attach(uint8_t* block, size_t size)
{
    const size_t table = ((size_t)FILE_SLOTS * sizeof(file_slot_t) + SIZE_ALIGN - 1) & ~(SIZE_ALIGN - 1);

    if (!block || size <= table * 2)
        return;

    memset(block, 0, table);
    g_file_slots = (file_slot_t*)block;
    g_files_capacity = size - table;
    g_files = block + table;
}

static bool file_live(const file_slot_t& slot)
{
    return slot.id && g_files_head <= slot.pos + g_files_capacity;
}

bool t7_filecache_ready()
{
    return g_files != nullptr;
}

uint64_t t7_filecache_id(const char* path, uint64_t offset, uint64_t size)
{
    uint64_t hash = ITEM_FNV_OFFSET;

    for (const char* c = path; c && *c; ++c)
        hash = (hash ^ (uint8_t)*c) * ITEM_FNV_PRIME;

    const uint64_t values[2] = { offset, size };

    for (uint64_t value : values)
        for (int i = 0; i < 8; ++i)
            hash = (hash ^ ((value >> (i * 8)) & 0xff)) * ITEM_FNV_PRIME;

    return hash ? hash : 1;
}

bool t7_filecache_copy(uint64_t id, void* dest, uint64_t size)
{
    if (!g_files || !dest || !size)
        return false;

    file_lock();

    for (uint32_t i = 0; i < FILE_PROBES; ++i)
    {
        const file_slot_t& slot = g_file_slots[(id + i) & (FILE_SLOTS - 1)];

        if (slot.id == id && slot.size == size && file_live(slot))
        {
            memcpy(dest, g_files + slot.pos % g_files_capacity, (size_t)size);
            file_unlock();
            return true;
        }
    }

    file_unlock();
    return false;
}

uint8_t* t7_filecache_begin(uint64_t size, uint64_t* pos)
{
    if (!g_files || !size || size > g_files_capacity / FILE_LARGEST_SHARE)
        return nullptr;

    const uint64_t aligned = (size + FILE_ALIGN - 1) & ~(FILE_ALIGN - 1);

    file_lock();

    const uint64_t start = g_files_head;
    const uint64_t end = start + aligned;

    if (end > g_files_capacity)
    {
        file_unlock();
        return nullptr;
    }

    int free_flight = -1;

    for (int i = 0; i < FILE_FLIGHTS; ++i)
    {
        if (!g_file_flight_used[i])
        {
            if (free_flight < 0)
                free_flight = i;
            continue;
        }

        if (end > g_file_flights[i] + g_files_capacity)
        {
            file_unlock();
            return nullptr;
        }
    }

    if (free_flight < 0)
    {
        file_unlock();
        return nullptr;
    }

    g_file_flights[free_flight] = start;
    g_file_flight_used[free_flight] = true;
    g_files_head = end;
    file_unlock();
    *pos = start;
    return g_files + start % g_files_capacity;
}

void t7_filecache_end(uint64_t id, uint64_t pos, uint64_t size, bool keep)
{
    if (!g_files)
        return;

    file_lock();

    for (int i = 0; i < FILE_FLIGHTS; ++i)
        if (g_file_flight_used[i] && g_file_flights[i] == pos)
        {
            g_file_flight_used[i] = false;
            break;
        }

    if (keep && g_files_head <= pos + g_files_capacity)
    {
        file_slot_t* target = nullptr;

        for (uint32_t i = 0; i < FILE_PROBES && !target; ++i)
        {
            file_slot_t* const slot = &g_file_slots[(id + i) & (FILE_SLOTS - 1)];

            if (slot->id == id || !file_live(*slot))
                target = slot;
        }

        if (!target)
        {
            target = &g_file_slots[id & (FILE_SLOTS - 1)];

            for (uint32_t i = 1; i < FILE_PROBES; ++i)
            {
                file_slot_t* const slot = &g_file_slots[(id + i) & (FILE_SLOTS - 1)];

                if (slot->pos < target->pos)
                    target = slot;
            }
        }

        target->id = id;
        target->pos = pos;
        target->size = size;
    }

    file_unlock();
}

static char g_files_map[ITEM_MAP_SIZE] = "";

void t7_filecache_level(const char* map)
{
    if (!g_files)
        return;

    file_lock();

    bool flights = false;

    for (int i = 0; i < FILE_FLIGHTS; ++i)
        flights = flights || g_file_flight_used[i];

    const bool level = map && map[0] && strcasecmp(map, t7_cmd::FRONTEND_MAP);

    if (level && strcasecmp(g_files_map, map) && !flights)
    {
        memset(g_file_slots, 0, sizeof(file_slot_t) * FILE_SLOTS);
        g_files_head = 0;
        str_copy(g_files_map, sizeof(g_files_map), map);
    }

    file_unlock();
}
