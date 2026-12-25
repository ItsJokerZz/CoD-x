#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr int32_t T7_POOL_MODEL = 4;
inline constexpr int32_t T7_POOL_MESH = 5;
inline constexpr int32_t T7_POOL_MATERIAL = 6;
inline constexpr int32_t T7_POOL_IMAGE = 9;

struct asset_pool_t
{
    uintptr_t base;
    uint32_t  size;
    uint32_t  limit;
    uint8_t   single;
    uint8_t   padding[3];
    uint32_t  used;
    uintptr_t free;
};

static_assert(sizeof(asset_pool_t) == 32, "the game's asset pool records are 32 bytes");

asset_pool_t* t7_asset_pool(int32_t type);
uint32_t t7_pool_left(int32_t type);
void* t7_pool_memory(size_t size);
void t7_pool_chain(uintptr_t first, size_t size, uint32_t count);
void t7_pool_room_install();
void t7_pool_room_start();
void t7_pool_room_material(uintptr_t header);
void t7_pool_room_image(uintptr_t header);
bool t7_pool_room_extra_image(uintptr_t at);
uint32_t t7_pool_room_kept(int32_t type);
uint32_t t7_pool_room_beyond(int32_t type);
uint32_t t7_pool_room_first_mesh();
