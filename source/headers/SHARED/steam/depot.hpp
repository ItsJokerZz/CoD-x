#pragma once

inline constexpr size_t DEPOT_CHUNK_MAX = 1024 * 1024;
inline constexpr size_t DEPOT_PACKED_MAX = DEPOT_CHUNK_MAX + 64 * 1024;

struct depot_file_t
{
    const char* name;
    uint64_t    size;
    uint32_t    first;
    uint32_t    count;
    bool        folder;
};

struct depot_chunk_t
{
    uint8_t  id[SHA1_SIZE];
    uint32_t file;
    uint64_t offset;
    uint32_t size;
    uint32_t packed;
};

struct depot_list_t
{
    depot_file_t*  files;
    uint32_t       file_count;
    depot_chunk_t* chunks;
    uint32_t       chunk_count;
    char*          names;
    uint64_t       size;
};

struct depot_unpacker_t
{
    void*           zstd;
    lzma_unpacker_t lzma;
    bool            no_memory;
};

bool depot_list(http_t* http, const steam_hosts_t& hosts, uint32_t depot, uint64_t manifest, uint64_t code, const uint8_t key[STEAM_KEY], depot_list_t* out);
void depot_list_free(depot_list_t* list);

bool depot_unpack(depot_unpacker_t* unpacker, const aes256_t& key, uint8_t* packed, size_t size, uint8_t* out, size_t out_size, const uint8_t id[SHA1_SIZE]);
void depot_unpacker_free(depot_unpacker_t* unpacker);
