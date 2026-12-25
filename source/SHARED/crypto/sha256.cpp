#include "includes.hpp"

static constexpr uint32_t INITIAL[8] = { 0x6A09E667, 0xBB67AE85, 0x3C6EF372, 0xA54FF53A, 0x510E527F, 0x9B05688C, 0x1F83D9AB, 0x5BE0CD19 };

static constexpr uint32_t ROUNDS[64] = {
    0x428A2F98, 0x71374491, 0xB5C0FBCF, 0xE9B5DBA5, 0x3956C25B, 0x59F111F1, 0x923F82A4, 0xAB1C5ED5,
    0xD807AA98, 0x12835B01, 0x243185BE, 0x550C7DC3, 0x72BE5D74, 0x80DEB1FE, 0x9BDC06A7, 0xC19BF174,
    0xE49B69C1, 0xEFBE4786, 0x0FC19DC6, 0x240CA1CC, 0x2DE92C6F, 0x4A7484AA, 0x5CB0A9DC, 0x76F988DA,
    0x983E5152, 0xA831C66D, 0xB00327C8, 0xBF597FC7, 0xC6E00BF3, 0xD5A79147, 0x06CA6351, 0x14292967,
    0x27B70A85, 0x2E1B2138, 0x4D2C6DFC, 0x53380D13, 0x650A7354, 0x766A0ABB, 0x81C2C92E, 0x92722C85,
    0xA2BFE8A1, 0xA81A664B, 0xC24B8B70, 0xC76C51A3, 0xD192E819, 0xD6990624, 0xF40E3585, 0x106AA070,
    0x19A4C116, 0x1E376C08, 0x2748774C, 0x34B0BCB5, 0x391C0CB3, 0x4ED8AA4A, 0x5B9CCA4F, 0x682E6FF3,
    0x748F82EE, 0x78A5636F, 0x84C87814, 0x8CC70208, 0x90BEFFFA, 0xA4506CEB, 0xBEF9A3F7, 0xC67178F2
};

static uint32_t ror32(uint32_t value, int bits)
{
    return (value >> bits) | (value << (32 - bits));
}

static void sha256_block(uint32_t state[8], const uint8_t block[SHA256_BLOCK])
{
    uint32_t w[64];

    for (int i = 0; i < 16; ++i)
        w[i] = ((uint32_t)block[i * 4] << 24) | ((uint32_t)block[i * 4 + 1] << 16) | ((uint32_t)block[i * 4 + 2] << 8) | (uint32_t)block[i * 4 + 3];

    for (int i = 16; i < 64; ++i)
    {
        const uint32_t low = ror32(w[i - 15], 7) ^ ror32(w[i - 15], 18) ^ (w[i - 15] >> 3);
        const uint32_t high = ror32(w[i - 2], 17) ^ ror32(w[i - 2], 19) ^ (w[i - 2] >> 10);

        w[i] = w[i - 16] + low + w[i - 7] + high;
    }

    uint32_t v[8];

    memcpy(v, state, sizeof(v));

    for (int i = 0; i < 64; ++i)
    {
        const uint32_t high = ror32(v[4], 6) ^ ror32(v[4], 11) ^ ror32(v[4], 25);
        const uint32_t choice = (v[4] & v[5]) ^ (~v[4] & v[6]);
        const uint32_t first = v[7] + high + choice + ROUNDS[i] + w[i];
        const uint32_t low = ror32(v[0], 2) ^ ror32(v[0], 13) ^ ror32(v[0], 22);
        const uint32_t majority = (v[0] & v[1]) ^ (v[0] & v[2]) ^ (v[1] & v[2]);

        v[7] = v[6];
        v[6] = v[5];
        v[5] = v[4];
        v[4] = v[3] + first;
        v[3] = v[2];
        v[2] = v[1];
        v[1] = v[0];
        v[0] = first + low + majority;
    }

    for (int i = 0; i < 8; ++i)
        state[i] += v[i];
}

void sha256_begin(sha256_t* hash)
{
    memcpy(hash->state, INITIAL, sizeof(hash->state));
    hash->size = 0;
}

void sha256_add(sha256_t* hash, const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;

    while (size)
    {
        const size_t held = (size_t)(hash->size % SHA256_BLOCK);

        if (!held && size >= SHA256_BLOCK)
        {
            sha256_block(hash->state, bytes);
            hash->size += SHA256_BLOCK;
            bytes += SHA256_BLOCK;
            size -= SHA256_BLOCK;
            continue;
        }

        const size_t room = SHA256_BLOCK - held;
        const size_t take = size < room ? size : room;

        memcpy(hash->block + held, bytes, take);
        hash->size += take;
        bytes += take;
        size -= take;

        if (take == room)
            sha256_block(hash->state, hash->block);
    }
}

void sha256_end(sha256_t* hash, uint8_t out[SHA256_SIZE])
{
    const uint64_t bits = hash->size * 8;
    const size_t held = (size_t)(hash->size % SHA256_BLOCK);
    uint8_t tail[SHA256_BLOCK * 2] = { 0x80 };
    const size_t padding = (held < 56 ? 56 : 120) - held;

    for (int i = 0; i < 8; ++i)
        tail[padding + (size_t)i] = (uint8_t)(bits >> (56 - 8 * i));

    sha256_add(hash, tail, padding + 8);

    for (int i = 0; i < 32; ++i)
        out[i] = (uint8_t)(hash->state[i / 4] >> (24 - 8 * (i % 4)));
}

void sha256(const void* data, size_t size, uint8_t out[SHA256_SIZE])
{
    sha256_t hash;

    sha256_begin(&hash);
    sha256_add(&hash, data, size);
    sha256_end(&hash, out);
}

void hmac_sha256(const uint8_t* key, size_t key_size, const void* data, size_t size, uint8_t out[SHA256_SIZE])
{
    uint8_t pad[SHA256_BLOCK] = {};
    sha256_t hash;

    if (key_size > sizeof(pad))
        sha256(key, key_size, pad);
    else if (key_size)
        memcpy(pad, key, key_size);

    for (uint8_t& value : pad)
        value ^= 0x36;

    sha256_begin(&hash);
    sha256_add(&hash, pad, sizeof(pad));
    sha256_add(&hash, data, size);
    sha256_end(&hash, out);

    for (uint8_t& value : pad)
        value ^= 0x36 ^ 0x5C;

    sha256_begin(&hash);
    sha256_add(&hash, pad, sizeof(pad));
    sha256_add(&hash, out, SHA256_SIZE);
    sha256_end(&hash, out);
}
