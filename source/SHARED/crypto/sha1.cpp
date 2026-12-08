#include "includes.hpp"

static uint32_t rol32(uint32_t value, int bits)
{
    return (value << bits) | (value >> (32 - bits));
}

static void sha1_block(uint32_t state[5], const uint8_t block[64])
{
    uint32_t w[80];

    for (int i = 0; i < 16; ++i)
        w[i] = ((uint32_t)block[i * 4] << 24) | ((uint32_t)block[i * 4 + 1] << 16) | ((uint32_t)block[i * 4 + 2] << 8) | (uint32_t)block[i * 4 + 3];

    for (int i = 16; i < 80; ++i)
        w[i] = rol32(w[i - 3] ^ w[i - 8] ^ w[i - 14] ^ w[i - 16], 1);

    uint32_t a = state[0], b = state[1], c = state[2], d = state[3], e = state[4];

    for (int i = 0; i < 80; ++i)
    {
        uint32_t f, k;

        if (i < 20)
        {
            f = (b & c) | (~b & d);
            k = 0x5A827999;
        }
        else if (i < 40)
        {
            f = b ^ c ^ d;
            k = 0x6ED9EBA1;
        }
        else if (i < 60)
        {
            f = (b & c) | (b & d) | (c & d);
            k = 0x8F1BBCDC;
        }
        else
        {
            f = b ^ c ^ d;
            k = 0xCA62C1D6;
        }

        const uint32_t next = rol32(a, 5) + f + e + k + w[i];

        e = d;
        d = c;
        c = rol32(b, 30);
        b = a;
        a = next;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
}

void sha1(const void* data, size_t size, uint8_t out[SHA1_SIZE])
{
    uint32_t state[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };

    if (!data)
        size = 0;

    const uint8_t* p = (const uint8_t*)data;
    size_t remaining = size;

    while (remaining >= 64)
    {
        sha1_block(state, p);
        p += 64;
        remaining -= 64;
    }

    uint8_t tail[128];
    memset(tail, 0, sizeof(tail));

    if (remaining)
        memcpy(tail, p, remaining);

    tail[remaining] = 0x80;

    const size_t tail_size = remaining < 56 ? 64 : 128;
    const uint64_t bits = (uint64_t)size * 8;

    for (int i = 0; i < 8; ++i)
        tail[tail_size - 1 - (size_t)i] = (uint8_t)(bits >> (8 * i));

    sha1_block(state, tail);

    if (tail_size == 128)
        sha1_block(state, tail + 64);

    for (int i = 0; i < 5; ++i)
    {
        out[i * 4] = (uint8_t)(state[i] >> 24);
        out[i * 4 + 1] = (uint8_t)(state[i] >> 16);
        out[i * 4 + 2] = (uint8_t)(state[i] >> 8);
        out[i * 4 + 3] = (uint8_t)state[i];
    }
}

bool sha1_self_test()
{
    static const uint8_t expected[SHA1_SIZE] = {
        0xA9, 0x99, 0x3E, 0x36, 0x47, 0x06, 0x81, 0x6A, 0xBA, 0x3E,
        0x25, 0x71, 0x78, 0x50, 0xC2, 0x6C, 0x9C, 0xD0, 0xD8, 0x9D
    };

    uint8_t digest[SHA1_SIZE];
    sha1("abc", 3, digest);

    return !memcmp(digest, expected, sizeof(expected));
}
