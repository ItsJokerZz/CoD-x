#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr int HEAP_FIRST_LEVELS = 40;
inline constexpr int HEAP_SECOND_LEVELS = 16;

struct heap_t
{
    uint8_t* base;
    size_t   capacity;
    size_t   top;
    size_t   peak;
    size_t   used;
    uint64_t first_bitmap;
    uint32_t second_bitmap[HEAP_FIRST_LEVELS];
    uint8_t* free_lists[HEAP_FIRST_LEVELS][HEAP_SECOND_LEVELS];
};

void heap_init(heap_t* heap, void* base, size_t capacity);
void* heap_alloc(heap_t* heap, size_t size);
void heap_free(heap_t* heap, void* pointer);
void* heap_realloc(heap_t* heap, void* pointer, size_t size);
size_t heap_carve(heap_t* heap, void* pointer, size_t from, size_t to);
size_t heap_usable(const void* pointer);
bool heap_owns(const heap_t* heap, const void* pointer);
