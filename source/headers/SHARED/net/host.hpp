#pragma once

using send_raw_t = int (*)(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len);

inline constexpr size_t IW_HOST_TRAILER = 3;
inline constexpr size_t IW_HOST_OOB_HEADER = 4;
inline constexpr int IW_HOST_CLIENTS_MAX = 18;

struct iw_host_numbers_t
{
    char protocol[16];
    char checksum[16];
    char statver[32];
};

struct iw_host_keys_t
{
    const char* protocol;
    const char* checksum;
    const char* statver;
    const char* password;
    const char* name;
};

struct iw_host_reply_t
{
    int         socket;
    const void* to;
    uint32_t    to_size;
    send_raw_t  send;
};

struct iw_host_t
{
    const char*     game_name;
    const char*     port_dvar;
    iw_host_keys_t  keys;
    uint8_t         trailer_mark;
    const uint8_t*  local_ids;
    int             local_id_count;
    uint16_t (*checksum)(const void* data, size_t size);
    bool (*hosting)();
    int (*slots)();
    void (*count)(int* humans, int* bots);
    void (*info_tail)(char* out, size_t size);
    void (*numbers)(iw_host_numbers_t* out);
    size_t (*from_pc)(uint8_t* data, size_t size, const iw_host_reply_t& reply);
};

void iw_host_use(const iw_host_t* host);
void iw_host_frame();
bool iw_host_active();
bool iw_host_known(const uint8_t ip[4], uint16_t port);
bool iw_host_joined(const uint8_t ip[4], uint16_t raw_port);
bool iw_host_trailer_valid(const uint8_t* data, size_t size);
bool iw_host_oob_is(const uint8_t* data, size_t size, const char* command);
size_t iw_host_stats_from_pc(uint8_t* data, size_t size);
int iw_host_inbound(uint8_t* buffer, uint64_t capacity, int received, const iw_host_reply_t& reply);
size_t iw_host_outbound(const uint8_t* data, size_t size, const void* to);
