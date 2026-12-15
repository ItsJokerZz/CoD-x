#include "includes.hpp"
#include <new>

static constexpr int POOL_CHUNKS_MAX = 64;
static constexpr size_t POOL_PAGE = 0x4000;
static constexpr size_t BIG_HEADER = 32;
static constexpr uint64_t BIG_MAGIC = 0x434F4458504F4F4Cull;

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

static void* map_anonymous(size_t size)
{
    void* at = nullptr;

    if (sceKernelMmap(nullptr, size, PROT_READ | PROT_WRITE, MAP_PRIVATE | MAP_ANON, -1, 0, &at) < 0 || !at || at == MAP_FAILED)
        return nullptr;

    return at;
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
    const size_t mapped = pool_page_round(size + BIG_HEADER);
    big_header_t* const header = (big_header_t*)map_anonymous(mapped);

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
    sceKernelMunmap(header, mapped);
}

static void* chunk_alloc_locked(size_t size)
{
    for (int i = 0; i < g_chunk_count; ++i)
        if (void* const pointer = heap_alloc(&g_chunks[i], size))
            return pointer;

    if (g_chunk_count >= POOL_CHUNKS_MAX)
        return nullptr;

    void* const base = map_anonymous(POOL_CHUNK_SIZE);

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
        return malloc(size);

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

    lock();
    const bool chunk = chunk_of(pointer) != nullptr;
    unlock();

    return chunk || big_of(pointer);
}

size_t pool_usable(const void* pointer)
{
    if (!pointer)
        return 0;

    lock();
    const bool chunk = chunk_of(pointer) != nullptr;
    unlock();

    if (chunk)
        return heap_usable(pointer);

    const big_header_t* const header = big_of(pointer);

    return header ? header->mapped - BIG_HEADER : 0;
}

void pool_free(void* pointer)
{
    if (!pointer)
        return;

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

void pool_stats(size_t* mapped, size_t* used)
{
    lock();

    size_t total = g_big_mapped;
    size_t taken = g_big_used;

    for (int i = 0; i < g_chunk_count; ++i)
    {
        total += g_chunks[i].capacity;
        taken += g_chunks[i].used;
    }

    unlock();

    if (mapped)
        *mapped = total;

    if (used)
        *used = taken;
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
