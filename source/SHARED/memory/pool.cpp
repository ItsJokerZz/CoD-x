#include "includes.hpp"
#include <new>

static constexpr int POOL_CHUNKS_MAX = 64;
static constexpr size_t POOL_PAGE = 0x4000;
static constexpr size_t BIG_HEADER = 32;
static constexpr uint64_t BIG_MAGIC = 0x434F4458504F4F4Cull;
static constexpr size_t DIRECT_GRANULE = 64 * 1024;
static constexpr size_t FLEXIBLE_FOR_GAME = 64ull * 1024 * 1024;

struct big_header_t
{
    uint64_t magic;
    size_t   mapped;
    size_t   size;
    uint64_t check;
};

static_assert(sizeof(big_header_t) == BIG_HEADER, "the big allocation header keeps 16-byte alignment");

static heap_t g_chunks[POOL_CHUNKS_MAX];
static int g_chunk_count = 0;
static volatile int g_lock = 0;
static size_t g_big_mapped = 0;
static size_t g_big_used = 0;

static void lock()
{
    while (__sync_lock_test_and_set(&g_lock, 1))
        sceKernelUsleep(1);
}

static void unlock()
{
    __sync_lock_release(&g_lock);
}

static size_t pool_page_round(size_t size)
{
    return (size + POOL_PAGE - 1) & ~(POOL_PAGE - 1);
}

static bool c_heap()
{
    return !g_game_detected || g_game == game::T7;
}

static void* map_direct_memory(size_t* size)
{
    const size_t wanted = (*size + DIRECT_GRANULE - 1) & ~(DIRECT_GRANULE - 1);
    off_t start = 0;
    size_t free_size = 0;
    off_t physical = 0;
    void* at = nullptr;

    if (sceKernelAvailableDirectMemorySize(0, sceKernelGetDirectMemorySize(), DIRECT_GRANULE, &start, &free_size) < 0 || free_size < wanted)
        return nullptr;

    if (sceKernelAllocateDirectMemory(start, start + (off_t)free_size, wanted, DIRECT_GRANULE, SCE_KERNEL_WB_ONION, &physical) < 0)
        return nullptr;

    if (sceKernelMapDirectMemory(&at, wanted, SCE_KERNEL_PROT_CPU_RW, 0, physical, DIRECT_GRANULE) < 0 || !at)
    {
        sceKernelReleaseDirectMemory(physical, wanted);
        return nullptr;
    }

    *size = wanted;
    return at;
}

static bool flexible_is_short(size_t size)
{
    size_t free_size = 0;

    return g_game == game::T7 && sceKernelAvailableFlexibleMemorySize(&free_size) >= 0 && free_size < size + FLEXIBLE_FOR_GAME;
}

static void* map_anonymous(size_t* size)
{
    void* at = nullptr;

    if (flexible_is_short(*size))
        return map_direct_memory(size);

    if (sceKernelMmap(nullptr, *size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0, &at) < 0 || !at || at == MAP_FAILED)
        return map_direct_memory(size);

    return at;
}

static void unmap_memory(void* at, size_t size)
{
    SceKernelVirtualQueryInfo info = {};
    const bool direct = sceKernelVirtualQuery(at, 0, &info, sizeof(info)) >= 0 && info.isDirectMemory;
    const off_t physical = info.offset;

    sceKernelMunmap(at, size);

    if (direct)
        sceKernelReleaseDirectMemory(physical, size);
}

void* pages_map(size_t size, size_t* mapped)
{
    *mapped = pool_page_round(size ? size : 1);
    return map_anonymous(mapped);
}

void pages_unmap(void* at, size_t mapped)
{
    unmap_memory(at, mapped);
}

static heap_t* chunk_of(const void* pointer)
{
    for (int i = 0; i < g_chunk_count; ++i)
        if (heap_owns(&g_chunks[i], pointer))
            return &g_chunks[i];

    return nullptr;
}

static big_header_t* big_of(const void* pointer)
{
    const uintptr_t address = (uintptr_t)pointer;

    if (!pointer || (address & (POOL_PAGE - 1)) != BIG_HEADER)
        return nullptr;

    big_header_t* const header = (big_header_t*)(address - BIG_HEADER);

    return header->magic == BIG_MAGIC && header->check == (header->mapped ^ BIG_MAGIC) ? header : nullptr;
}

static void* big_alloc(size_t size)
{
    size_t mapped = pool_page_round(size + BIG_HEADER);
    big_header_t* const header = (big_header_t*)map_anonymous(&mapped);

    if (!header)
        return nullptr;

    header->magic = BIG_MAGIC;
    header->mapped = mapped;
    header->size = size;
    header->check = mapped ^ BIG_MAGIC;

    lock();
    g_big_mapped += mapped;
    g_big_used += size;
    unlock();

    return (uint8_t*)header + BIG_HEADER;
}

static void big_free(big_header_t* header)
{
    lock();
    g_big_mapped -= header->mapped;
    g_big_used -= header->size;
    unlock();

    const size_t mapped = header->mapped;

    header->magic = 0;
    unmap_memory(header, mapped);
}

static void* chunk_alloc_locked(size_t size)
{
    for (int i = 0; i < g_chunk_count; ++i)
        if (void* const pointer = heap_alloc(&g_chunks[i], size))
            return pointer;

    if (g_chunk_count >= POOL_CHUNKS_MAX)
        return nullptr;

    size_t chunk_size = POOL_CHUNK_SIZE;
    void* const base = map_anonymous(&chunk_size);

    if (!base)
        return nullptr;

    heap_t* const chunk = &g_chunks[g_chunk_count];

    heap_init(chunk, base, POOL_CHUNK_SIZE);
    __sync_synchronize();
    ++g_chunk_count;

    return heap_alloc(chunk, size);
}

void* pool_alloc(size_t size)
{
    if (!size)
        size = 1;

    if (c_heap())
    {
        if (void* const pointer = arena_spare_alloc(size))
            return pointer;

        return malloc(size);
    }

    if (size >= POOL_BIG_SIZE)
        return big_alloc(size);

    lock();
    void* const pointer = chunk_alloc_locked(size);
    unlock();

    return pointer ? pointer : big_alloc(size);
}

void* pool_calloc(size_t count, size_t size)
{
    if (size && count > SIZE_MAX / size)
        return nullptr;

    void* const pointer = pool_alloc(count * size);

    if (pointer)
        memset(pointer, 0, count * size);

    return pointer;
}

bool pool_owns(const void* pointer)
{
    if (!pointer)
        return false;

    if (arena_spare_owns(pointer))
        return true;

    lock();
    const bool chunk = chunk_of(pointer) != nullptr;
    unlock();

    return chunk || big_of(pointer);
}

size_t pool_usable(const void* pointer)
{
    if (!pointer)
        return 0;

    if (arena_spare_owns(pointer))
        return heap_usable(pointer);

    lock();
    const bool chunk = chunk_of(pointer) != nullptr;
    unlock();

    if (chunk)
        return heap_usable(pointer);

    const big_header_t* const header = big_of(pointer);

    return header ? header->mapped - BIG_HEADER : 0;
}

size_t pool_room()
{
    return c_heap() ? arena_spare_room() : SIZE_MAX;
}

void pool_free(void* pointer)
{
    if (!pointer)
        return;

    if (arena_spare_owns(pointer))
    {
        arena_spare_free(pointer);
        return;
    }

    lock();

    heap_t* const chunk = chunk_of(pointer);

    if (chunk)
    {
        heap_free(chunk, pointer);
        unlock();
        return;
    }

    unlock();

    if (big_header_t* const header = big_of(pointer))
        big_free(header);
    else if (c_heap())
        free(pointer);
}

void* pool_realloc(void* pointer, size_t size)
{
    if (!pointer)
        return pool_alloc(size);

    if (!size)
    {
        pool_free(pointer);
        return nullptr;
    }

    if (arena_spare_owns(pointer))
    {
        if (void* const resized = arena_spare_realloc(pointer, size))
            return resized;

        const size_t had = heap_usable(pointer);

        if (size <= had)
            return pointer;

        void* const moved = c_heap() ? malloc(size) : pool_alloc(size);

        if (!moved)
            return nullptr;

        memcpy(moved, pointer, had);
        arena_spare_free(pointer);
        return moved;
    }

    if (c_heap() && !pool_owns(pointer))
        return realloc(pointer, size);

    lock();

    heap_t* const chunk = chunk_of(pointer);

    if (chunk && size < POOL_BIG_SIZE)
    {
        void* const resized = heap_realloc(chunk, pointer, size);

        unlock();

        if (resized)
            return resized;
    }
    else
    {
        unlock();
    }

    const size_t had = pool_usable(pointer);

    if (!chunk && size <= had)
        return pointer;

    void* const moved = pool_alloc(size);

    if (!moved)
        return nullptr;

    memcpy(moved, pointer, had < size ? had : size);
    pool_free(pointer);

    return moved;
}

void* operator new(size_t size)
{
    return pool_alloc(size);
}

void* operator new[](size_t size)
{
    return pool_alloc(size);
}

void* operator new(size_t size, const std::nothrow_t&) noexcept
{
    return pool_alloc(size);
}

void* operator new[](size_t size, const std::nothrow_t&) noexcept
{
    return pool_alloc(size);
}

void operator delete(void* pointer) noexcept
{
    pool_free(pointer);
}

void operator delete[](void* pointer) noexcept
{
    pool_free(pointer);
}

void operator delete(void* pointer, size_t) noexcept
{
    pool_free(pointer);
}

void operator delete[](void* pointer, size_t) noexcept
{
    pool_free(pointer);
}
