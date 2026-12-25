#pragma once

struct port_stream_t;

void t7_zoneload_reserve();
void* t7_zoneload_scratch_alloc(size_t size);
bool t7_zoneload_scratch_free(void* pointer);
void t7_zoneload_frame();
void t7_zoneload_level_start(const char* map);
void t7_zoneload_level_last(const char* zone);
bool t7_zoneload_install();
bool t7_zoneload_stream_begin();
void t7_zoneload_stream_end();
uintptr_t t7_zoneload_cache(size_t* size);
bool t7_zoneload_prepare(const char* zone, const char* path);
bool t7_zoneload_prepare_empty(const char* zone, const char* path);
uint64_t t7_zoneload_needed(uint64_t zone_size);
uint64_t t7_zoneload_capacity();
uint64_t t7_lui_pool_bytes();
bool t7_zoneload_borrow_block();
bool t7_zoneload_try_borrow_block();
void t7_zoneload_return_block();
void t7_zoneload_release_borrowed();
bool t7_zoneload_trial(const char* zone, const char* path, char* reason, size_t size);
bool t7_zoneload_header(uint8_t* header);
void t7_zoneload_keep_streams_of(const char* const* zones, int count);
const port_stream_t* t7_zoneload_streams(const char* zone, uint32_t* count);
const char* t7_zoneload_stream_zone(int index);
bool t7_zoneload_language_of(const char* zone, const char* main);
typedef bool (*zoneload_stream_fit_t)(const port_stream_t* stream, void* context);

const port_stream_t* t7_zoneload_find_stream(const char* main, uint64_t key, zoneload_stream_fit_t fit, void* context);
const port_stream_t* t7_zoneload_lookup_stream(const port_stream_t* items, uint32_t count, uint64_t key, zoneload_stream_fit_t fit, void* context,
    const port_stream_t** first);
