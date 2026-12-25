#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr size_t POOL_CHUNK_SIZE = 4ull * 1024 * 1024;
inline constexpr size_t POOL_BIG_SIZE = 1ull * 1024 * 1024;

void* pool_alloc(size_t size);
void* pool_calloc(size_t count, size_t size);
void* pool_realloc(void* pointer, size_t size);
void pool_free(void* pointer);
bool pool_owns(const void* pointer);
size_t pool_usable(const void* pointer);
size_t pool_room();
void* pages_map(size_t size, size_t* mapped);
void pages_unmap(void* at, size_t mapped);
