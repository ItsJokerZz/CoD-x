#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zone_internal.hpp"

using namespace t7_zones;

static constexpr size_t LANGUAGE_PREFIX_LENGTH = 3;

zoneload_streams_t t7_zones::g_streams[STREAM_SETS] = {};
static uint64_t g_stream_stamp = 0;

static constexpr int RETIRED_MAX = STREAM_SETS * 2;

heap_t t7_zones::g_record_pool = {};
bool t7_zones::g_record_pool_ready = false;
static volatile int g_record_lock = 0;
static port_stream_t* g_retired[RETIRED_MAX] = {};

static void record_lock()
{
    while (__sync_lock_test_and_set(&g_record_lock, 1))
        sceKernelUsleep(50);
}

static void record_unlock()
{
    __sync_lock_release(&g_record_lock);
}

port_stream_t* t7_zones::records_alloc(uint32_t count)
{
    const size_t size = sizeof(port_stream_t) * (size_t)count;
    void* records = nullptr;

    record_lock();

    if (g_record_pool_ready)
        records = heap_alloc(&g_record_pool, size);

    record_unlock();

    return (port_stream_t*)(records ? records : codx_heap_alloc(size));
}

void t7_zones::records_free(port_stream_t* records)
{
    if (!records)
        return;

    record_lock();

    const bool pooled = g_record_pool_ready && heap_owns(&g_record_pool, records);

    if (pooled)
        heap_free(&g_record_pool, records);

    record_unlock();

    if (!pooled)
        codx_free(records);
}

void* t7_zoneload_scratch_alloc(size_t size)
{
    void* pointer = nullptr;

    record_lock();

    if (g_record_pool_ready)
        pointer = heap_alloc(&g_record_pool, size);

    record_unlock();

    return pointer;
}

bool t7_zoneload_scratch_free(void* pointer)
{
    if (!pointer)
        return true;

    record_lock();

    const bool pooled = g_record_pool_ready && heap_owns(&g_record_pool, pointer);

    if (pooled)
        heap_free(&g_record_pool, pointer);

    record_unlock();

    return pooled;
}

static constexpr uint32_t INDEX_EMPTY = 0xFFFFFFFFu;
static constexpr uint32_t INDEX_MIN = 16;
static constexpr uint64_t INDEX_MIX = 0x9E3779B97F4A7C15ull;
static constexpr int INDEX_SHIFT = 32;

static uint32_t* index_alloc(size_t bytes)
{
    void* index = nullptr;

    record_lock();

    if (g_record_pool_ready)
        index = heap_alloc(&g_record_pool, bytes);

    record_unlock();

    return (uint32_t*)(index ? index : codx_malloc(bytes));
}

static void index_free(uint32_t* index)
{
    if (!index)
        return;

    record_lock();

    const bool pooled = g_record_pool_ready && heap_owns(&g_record_pool, index);

    if (pooled)
        heap_free(&g_record_pool, index);

    record_unlock();

    if (!pooled)
        codx_free(index);
}

static uint32_t index_slot(uint64_t key, uint32_t mask)
{
    return (uint32_t)((key * INDEX_MIX) >> INDEX_SHIFT) & mask;
}

static uint32_t* build_index(const port_stream_t* items, uint32_t count, uint32_t* mask)
{
    uint32_t size = INDEX_MIN;

    while (size < count * 2u && size < 0x80000000u)
        size <<= 1;

    uint32_t* const index = index_alloc((size_t)size * sizeof(uint32_t));

    *mask = 0;

    if (!index)
        return nullptr;

    memset(index, 0xFF, (size_t)size * sizeof(uint32_t));

    for (uint32_t i = 0; i < count; ++i)
    {
        uint32_t slot = index_slot(items[i].key, size - 1);

        while (index[slot] != INDEX_EMPTY)
            slot = (slot + 1) & (size - 1);

        index[slot] = i;
    }

    *mask = size - 1;
    return index;
}

static const port_stream_t* index_find(const port_stream_t* items, uint32_t count, const uint32_t* index, uint32_t mask, uint64_t key, zoneload_stream_fit_t fit,
    void* context, const port_stream_t** first)
{
    for (uint32_t slot = index_slot(key, mask);; slot = (slot + 1) & mask)
    {
        const uint32_t at = index[slot];

        if (at == INDEX_EMPTY)
            return nullptr;

        if (at >= count || items[at].key != key)
            continue;

        if (!fit || fit(&items[at], context))
            return &items[at];

        if (!*first)
            *first = &items[at];
    }
}

static void drop_index(zoneload_streams_t& set)
{
    uint32_t* const index = set.index;

    set.index = nullptr;
    set.mask = 0;
    __sync_synchronize();
    index_free(set.stale_index);
    set.stale_index = index;
}

static void free_retired()
{
    for (int i = 0; i < RETIRED_MAX; ++i)
    {
        port_stream_t* const old = g_retired[i];

        if (!old)
            continue;

        g_retired[i] = nullptr;
        records_free(old);
    }
}

static void retire(port_stream_t* records)
{
    if (!records)
        return;

    for (int i = 0; i < RETIRED_MAX; ++i)
        if (!g_retired[i])
        {
            g_retired[i] = records;
            return;
        }

    free_retired();
    g_retired[0] = records;
}

void t7_zones::store_streams(const char* zone, port_stream_t* items, uint32_t count)
{
    int slot = -1;

    for (int i = 0; i < STREAM_SETS && slot < 0; ++i)
        if (g_streams[i].items && !strcasecmp(g_streams[i].zone, zone))
            slot = i;

    for (int i = 0; i < STREAM_SETS && slot < 0; ++i)
        if (!g_streams[i].items)
            slot = i;

    if (slot < 0)
    {
        slot = 0;

        for (int i = 1; i < STREAM_SETS; ++i)
            if (g_streams[i].stamp < g_streams[slot].stamp)
                slot = i;
    }

    zoneload_streams_t& set = g_streams[slot];
    port_stream_t* const old = set.items;

    set.count = 0;
    __sync_synchronize();
    set.items = nullptr;
    __sync_synchronize();
    drop_index(set);
    free_retired();
    records_free(old);

    if (!items)
        return;

    uint32_t mask = 0;
    uint32_t* const index = build_index(items, count, &mask);

    str_copy(set.zone, sizeof(set.zone), zone);
    set.stamp = ++g_stream_stamp;
    set.index = index;
    set.mask = mask;
    __sync_synchronize();
    set.items = items;
    __sync_synchronize();
    set.count = count;
}

void t7_zoneload_keep_streams_of(const char* const* zones, int count)
{
    for (zoneload_streams_t& set : g_streams)
    {
        if (!set.items)
            continue;

        bool listed = false;

        for (int i = 0; i < count && !listed; ++i)
            listed = zones[i] && (!strcasecmp(set.zone, zones[i]) || t7_zoneload_language_of(set.zone, zones[i]));

        if (listed)
            continue;

        port_stream_t* const old = set.items;

        set.count = 0;
        __sync_synchronize();
        set.items = nullptr;
        __sync_synchronize();
        drop_index(set);
        retire(old);
    }
}

const port_stream_t* t7_zoneload_streams(const char* zone, uint32_t* count)
{
    *count = 0;

    if (!zone)
        return nullptr;

    for (const zoneload_streams_t& set : g_streams)
    {
        if (set.items && !strcasecmp(set.zone, zone))
        {
            *count = set.count;
            return set.items;
        }
    }

    return nullptr;
}

const char* t7_zoneload_stream_zone(int index)
{
    if (index < 0 || index >= STREAM_SETS || !g_streams[index].items)
        return nullptr;

    return g_streams[index].zone;
}

bool t7_zoneload_language_of(const char* zone, const char* main)
{
    const size_t length = strlen(zone);

    return length == strlen(main) + LANGUAGE_PREFIX_LENGTH && zone[LANGUAGE_PREFIX_LENGTH - 1] == '_' && !strcasecmp(zone + LANGUAGE_PREFIX_LENGTH, main);
}

const port_stream_t* t7_zoneload_lookup_stream(const port_stream_t* items, uint32_t count, uint64_t key, zoneload_stream_fit_t fit, void* context,
    const port_stream_t** first)
{
    if (!items)
        return nullptr;

    for (const zoneload_streams_t& set : g_streams)
    {
        const uint32_t* const index = set.index;
        const uint32_t mask = set.mask;

        if (set.items == items && index && mask)
            return index_find(items, count, index, mask, key, fit, context, first);
    }

    for (uint32_t i = 0; i < count; ++i)
    {
        if (items[i].key != key)
            continue;

        if (!fit || fit(&items[i], context))
            return &items[i];

        if (!*first)
            *first = &items[i];
    }

    return nullptr;
}

const port_stream_t* t7_zoneload_find_stream(const char* main, uint64_t key, zoneload_stream_fit_t fit, void* context)
{
    const port_stream_t* first = nullptr;

    for (const zoneload_streams_t& set : g_streams)
    {
        const port_stream_t* const items = set.items;
        const uint32_t count = set.count;

        if (!items || (main && !(strcasecmp(set.zone, main) == 0 || t7_zoneload_language_of(set.zone, main))))
            continue;

        const uint32_t* const index = set.index;
        const uint32_t mask = set.mask;

        if (index && mask)
        {
            if (const port_stream_t* const found = index_find(items, count, index, mask, key, fit, context, &first))
                return found;

            continue;
        }

        for (uint32_t i = 0; i < count; ++i)
        {
            if (items[i].key != key)
                continue;

            if (!fit || fit(&items[i], context))
                return &items[i];

            if (!first)
                first = &items[i];
        }
    }

    return first;
}
