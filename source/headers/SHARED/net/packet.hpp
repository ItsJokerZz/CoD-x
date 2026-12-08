#pragma once

inline constexpr size_t NET_OOB_HEADER = 4;
inline constexpr uint32_t NETCHAN_FRAGMENT_BIT = 0x80000000u;

struct net_oob_t
{
    const char* command;
    size_t      command_size;
    const char* payload;
    size_t      payload_size;
};

struct netchan_header_t
{
    uint32_t sequence;
    bool     fragment;
    uint16_t qport;
};

bool net_oob_parse(const void* data, size_t size, net_oob_t* out);
size_t net_oob_build(char* out, size_t out_size, const char* command, char separator, const void* data, size_t data_size);

bool netchan_peek(const void* data, size_t size, bool from_client, netchan_header_t* out);

uint16_t net_checksum(const void* data, size_t size);
bool net_is_oob(const void* data, size_t size);
