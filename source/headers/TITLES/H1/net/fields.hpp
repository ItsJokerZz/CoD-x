#pragma once

struct h1_netfield_t
{
    uint16_t offset;
    int16_t  size;
    int16_t  bits;
    uint16_t flags;
};

static_assert(sizeof(h1_netfield_t) == 8, "netfield entry");

inline constexpr size_t H1_PLAYER_STATE_SIZE = 18560;
inline constexpr size_t H1_PLAYER_EXTRA_SIZE = 52;

extern const h1_netfield_t h1_pc_player_fields[252];

extern const h1_netfield_t h1_pc_client_fields[98];

extern const h1_netfield_t h1_pc_entity_fields_1[64];

extern const h1_netfield_t h1_pc_entity_fields_2[64];

extern const h1_netfield_t h1_pc_entity_fields_9[63];

extern const h1_netfield_t h1_pc_entity_fields_18[64];

extern const uint8_t h1_pc_huffman_encode[1024];

extern const uint8_t h1_pc_huffman_decode[926];
