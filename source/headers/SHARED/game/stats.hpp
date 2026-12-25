#pragma once

struct iw_stats_header_t
{
    uint32_t magic;
    uint32_t version;
    uint32_t size;
    uint32_t hash;
};

struct iw_stats_store_t
{
    uint32_t magic;
    uint32_t version;
    uint8_t* file;
    size_t   body_size;
    uint32_t (*live_hash)(uint32_t controller);
    bool (*loaded)(uint32_t controller);
    bool (*valid)(const uint8_t* body);
    void (*restore)(uint32_t controller, const uint8_t* body);
    void (*capture)(uint32_t controller, uint8_t* body);
    void (*ensure)(uint32_t controller);
};

inline constexpr uint32_t IW_STATS_HASH = 2166136261u;

uint32_t iw_stats_hash(uint32_t hash, const uint8_t* data, size_t size);
void iw_stats_use(const iw_stats_store_t* store);
bool iw_stats_ready();
bool iw_stats_needed(uint32_t controller);
bool iw_stats_load(uint32_t controller);
void iw_stats_keep_backup(uint32_t controller);
void iw_stats_drop_backup();
void iw_stats_started_new(uint32_t controller);
bool iw_stats_save();
void iw_stats_save_now();
bool iw_stats_reset_blocked(uint32_t controller, uint32_t slot);
void iw_stats_frame();
