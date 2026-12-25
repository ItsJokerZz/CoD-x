#pragma once

inline constexpr int ZONE_TYPE_COUNT = 103;
inline constexpr int ZONE_TYPE_SLOTS = 128;
inline constexpr size_t ZONE_HEADER_SIZE = 0x248;
inline constexpr size_t ZONE_HEADER_SERVER = 12;
inline constexpr size_t ZONE_HEADER_PLATFORM = 14;
inline constexpr size_t ZONE_HEADER_CHECKSUM = 0x1C;
inline constexpr size_t ZONE_HEADER_CHECKSUM_SIZE = 16;
inline constexpr size_t ZONE_HEADER_NAME = 0xF8;
inline constexpr size_t ZONE_HEADER_NAME_SIZE = 0x40;
inline constexpr uint8_t ZONE_PLATFORM_PC = 0;
inline constexpr uint8_t ZONE_PLATFORM_PS4 = 2;

struct zone_scan_t
{
    bool     ok;
    char     error[96];
    uint32_t version;
    uint8_t  server;
    uint8_t  compression;
    uint8_t  platform;
    uint8_t  encrypted;
    uint8_t  checksum[ZONE_HEADER_CHECKSUM_SIZE];
    char     name[ZONE_HEADER_NAME_SIZE];
    uint64_t zone_size;
    uint64_t file_size;
    uint32_t string_count;
    uint32_t depend_count;
    uint32_t asset_count;
    uint32_t type_counts[ZONE_TYPE_SLOTS];
};

bool t7_zone_header_magic(const uint8_t* header);
bool t7_zone_file_ported(const char* path);
bool t7_zone_scan(const char* path, zone_scan_t* out);
const char* t7_zone_type_name(int type);
