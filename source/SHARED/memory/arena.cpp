#include "SHARED/memory/arena.hpp"
#include "SHARED/memory/heap.hpp"
#include "SHARED/memory/pool.hpp"
#include "SHARED/crash/modules.hpp"
#include "SHARED/crash/report.hpp"

#include <kernel.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr size_t MAP_GRANULE = 64 * 1024;

static constexpr int MAX_CHUNKS = 64;
static constexpr size_t MEASURE_CAP = 2048ull * 1024 * 1024;

enum arena_kind_t
{
    ARENA_NONE,
    ARENA_FLEXIBLE,
    ARENA_DIRECT,
    ARENA_EXTERNAL,
};

struct arena_chunk_t
{
    off_t  physical;
    size_t size;
};

struct arena_t
{
    uint8_t*      base;
    size_t        capacity;
    heap_t        heap;
    heap_t        extra;
    arena_chunk_t chunks[MAX_CHUNKS];
    int           chunk_count;
    arena_kind_t  kind;
    ScePthread    owner;
    volatile bool active;
};

static arena_t g_arena = {};

static size_t round_up(size_t value, size_t to)
{
    return (value + to - 1) & ~(to - 1);
}

static size_t round_down(size_t value, size_t to)
{
    return value & ~(to - 1);
}

struct mapping_t
{
    uint8_t*      base;
    size_t        capacity;
    arena_chunk_t chunks[MAX_CHUNKS];
    int           chunk_count;
    arena_kind_t  kind;
};

static bool map_flexible(size_t size, mapping_t* out)
{
    void* address = nullptr;

    if (sceKernelMapFlexibleMemory(&address, size, SCE_KERNEL_PROT_CPU_RW, 0) < 0)
        return false;

    out->base = (uint8_t*)address;
    out->capacity = size;
    out->chunk_count = 0;
    out->kind = ARENA_FLEXIBLE;
    return true;
}

static bool largest_direct(off_t* start, size_t* size)
{
    *start = 0;
    *size = 0;
    return sceKernelAvailableDirectMemorySize(0, sceKernelGetDirectMemorySize(), MAP_GRANULE, start, size) >= 0 && *size >= MAP_GRANULE;
}

static void release_chunks(arena_chunk_t* chunks, int count)
{
    for (int i = 0; i < count; ++i)
        sceKernelReleaseDirectMemory(chunks[i].physical, chunks[i].size);
}

static bool map_direct(size_t wanted, size_t minimum, mapping_t* out)
{
    void* range = nullptr;

    if (sceKernelReserveVirtualRange(&range, wanted, 0, MAP_GRANULE) < 0)
        return false;

    uint8_t* const base = (uint8_t*)range;
    size_t mapped = 0;

    out->chunk_count = 0;

    while (mapped < wanted && out->chunk_count < MAX_CHUNKS)
    {
        off_t start = 0;
        size_t free_size = 0;

        if (!largest_direct(&start, &free_size))
            break;

        const size_t take = round_down(free_size < wanted - mapped ? free_size : wanted - mapped, MAP_GRANULE);
        off_t physical = 0;

        if (!take || sceKernelAllocateDirectMemory(start, start + (off_t)free_size, take, MAP_GRANULE, SCE_KERNEL_WB_ONION, &physical) < 0)
            break;

        void* at = base + mapped;

        if (sceKernelMapDirectMemory(&at, take, SCE_KERNEL_PROT_CPU_RW, SCE_KERNEL_MAP_FIXED, physical, MAP_GRANULE) < 0)
        {
            sceKernelReleaseDirectMemory(physical, take);
            break;
        }

        out->chunks[out->chunk_count++] = { physical, take };
        mapped += take;
    }

    if (mapped < minimum)
    {
        sceKernelMunmap(base, wanted);
        release_chunks(out->chunks, out->chunk_count);
        out->chunk_count = 0;
        return false;
    }

    if (mapped < wanted)
        sceKernelMunmap(base + mapped, wanted - mapped);

    out->base = base;
    out->capacity = mapped;
    out->kind = ARENA_DIRECT;
    return true;
}

static bool map_any(size_t wanted, size_t minimum, mapping_t* out)
{
    const size_t size = round_up(wanted, MAP_GRANULE);
    const size_t floor = round_up(minimum, MAP_GRANULE);
    size_t flexible = 0;

    sceKernelAvailableFlexibleMemorySize(&flexible);

    return (flexible >= floor && map_flexible(round_down(flexible < size ? flexible : size, MAP_GRANULE), out)) || map_direct(size, floor, out);
}

void arena_report(char* info, size_t info_size)
{
    size_t flexible = 0;
    sceKernelAvailableFlexibleMemorySize(&flexible);

    arena_chunk_t chunks[MAX_CHUNKS];
    int count = 0;
    size_t total = 0;
    size_t largest = 0;

    while (count < MAX_CHUNKS && total < MEASURE_CAP)
    {
        off_t start = 0;
        size_t size = 0;

        if (!largest_direct(&start, &size))
            break;

        if (size > largest)
            largest = size;

        off_t physical = 0;
        const size_t take = round_down(size, MAP_GRANULE);

        if (sceKernelAllocateDirectMemory(start, start + (off_t)size, take, MAP_GRANULE, SCE_KERNEL_WB_ONION, &physical) < 0)
            break;

        chunks[count++] = { physical, take };
        total += take;
    }

    release_chunks(chunks, count);
    snprintf(info, info_size, "flexible memory free %zu MB, direct memory free %zu MB in %d piece(s), largest %zu MB, direct total %zu MB", flexible >> 20, total >> 20,
        count, largest >> 20, (size_t)sceKernelGetDirectMemorySize() >> 20);
}

static heap_t g_spare = {};
static volatile bool g_spare_ready = false;
static volatile int g_spare_lock = 0;

static void spare_lock()
{
    while (__sync_lock_test_and_set(&g_spare_lock, 1))
        sceKernelUsleep(20);
}

static void spare_unlock()
{
    __sync_lock_release(&g_spare_lock);
}

void arena_spare_attach(void* base, size_t size)
{
    heap_init(&g_spare, base, size);
    __sync_synchronize();
    g_spare_ready = true;
}

static bool spare_owns(const void* pointer)
{
    return g_spare_ready && heap_owns(&g_spare, pointer);
}

static void* spare_alloc(size_t size)
{
    if (!g_spare_ready)
        return nullptr;

    spare_lock();
    void* const pointer = heap_alloc(&g_spare, size);
    spare_unlock();

    return pointer;
}

static void spare_free(void* pointer)
{
    spare_lock();
    heap_free(&g_spare, pointer);
    spare_unlock();
}

static void* spare_realloc(void* pointer, size_t size)
{
    spare_lock();
    void* const resized = heap_realloc(&g_spare, pointer, size);
    spare_unlock();

    return resized;
}

void arena_heap(arena_heap_t* out)
{
    SceLibcMallocManagedSize stats;

    SCE_LIBC_INIT_MALLOC_MANAGED_SIZE(stats);
    memset(out, 0, sizeof(*out));
    sceKernelAvailableFlexibleMemorySize(&out->flexible_free);

    if (g_spare_ready)
    {
        spare_lock();
        out->spare_used = g_spare.used;
        out->spare_peak = g_spare.peak;
        out->spare_capacity = g_spare.capacity;
        spare_unlock();
    }

    if (malloc_stats_fast(&stats) != 0)
        return;

    out->known = true;
    out->in_use = stats.currentInuseSize;
    out->in_use_peak = stats.maxInuseSize;
    out->system = stats.currentSystemSize;
    out->system_peak = stats.maxSystemSize;
}

void arena_heap_text(const arena_heap_t* heap, char* info, size_t info_size)
{
    char spare[96] = "";

    if (heap->spare_capacity)
        snprintf(spare, sizeof(spare), "; CoD-x heap %zu of %zu MB in use (peak %zu MB)", heap->spare_used >> 20, heap->spare_capacity >> 20, heap->spare_peak >> 20);

    if (!heap->known)
    {
        snprintf(info, info_size, "C heap figures unavailable, flexible memory free %zu MB%s", heap->flexible_free >> 20, spare);
        return;
    }

    snprintf(info, info_size, "C heap %zu MB in use (peak %zu MB), %zu MB taken from the system (peak %zu MB), flexible memory free %zu MB%s", heap->in_use >> 20,
        heap->in_use_peak >> 20, heap->system >> 20, heap->system_peak >> 20, heap->flexible_free >> 20, spare);
}

bool arena_open(size_t wanted, size_t minimum, char* info, size_t info_size)
{
    arena_close();

    char before[ARENA_INFO_SIZE];
    arena_report(before, sizeof(before));

    mapping_t mapping = {};

    if (!map_any(wanted, minimum, &mapping))
    {
        snprintf(info, info_size, "no %zu MB of memory could be gathered (%s)", round_up(minimum, MAP_GRANULE) >> 20, before);
        return false;
    }

    g_arena.base = mapping.base;
    g_arena.capacity = mapping.capacity;
    memcpy(g_arena.chunks, mapping.chunks, sizeof(mapping.chunks));
    g_arena.chunk_count = mapping.chunk_count;
    g_arena.kind = mapping.kind;
    heap_init(&g_arena.heap, g_arena.base, g_arena.capacity);
    g_arena.owner = scePthreadSelf();
    __sync_synchronize();
    g_arena.active = true;
    crash_add_range("CoD-x arena", (uint64_t)(uintptr_t)g_arena.base, g_arena.capacity);

    snprintf(info, info_size, "%zu MB of %s memory in %d piece(s) (%s)", g_arena.capacity >> 20, g_arena.kind == ARENA_FLEXIBLE ? "flexible" : "direct",
        g_arena.kind == ARENA_FLEXIBLE ? 1 : g_arena.chunk_count, before);
    return true;
}

static constexpr int MAX_BLOCKS = 8;
static mapping_t g_blocks[MAX_BLOCKS] = {};
static int g_block_count = 0;

struct page_table_t
{
    const uint8_t*  base;
    size_t          size;
    const uint64_t* pages;
    size_t          page;
};

static page_table_t g_page_table = {};

bool arena_physical(const void* address, size_t size, off_t* physical)
{
    const uint8_t* const at = (const uint8_t*)address;

    if (g_page_table.pages && at >= g_page_table.base && at < g_page_table.base + g_page_table.size)
    {
        const size_t offset = (size_t)(at - g_page_table.base);
        const size_t inside = offset % g_page_table.page;

        if (inside + size > g_page_table.page || offset + size > g_page_table.size)
            return false;

        *physical = (off_t)g_page_table.pages[offset / g_page_table.page] + (off_t)inside;
        return true;
    }

    for (int b = 0; b < g_block_count; ++b)
    {
        const mapping_t& m = g_blocks[b];
        size_t offset = 0;

        for (int c = 0; c < m.chunk_count; ++c)
        {
            const uint8_t* const start = m.base + offset;

            if (at >= start && at + size <= start + m.chunks[c].size)
            {
                *physical = m.chunks[c].physical + (off_t)(at - start);
                return true;
            }

            offset += m.chunks[c].size;
        }
    }

    return false;
}

void arena_page_physical(const void* address, size_t size, const uint64_t* pages, size_t page)
{
    g_page_table.pages = nullptr;
    __sync_synchronize();
    g_page_table.base = (const uint8_t*)address;
    g_page_table.size = size;
    g_page_table.page = page;
    __sync_synchronize();
    g_page_table.pages = pages && size && page ? pages : nullptr;
}

void* arena_map_block(size_t wanted, size_t minimum, size_t* mapped, char* info, size_t info_size)
{
    char before[ARENA_INFO_SIZE];
    arena_report(before, sizeof(before));

    mapping_t mapping = {};

    if (!map_any(wanted, minimum, &mapping))
    {
        *mapped = 0;
        snprintf(info, info_size, "no %zu MB of memory could be mapped (%s)", round_up(minimum, MAP_GRANULE) >> 20, before);
        return nullptr;
    }

    *mapped = mapping.capacity;
    crash_add_range("CoD-x block", (uint64_t)(uintptr_t)mapping.base, mapping.capacity);

    if (mapping.kind == ARENA_DIRECT && g_block_count < MAX_BLOCKS)
        g_blocks[g_block_count++] = mapping;

    snprintf(info, info_size, "%zu MB of %s memory in %d piece(s) kept for the whole session (%s)", mapping.capacity >> 20,
        mapping.kind == ARENA_FLEXIBLE ? "flexible" : "direct", mapping.kind == ARENA_FLEXIBLE ? 1 : mapping.chunk_count, before);
    return mapping.base;
}

bool arena_open_at(void* base, size_t size)
{
    arena_close();

    if (!base || !size)
        return false;

    g_arena.base = (uint8_t*)base;
    g_arena.capacity = size;
    g_arena.kind = ARENA_EXTERNAL;
    heap_init(&g_arena.heap, g_arena.base, g_arena.capacity);
    g_arena.owner = scePthreadSelf();
    __sync_synchronize();
    g_arena.active = true;
    crash_add_range("CoD-x arena", (uint64_t)(uintptr_t)g_arena.base, g_arena.capacity);
    return true;
}

bool arena_add_region(void* base, size_t size)
{
    if (!g_arena.active || !base || !size || g_arena.extra.base)
        return false;

    heap_init(&g_arena.extra, base, size);
    return true;
}

void arena_close()
{
    g_arena.active = false;
    __sync_synchronize();

    if (g_arena.base && g_arena.kind != ARENA_EXTERNAL)
    {
        sceKernelMunmap(g_arena.base, g_arena.capacity);

        if (g_arena.kind == ARENA_DIRECT)
            release_chunks(g_arena.chunks, g_arena.chunk_count);
    }

    memset(&g_arena, 0, sizeof(g_arena));
}

void arena_stop()
{
    g_arena.active = false;
    __sync_synchronize();
}

bool arena_active()
{
    return g_arena.active;
}

size_t arena_peak()
{
    return g_arena.heap.peak + g_arena.extra.peak;
}

size_t arena_capacity()
{
    return g_arena.capacity + g_arena.extra.capacity;
}

static heap_t* owner_of(const void* pointer)
{
    if (heap_owns(&g_arena.heap, pointer))
        return &g_arena.heap;

    return g_arena.extra.base && heap_owns(&g_arena.extra, pointer) ? &g_arena.extra : nullptr;
}

static bool owned(const void* pointer)
{
    return owner_of(pointer) != nullptr;
}

static void* arena_alloc(size_t size)
{
    if (void* const pointer = heap_alloc(&g_arena.heap, size))
        return pointer;

    return g_arena.extra.base ? heap_alloc(&g_arena.extra, size) : nullptr;
}

static bool routing()
{
    return g_arena.active && scePthreadSelf() == g_arena.owner;
}

void* codx_malloc(size_t size)
{
    if (routing())
        if (void* const pointer = arena_alloc(size))
            return pointer;

    if (void* const pointer = spare_alloc(size))
        return pointer;

    return pool_alloc(size);
}

void* codx_calloc(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return nullptr;

    if (routing())
    {
        if (void* const pointer = arena_alloc(count * size))
        {
            memset(pointer, 0, count * size);
            return pointer;
        }
    }

    if (void* const pointer = spare_alloc(count * size))
    {
        memset(pointer, 0, count * size);
        return pointer;
    }

    return pool_calloc(count, size);
}

void* codx_heap_alloc(size_t size)
{
    if (void* const pointer = spare_alloc(size))
        return pointer;

    return pool_alloc(size);
}

void* codx_heap_calloc(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return nullptr;

    if (void* const pointer = spare_alloc(count * size))
    {
        memset(pointer, 0, count * size);
        return pointer;
    }

    return pool_calloc(count, size);
}

void* codx_heap_realloc(void* pointer, size_t size)
{
    if (!pointer)
        return codx_heap_alloc(size);

    if (spare_owns(pointer))
        return spare_realloc(pointer, size);

    if (owned(pointer))
        return nullptr;

    return pool_realloc(pointer, size);
}

void codx_free(void* pointer)
{
    if (!pointer)
        return;

    if (spare_owns(pointer))
    {
        spare_free(pointer);
        return;
    }

    if (!owned(pointer))
    {
        pool_free(pointer);
        return;
    }

    if (routing())
        heap_free(owner_of(pointer), pointer);
}

size_t codx_release_range(void* pointer, size_t from, size_t to)
{
    if (!pointer || !owned(pointer) || !routing())
        return 0;

    return heap_carve(owner_of(pointer), pointer, from, to);
}

void* codx_realloc(void* pointer, size_t size)
{
    if (!pointer)
        return codx_malloc(size);

    if (spare_owns(pointer))
    {
        if (void* const resized = spare_realloc(pointer, size))
            return resized;

        const size_t had = heap_usable(pointer);

        if (size <= had)
            return pointer;

        void* const moved = pool_alloc(size);

        if (!moved)
            return nullptr;

        memcpy(moved, pointer, had);
        spare_free(pointer);
        return moved;
    }

    if (!owned(pointer))
        return pool_realloc(pointer, size);

    if (routing())
        if (void* const resized = heap_realloc(owner_of(pointer), pointer, size))
            return resized;

    const size_t old = heap_usable(pointer);

    if (size <= old)
        return pointer;

    void* const grown = pool_alloc(size);

    if (!grown)
        return nullptr;

    memcpy(grown, pointer, old);
    codx_free(pointer);
    return grown;
}
