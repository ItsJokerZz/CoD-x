#pragma once

inline constexpr size_t SHA1_SIZE = 20;

struct sha1_t
{
    uint32_t state[5];
    uint64_t size;
    uint8_t  block[64];
};

void sha1_begin(sha1_t* hash);
void sha1_add(sha1_t* hash, const void* data, size_t size);
void sha1_end(sha1_t* hash, uint8_t out[SHA1_SIZE]);
void sha1(const void* data, size_t size, uint8_t out[SHA1_SIZE]);

bool sha1_self_test();
