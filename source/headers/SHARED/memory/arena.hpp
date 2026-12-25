#pragma once

#include <stddef.h>
#include <stdint.h>
#include <sys/types.h>

inline constexpr size_t ARENA_INFO_SIZE = 384;

bool arena_open(size_t wanted, size_t minimum, char* info, size_t info_size);
bool arena_open_at(void* base, size_t size);
bool arena_add_region(void* base, size_t size);
void* arena_map_block(size_t wanted, size_t minimum, size_t* mapped, char* info, size_t info_size);
bool arena_physical(const void* address, size_t size, off_t* physical);
void arena_page_physical(const void* address, size_t size, const uint64_t* pages, size_t page);
void arena_close();
void arena_report(char* info, size_t info_size);
size_t arena_direct_free();

void arena_spare_attach(void* base, size_t size);
void* arena_spare_alloc(size_t size);
bool arena_spare_owns(const void* pointer);
void arena_spare_free(void* pointer);
size_t arena_spare_room();
void* arena_spare_realloc(void* pointer, size_t size);
void arena_stop();
bool arena_active();
size_t arena_capacity();

void* codx_malloc(size_t size);
void* codx_calloc(size_t count, size_t size);
void* codx_heap_alloc(size_t size);
void* codx_heap_calloc(size_t count, size_t size);
void* codx_heap_realloc(void* pointer, size_t size);
void* codx_realloc(void* pointer, size_t size);
void codx_free(void* pointer);
size_t codx_release_range(void* pointer, size_t from, size_t to);
