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

struct arena_heap_t
{
    size_t spare_used;
    size_t spare_peak;
    size_t spare_capacity;
    bool   known;
    size_t in_use;
    size_t in_use_peak;
    size_t system;
    size_t system_peak;
    size_t flexible_free;
};

void arena_heap(arena_heap_t* out);
void arena_spare_attach(void* base, size_t size);
void arena_heap_text(const arena_heap_t* heap, char* info, size_t info_size);
void arena_stop();
bool arena_active();
size_t arena_peak();
size_t arena_capacity();

void* codx_malloc(size_t size);
void* codx_calloc(size_t count, size_t size);
void* codx_heap_alloc(size_t size);
void* codx_heap_calloc(size_t count, size_t size);
void* codx_heap_realloc(void* pointer, size_t size);
void* codx_realloc(void* pointer, size_t size);
void codx_free(void* pointer);
size_t codx_release_range(void* pointer, size_t from, size_t to);
