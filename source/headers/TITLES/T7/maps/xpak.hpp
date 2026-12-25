#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr size_t XPAK_HEADER_SIZE = 0x78;
inline constexpr size_t XPAK_BLOCK_HEADER_SIZE = 0x80;
inline constexpr uint32_t XPAK_MAX_COMMANDS = 30;
inline constexpr uint8_t XPAK_COMMAND_RAW = 0x00;
inline constexpr uint8_t XPAK_COMMAND_LZ4 = 0x03;
inline constexpr uint8_t XPAK_COMMAND_SKIP = 0xCF;
inline constexpr size_t XPAK_ERROR_SIZE = 256;

typedef bool (*xpak_read_t)(void* context, uint64_t offset, void* buffer, size_t size);

struct xpak_section_t
{
    uint64_t count;
    uint64_t offset;
    uint64_t size;
};

struct xpak_entry_t
{
    uint64_t key;
    uint64_t offset;
    uint64_t size;
};

struct xpak_index_entry_t
{
    uint64_t    key;
    const char* text;
    size_t      length;
    size_t      order;
};

struct xpak_t
{
    xpak_read_t         read;
    void*               context;
    uint64_t            file_size;
    xpak_section_t      data;
    xpak_section_t      hash_table;
    xpak_section_t      index_keys;
    xpak_section_t      index_data;
    xpak_entry_t*       entries;
    size_t              entry_count;
    char*               index_raw;
    xpak_index_entry_t* index;
    size_t              index_count;
    bool                scratch;
};

struct xpak_run_t
{
    uint32_t logical;
    size_t   at;
    size_t   size;
};

struct xpak_parts_t
{
    uint8_t*    data;
    size_t      size;
    size_t      capacity;
    xpak_run_t* runs;
    size_t      run_count;
    size_t      run_capacity;
};

uint64_t t7_xxhash64(const uint8_t* data, size_t size, uint64_t seed);
uint64_t t7_xpak_key(const uint8_t* payload, size_t size, int tag);
bool t7_lz4_unsized(const uint8_t* input, size_t size, uint8_t** output, size_t* output_size, size_t* output_capacity, char* error, size_t error_size);

bool t7_xpak_open(xpak_t* xpak, xpak_read_t read, void* context, char* error, size_t error_size);
bool t7_xpak_open_scratch(xpak_t* xpak, xpak_read_t read, void* context, char* error, size_t error_size);
void t7_xpak_close(xpak_t* xpak);
bool t7_xpak_find(const xpak_t* xpak, uint64_t key, xpak_entry_t* entry);
bool t7_xpak_load_index(xpak_t* xpak, char* error, size_t error_size);
const xpak_index_entry_t* t7_xpak_index_find(const xpak_t* xpak, uint64_t key);
bool t7_xpak_read_parts(const xpak_t* xpak, const xpak_entry_t* entry, xpak_parts_t* out, char* error, size_t error_size);
void t7_xpak_free_parts(xpak_parts_t* parts);
