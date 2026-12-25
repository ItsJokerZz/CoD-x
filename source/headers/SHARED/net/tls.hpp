#pragma once

inline constexpr size_t TLS_SECRET = 32;
inline constexpr size_t TLS_RECORD_HEAD = 5;
inline constexpr size_t TLS_RECORD_MAX = 16384 + 256;
inline constexpr size_t TLS_HOST_SIZE = 128;

using net_stop_t = bool (*)();

struct tls_keys_t
{
    gcm_t    key;
    uint8_t  iv[GCM_NONCE];
    uint8_t  secret[TLS_SECRET];
    uint64_t sequence;
};

struct tls_t
{
    SceNetId   socket;
    net_stop_t stopped;
    bool       secure;
    bool       ended;
    tls_keys_t read_keys;
    tls_keys_t write_keys;
    uint8_t    record[TLS_RECORD_HEAD + TLS_RECORD_MAX];
    size_t     plain_at;
    size_t     plain_end;
    uint8_t    out[TLS_RECORD_HEAD + TLS_RECORD_MAX];
};

bool tls_open(tls_t* tls, const char* host, uint16_t port, bool secure, net_stop_t stopped, bool checked = false);
int tls_read(tls_t* tls, void* out, size_t size);
bool tls_write(tls_t* tls, const void* data, size_t size);
void tls_close(tls_t* tls);
