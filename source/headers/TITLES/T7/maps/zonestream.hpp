#pragma once

inline constexpr size_t ZONE_MAP_PATH = 160;

struct zone_stream_t
{
    int      fd;
    uint64_t file_size;
    uint64_t record_at;
    uint8_t  compression;
    uint8_t* packed;
    size_t   packed_capacity;
    uint8_t* unpacked;
    size_t   unpacked_capacity;
    size_t   chunk_size;
    size_t   chunk_used;
    uint64_t consumed;
    bool     ended;
    bool     failed;
    char     error[96];
    uint8_t  header[ZONE_HEADER_SIZE];
};

bool t7_zone_stream_open(zone_stream_t* stream, const char* path);
void t7_zone_stream_close(zone_stream_t* stream);
bool t7_zone_stream_chunk(zone_stream_t* stream, const uint8_t** data, size_t* size);
void t7_zone_stream_consume(zone_stream_t* stream, size_t size);
bool t7_zone_stream_read(zone_stream_t* stream, void* out, size_t size);
bool t7_zone_stream_read_all(zone_stream_t* stream, void* out, size_t size);
bool t7_zone_read_range(const char* path, uint64_t offset, size_t size, uint8_t* out, char* error, size_t error_size);

struct zone_reader_t;
struct zone_inflate_t;
struct zone_sections_t;

zone_reader_t* t7_zone_reader_open(const char* path, int cache_blocks, char* error, size_t error_size);
bool t7_zone_reader_read(zone_reader_t* reader, uint64_t offset, size_t size, uint8_t* out, char* error, size_t error_size);
void t7_zone_reader_close(zone_reader_t* reader);
zone_inflate_t* t7_zone_inflate_open(const char* path, uint64_t offset);
size_t t7_zone_inflate_read(zone_inflate_t* z, uint8_t* out, size_t size);
bool t7_zone_inflate_failed(const zone_inflate_t* z);
void t7_zone_inflate_close(zone_inflate_t* z);
zone_sections_t* t7_zone_sections_open(const char* path);
void t7_zone_sections_close(zone_sections_t* z);
bool t7_zone_sections_unpack(zone_sections_t* z, uint32_t section, uint8_t** data, size_t* length, bool* last);
uint32_t t7_zone_sections_count(const zone_sections_t* z);
