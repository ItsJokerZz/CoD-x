#pragma once

inline constexpr size_t FRAGMENT_DATA = 0x400;
inline constexpr size_t FRAGMENT_HEADER = sizeof(uint64_t) + sizeof(uint32_t) + sizeof(uint32_t);
inline constexpr uint32_t FRAGMENT_PIECES_MAX = 100;
inline constexpr int FRAGMENT_SLOTS_MAX = 4;

struct fragment_slot_t
{
    uint8_t  ip[4];
    uint16_t port;
    bool     used;
    uint64_t id;
    uint32_t count;
    uint32_t received;
    size_t   last_size;
    uint64_t started;
    uint8_t* data;
    uint8_t  have[FRAGMENT_PIECES_MAX];
};

struct fragment_table_t
{
    int             slots_used;
    uint32_t        pieces_max;
    uint64_t        timeout_us;
    fragment_slot_t slots[FRAGMENT_SLOTS_MAX];
};

uint8_t* fragment_take(fragment_table_t* table, const uint8_t ip[4], uint16_t port, const uint8_t* body, size_t size, uint64_t now, size_t* total, fragment_slot_t** slot);
void fragment_release(fragment_slot_t* slot);
void fragment_expire(fragment_table_t* table, uint64_t now);
void fragment_clear(fragment_table_t* table);
size_t fragment_write(uint8_t* out, uint64_t id, uint32_t count, uint32_t index, const uint8_t* payload, size_t size);
