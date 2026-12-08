#pragma once

inline constexpr size_t BLOCK_PATH_MAX = 320;
inline constexpr size_t BLOCK_SIZE_MAX = 64 * 1024 * 1024;
inline constexpr uint32_t BLOCK_SAVE_GAP = 4;

struct block_ops_t
{
    uint8_t* (*address)(void* user);
    bool (*ready)(void* user);
    void (*before_save)(void* user, uint8_t* block);
    bool (*accept)(void* user, const uint8_t* candidate);
    bool (*after_load)(void* user);
};

struct block_saver_t
{
    const char*        name;
    char               path[BLOCK_PATH_MAX];
    char               backup[BLOCK_PATH_MAX];
    char               previous[BLOCK_PATH_MAX];
    size_t             size;
    const block_ops_t* ops;
    void*              user;
    uint32_t           gap;
    uint32_t           last_sample;
    uint32_t           last_saved;
    uint32_t           since_save;
    bool               primed;
    bool               frozen;
    bool               backed_up;
};

bool block_init(block_saver_t* saver, const char* name, const char* path, size_t size, const block_ops_t* ops, void* user);

bool block_save(block_saver_t* saver);
bool block_load(block_saver_t* saver);
bool block_backup(block_saver_t* saver);
bool block_restore(block_saver_t* saver);
bool block_wipe(block_saver_t* saver);
void block_tick(block_saver_t* saver);
