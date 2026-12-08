#pragma once

inline constexpr int LUA_FILE_SLOTS = 64;
inline constexpr size_t LUA_FILE_ASSET_MAX = 128;
inline constexpr size_t LUA_FILE_BYTES_MAX = 1024 * 1024;
inline constexpr char LUA_FILE_FOLDER[] = "lui";

struct lua_file_t
{
    const char* name;
    int32_t     length;
    int32_t     reserved;
    const char* buffer;
};

static_assert(sizeof(lua_file_t) == 0x18 && offsetof(lua_file_t, length) == 0x08 && offsetof(lua_file_t, buffer) == 0x10, "the raw file layout the engine reads");

struct lua_file_copy_t
{
    const char*          asset;
    const unsigned char* begin;
    const unsigned char* end;
    lua_file_t           file;
    volatile int         logged;
};

const lua_file_t* lua_file_find(const char* asset);
const lua_file_t* lua_file_copy_find(lua_file_copy_t* copies, int count, const char* asset);
bool lua_file_owns(const void* asset);
const char* lua_file_feed(const void* asset, uint64_t* size);
int lua_file_count();
void lua_file_flush();

bool lua_file_use_folder(const char* directory);
