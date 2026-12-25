#pragma once

inline constexpr size_t SHA256_SIZE = 32;
inline constexpr size_t SHA256_BLOCK = 64;

struct sha256_t
{
    uint32_t state[8];
    uint64_t size;
    uint8_t  block[SHA256_BLOCK];
};

void sha256_begin(sha256_t* hash);
void sha256_add(sha256_t* hash, const void* data, size_t size);
void sha256_end(sha256_t* hash, uint8_t out[SHA256_SIZE]);
void sha256(const void* data, size_t size, uint8_t out[SHA256_SIZE]);

void hmac_sha256(const uint8_t* key, size_t key_size, const void* data, size_t size, uint8_t out[SHA256_SIZE]);
