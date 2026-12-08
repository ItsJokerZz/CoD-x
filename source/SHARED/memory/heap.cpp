#include "SHARED/memory/heap.hpp"

#include <string.h>

static constexpr size_t HEADER = 16;
static constexpr size_t GRAIN = 16;
static constexpr size_t MINIMUM_BLOCK = 32;
static constexpr size_t SMALL_LIMIT = 256;
static constexpr int SMALL_SHIFT = 4;
static constexpr int SECOND_SHIFT = 4;
static constexpr int FIRST_OFFSET = 7;
static constexpr uint64_t FLAG_FREE = 1;
static constexpr uint64_t FLAG_PREV_FREE = 2;
static constexpr uint64_t FLAG_MASK = GRAIN - 1;

struct block_t
{
    uint64_t prev_size;
    uint64_t size_flags;
    uint8_t* next_free;
    uint8_t* prev_free;
};

static block_t* as_block(uint8_t* at)
{
    return (block_t*)at;
}

static size_t block_size(const uint8_t* at)
{
    return (size_t)(((const block_t*)at)->size_flags & ~FLAG_MASK);
}

static void set_size(uint8_t* at, size_t size)
{
    block_t* const b = as_block(at);

    b->size_flags = (uint64_t)size | (b->size_flags & FLAG_MASK);
}

static bool is_free(const uint8_t* at)
{
    return (((const block_t*)at)->size_flags & FLAG_FREE) != 0;
}

static bool at_top(const heap_t* heap, const uint8_t* at)
{
    return (size_t)(at - heap->base) == heap->top;
}

static int high_bit(uint64_t value)
{
    return 63 - __builtin_clzll(value);
}

static void mapping(size_t size, int* first, int* second)
{
    if (size < SMALL_LIMIT)
    {
        *first = 0;
        *second = (int)(size >> SMALL_SHIFT);
        return;
    }

    const int bit = high_bit(size);

    *first = bit - FIRST_OFFSET;
    *second = (int)((size >> (bit - SECOND_SHIFT)) & (HEAP_SECOND_LEVELS - 1));
}

static void insert(heap_t* heap, uint8_t* at)
{
    int first;
    int second;

    mapping(block_size(at), &first, &second);

    block_t* const b = as_block(at);
    uint8_t* const head = heap->free_lists[first][second];

    b->next_free = head;
    b->prev_free = nullptr;

    if (head)
        as_block(head)->prev_free = at;

    heap->free_lists[first][second] = at;
    heap->first_bitmap |= 1ull << first;
    heap->second_bitmap[first] |= 1u << second;
}

static void remove(heap_t* heap, uint8_t* at)
{
    int first;
    int second;

    mapping(block_size(at), &first, &second);

    block_t* const b = as_block(at);

    if (b->prev_free)
        as_block(b->prev_free)->next_free = b->next_free;
    else
        heap->free_lists[first][second] = b->next_free;

    if (b->next_free)
        as_block(b->next_free)->prev_free = b->prev_free;

    if (!heap->free_lists[first][second])
    {
        heap->second_bitmap[first] &= ~(1u << second);

        if (!heap->second_bitmap[first])
            heap->first_bitmap &= ~(1ull << first);
    }
}

static uint8_t* find(heap_t* heap, size_t size)
{
    if (size >= SMALL_LIMIT)
        size += (1ull << (high_bit(size) - SECOND_SHIFT)) - 1;

    int first;
    int second;

    mapping(size, &first, &second);

    if (first >= HEAP_FIRST_LEVELS)
        return nullptr;

    uint32_t seconds = heap->second_bitmap[first] & (~0u << second);

    if (!seconds)
    {
        const uint64_t firsts = first + 1 < HEAP_FIRST_LEVELS ? heap->first_bitmap & (~0ull << (first + 1)) : 0;

        if (!firsts)
            return nullptr;

        first = __builtin_ctzll(firsts);
        seconds = heap->second_bitmap[first];
    }

    return heap->free_lists[first][__builtin_ctz(seconds)];
}

static size_t needed(size_t size)
{
    if (size > SIZE_MAX / 2)
        return 0;

    const size_t need = ((size + GRAIN - 1) & ~(GRAIN - 1)) + HEADER;

    return need < MINIMUM_BLOCK ? MINIMUM_BLOCK : need;
}

static void mark_next(heap_t* heap, uint8_t* at, bool free)
{
    uint8_t* const next = at + block_size(at);

    if (at_top(heap, next))
        return;

    block_t* const n = as_block(next);

    if (free)
    {
        n->prev_size = block_size(at);
        n->size_flags |= FLAG_PREV_FREE;
    }
    else
    {
        n->size_flags &= ~FLAG_PREV_FREE;
    }
}

static void release(heap_t* heap, uint8_t* at)
{
    block_t* b = as_block(at);

    b->size_flags |= FLAG_FREE;

    if (b->size_flags & FLAG_PREV_FREE)
    {
        uint8_t* const previous = at - b->prev_size;

        remove(heap, previous);
        set_size(previous, block_size(previous) + block_size(at));
        at = previous;
        b = as_block(at);
    }

    uint8_t* next = at + block_size(at);

    if (at_top(heap, next))
    {
        heap->top = (size_t)(at - heap->base);
        return;
    }

    if (is_free(next))
    {
        remove(heap, next);
        set_size(at, block_size(at) + block_size(next));
        next = at + block_size(at);

        if (at_top(heap, next))
        {
            heap->top = (size_t)(at - heap->base);
            return;
        }
    }

    mark_next(heap, at, true);
    insert(heap, at);
}

static void trim(heap_t* heap, uint8_t* at, size_t need)
{
    const size_t size = block_size(at);

    if (size - need < MINIMUM_BLOCK)
        return;

    set_size(at, need);

    uint8_t* const rest = at + need;
    block_t* const r = as_block(rest);

    r->prev_size = need;
    r->size_flags = (uint64_t)(size - need);
    release(heap, rest);
}

void heap_init(heap_t* heap, void* base, size_t capacity)
{
    memset(heap, 0, sizeof(*heap));
    heap->base = (uint8_t*)base;
    heap->capacity = capacity & ~(GRAIN - 1);
}

bool heap_owns(const heap_t* heap, const void* pointer)
{
    return heap->base && (const uint8_t*)pointer >= heap->base && (const uint8_t*)pointer < heap->base + heap->capacity;
}

size_t heap_usable(const void* pointer)
{
    return block_size((const uint8_t*)pointer - HEADER) - HEADER;
}

void* heap_alloc(heap_t* heap, size_t size)
{
    const size_t need = needed(size);

    if (!need || !heap->base)
        return nullptr;

    uint8_t* at = find(heap, need);

    if (at)
    {
        remove(heap, at);
        as_block(at)->size_flags &= ~FLAG_FREE;
        mark_next(heap, at, false);
        trim(heap, at, need);
        heap->used += block_size(at);
    }
    else
    {
        if (need > heap->capacity - heap->top)
            return nullptr;

        at = heap->base + heap->top;
        as_block(at)->prev_size = 0;
        as_block(at)->size_flags = (uint64_t)need;
        heap->top += need;
        heap->used += need;

        if (heap->top > heap->peak)
            heap->peak = heap->top;
    }

    return at + HEADER;
}

void heap_free(heap_t* heap, void* pointer)
{
    if (!pointer)
        return;

    uint8_t* const at = (uint8_t*)pointer - HEADER;

    heap->used -= block_size(at);
    release(heap, at);
}

size_t heap_carve(heap_t* heap, void* pointer, size_t from, size_t to)
{
    uint8_t* const at = (uint8_t*)pointer - HEADER;
    const size_t size = block_size(at);
    uint8_t* const end = at + size;
    uint8_t* const start = at + ((HEADER + from + GRAIN - 1) & ~(GRAIN - 1));
    const bool to_end = HEADER + to >= size;
    uint8_t* const stop = to_end ? end : at + ((HEADER + to) & ~(GRAIN - 1)) - HEADER;

    if (from >= to || start < at + MINIMUM_BLOCK || stop > end || stop < start || (size_t)(stop - start) < MINIMUM_BLOCK)
        return 0;

    if (!to_end && (size_t)(end - stop) < MINIMUM_BLOCK)
        return 0;

    const size_t hole = (size_t)(stop - start);

    set_size(at, (size_t)(start - at));

    if (!to_end)
    {
        block_t* const rest = as_block(stop);

        rest->prev_size = hole;
        rest->size_flags = (uint64_t)(end - stop);
    }

    block_t* const h = as_block(start);

    h->prev_size = (size_t)(start - at);
    h->size_flags = (uint64_t)hole;
    heap->used -= hole;
    release(heap, start);

    return hole;
}

void* heap_realloc(heap_t* heap, void* pointer, size_t size)
{
    if (!pointer)
        return heap_alloc(heap, size);

    const size_t need = needed(size);

    if (!need)
        return nullptr;

    uint8_t* const at = (uint8_t*)pointer - HEADER;
    const size_t current = block_size(at);

    if (need <= current)
    {
        const size_t before = block_size(at);

        trim(heap, at, need);
        heap->used -= before - block_size(at);
        return pointer;
    }

    uint8_t* const next = at + current;

    if (at_top(heap, next))
    {
        if (need - current <= heap->capacity - heap->top)
        {
            set_size(at, need);
            heap->top += need - current;
            heap->used += need - current;

            if (heap->top > heap->peak)
                heap->peak = heap->top;

            return pointer;
        }
    }
    else if (is_free(next) && current + block_size(next) >= need)
    {
        const size_t extra = block_size(next);

        remove(heap, next);
        set_size(at, current + extra);
        mark_next(heap, at, false);
        heap->used += extra;

        const size_t before = block_size(at);

        trim(heap, at, need);
        heap->used -= before - block_size(at);
        return pointer;
    }

    void* const grown = heap_alloc(heap, size);

    if (!grown)
        return nullptr;

    memcpy(grown, pointer, current - HEADER);
    heap_free(heap, pointer);

    return grown;
}
