#pragma once

inline constexpr size_t AES_BLOCK = 16;
inline constexpr size_t AES256_KEY = 32;
inline constexpr size_t GCM_KEY = 16;
inline constexpr size_t GCM_NONCE = 12;
inline constexpr size_t GCM_TAG = 16;
inline constexpr int GCM_POWERS = 4;

struct alignas(16) aes256_t
{
    uint8_t rounds[15][AES_BLOCK];
};

struct alignas(16) gcm_t
{
    uint8_t rounds[11][AES_BLOCK];
    uint8_t powers[GCM_POWERS][AES_BLOCK];
};

void aes256_decrypt_key(aes256_t* key, const uint8_t bytes[AES256_KEY]);
void aes256_ecb_decrypt(const aes256_t& key, const uint8_t in[AES_BLOCK], uint8_t out[AES_BLOCK]);
bool aes256_cbc_decrypt(const aes256_t& key, const uint8_t iv[AES_BLOCK], uint8_t* data, size_t size, size_t* plain);

void gcm_key(gcm_t* key, const uint8_t bytes[GCM_KEY]);
void gcm_encrypt(const gcm_t& key, const uint8_t nonce[GCM_NONCE], const void* extra, size_t extra_size, uint8_t* data, size_t size, uint8_t tag[GCM_TAG]);
bool gcm_decrypt(const gcm_t& key, const uint8_t nonce[GCM_NONCE], const void* extra, size_t extra_size, uint8_t* data, size_t size, const uint8_t tag[GCM_TAG]);
