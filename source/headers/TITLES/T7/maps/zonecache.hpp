#pragma once

#include <stddef.h>
#include <stdint.h>

struct port_stream_t;
struct zb_output_t;

struct zonecache_view_t
{
    const uint8_t*       data;
    uint64_t             size;
    const uint8_t*       header;
    const port_stream_t* streams;
    uint32_t             stream_count;
    const uint64_t*      console_sets;
    uint32_t             console_count;
    const uint8_t*       state;
    size_t               state_size;
};

size_t t7_zonecache_reserve(size_t extra);
bool t7_zonecache_ready();
bool t7_zonecache_find(const char* zone, const char* path, bool empty, uint64_t context, zonecache_view_t* view);
bool t7_zonecache_store(const char* zone, const char* path, bool empty, uint64_t context, const zb_output_t* output, const uint8_t* header,
    const port_stream_t* streams, uint32_t stream_count, const uint64_t* console_sets, uint32_t console_count, const uint8_t* state, size_t state_size,
    zonecache_view_t* view);
void t7_zonecache_release();

void t7_itemcache_level(const char* map);
uint64_t t7_itemcache_id(const port_stream_t* stream);
bool t7_itemcache_copy(uint64_t id, uint8_t* dest, size_t size);
uint8_t* t7_itemcache_begin(size_t size, uint64_t* pos);
void t7_itemcache_end(uint64_t id, uint64_t pos, uint8_t* buffer, size_t size, bool keep);

bool t7_filecache_ready();
uint64_t t7_filecache_id(const char* path, uint64_t offset, uint64_t size);
bool t7_filecache_copy(uint64_t id, void* dest, uint64_t size);
uint8_t* t7_filecache_begin(uint64_t size, uint64_t* pos);
void t7_filecache_end(uint64_t id, uint64_t pos, uint64_t size, bool keep);
void t7_filecache_level(const char* map);
