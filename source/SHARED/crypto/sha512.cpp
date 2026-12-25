#include "includes.hpp"

static const uint64_t ROUND_CONSTANTS[80] = {
    0x428A2F98D728AE22ull, 0x7137449123EF65CDull, 0xB5C0FBCFEC4D3B2Full, 0xE9B5DBA58189DBBCull,
    0x3956C25BF348B538ull, 0x59F111F1B605D019ull, 0x923F82A4AF194F9Bull, 0xAB1C5ED5DA6D8118ull,
    0xD807AA98A3030242ull, 0x12835B0145706FBEull, 0x243185BE4EE4B28Cull, 0x550C7DC3D5FFB4E2ull,
    0x72BE5D74F27B896Full, 0x80DEB1FE3B1696B1ull, 0x9BDC06A725C71235ull, 0xC19BF174CF692694ull,
    0xE49B69C19EF14AD2ull, 0xEFBE4786384F25E3ull, 0x0FC19DC68B8CD5B5ull, 0x240CA1CC77AC9C65ull,
    0x2DE92C6F592B0275ull, 0x4A7484AA6EA6E483ull, 0x5CB0A9DCBD41FBD4ull, 0x76F988DA831153B5ull,
    0x983E5152EE66DFABull, 0xA831C66D2DB43210ull, 0xB00327C898FB213Full, 0xBF597FC7BEEF0EE4ull,
    0xC6E00BF33DA88FC2ull, 0xD5A79147930AA725ull, 0x06CA6351E003826Full, 0x142929670A0E6E70ull,
    0x27B70A8546D22FFCull, 0x2E1B21385C26C926ull, 0x4D2C6DFC5AC42AEDull, 0x53380D139D95B3DFull,
    0x650A73548BAF63DEull, 0x766A0ABB3C77B2A8ull, 0x81C2C92E47EDAEE6ull, 0x92722C851482353Bull,
    0xA2BFE8A14CF10364ull, 0xA81A664BBC423001ull, 0xC24B8B70D0F89791ull, 0xC76C51A30654BE30ull,
    0xD192E819D6EF5218ull, 0xD69906245565A910ull, 0xF40E35855771202Aull, 0x106AA07032BBD1B8ull,
    0x19A4C116B8D2D0C8ull, 0x1E376C085141AB53ull, 0x2748774CDF8EEB99ull, 0x34B0BCB5E19B48A8ull,
    0x391C0CB3C5C95A63ull, 0x4ED8AA4AE3418ACBull, 0x5B9CCA4F7763E373ull, 0x682E6FF3D6B2B8A3ull,
    0x748F82EE5DEFB2FCull, 0x78A5636F43172F60ull, 0x84C87814A1F0AB72ull, 0x8CC702081A6439ECull,
    0x90BEFFFA23631E28ull, 0xA4506CEBDE82BDE9ull, 0xBEF9A3F7B2C67915ull, 0xC67178F2E372532Bull,
    0xCA273ECEEA26619Cull, 0xD186B8C721C0C207ull, 0xEADA7DD6CDE0EB1Eull, 0xF57D4F7FEE6ED178ull,
    0x06F067AA72176FBAull, 0x0A637DC5A2C898A6ull, 0x113F9804BEF90DAEull, 0x1B710B35131C471Bull,
    0x28DB77F523047D84ull, 0x32CAAB7B40C72493ull, 0x3C9EBE0A15C9BEBCull, 0x431D67C49C100D4Cull,
    0x4CC5D4BECB3E42B6ull, 0x597F299CFC657E2Aull, 0x5FCB6FAB3AD6FAECull, 0x6C44198C4A475817ull
};

static uint64_t rol64(uint64_t value, int bits)
{
    return (value << bits) | (value >> (64 - bits));
}

static void sha512_block(uint64_t state[8], const uint8_t block[128])
{
    uint64_t w[80];

    for (int i = 0; i < 16; ++i)
    {
        uint64_t word = 0;

        for (int j = 0; j < 8; ++j)
            word = (word << 8) | block[i * 8 + j];

        w[i] = word;
    }

    for (int i = 16; i < 80; ++i)
    {
        const uint64_t s1 = rol64(w[i - 2], 45) ^ rol64(w[i - 2], 3) ^ (w[i - 2] >> 6);
        const uint64_t s0 = rol64(w[i - 15], 63) ^ rol64(w[i - 15], 56) ^ (w[i - 15] >> 7);

        w[i] = w[i - 16] + s0 + w[i - 7] + s1;
    }

    uint64_t a = state[0], b = state[1], c = state[2], d = state[3];
    uint64_t e = state[4], f = state[5], g = state[6], h = state[7];

    for (int i = 0; i < 80; ++i)
    {
        const uint64_t t1 = h + (rol64(e, 50) ^ rol64(e, 46) ^ rol64(e, 23)) + ((e & f) ^ (~e & g)) + ROUND_CONSTANTS[i] + w[i];
        const uint64_t t2 = (rol64(a, 36) ^ rol64(a, 30) ^ rol64(a, 25)) + ((a & b) ^ (a & c) ^ (b & c));

        h = g;
        g = f;
        f = e;
        e = d + t1;
        d = c;
        c = b;
        b = a;
        a = t1 + t2;
    }

    state[0] += a;
    state[1] += b;
    state[2] += c;
    state[3] += d;
    state[4] += e;
    state[5] += f;
    state[6] += g;
    state[7] += h;
}

static void digest(uint64_t state[8], const void* data, size_t size, uint8_t* out, size_t out_size)
{
    if (!data)
        size = 0;

    const uint8_t* p = (const uint8_t*)data;
    size_t remaining = size;

    while (remaining >= 128)
    {
        sha512_block(state, p);
        p += 128;
        remaining -= 128;
    }

    uint8_t tail[256];
    memset(tail, 0, sizeof(tail));

    if (remaining)
        memcpy(tail, p, remaining);

    tail[remaining] = 0x80;

    const size_t tail_size = remaining < 112 ? 128 : 256;
    const uint64_t bits = (uint64_t)size * 8;

    for (int i = 0; i < 8; ++i)
        tail[tail_size - 1 - (size_t)i] = (uint8_t)(bits >> (8 * i));

    sha512_block(state, tail);

    if (tail_size == 256)
        sha512_block(state, tail + 128);

    for (size_t i = 0; i < out_size; ++i)
        out[i] = (uint8_t)(state[i / 8] >> (56 - 8 * (i % 8)));
}

void sha512(const void* data, size_t size, uint8_t out[SHA512_SIZE])
{
    uint64_t state[8] = {
        0x6A09E667F3BCC908ull, 0xBB67AE8584CAA73Bull, 0x3C6EF372FE94F82Bull, 0xA54FF53A5F1D36F1ull,
        0x510E527FADE682D1ull, 0x9B05688C2B3E6C1Full, 0x1F83D9ABFB41BD6Bull, 0x5BE0CD19137E2179ull
    };

    digest(state, data, size, out, SHA512_SIZE);
}

void sha384(const void* data, size_t size, uint8_t out[SHA384_SIZE])
{
    uint64_t state[8] = {
        0xCBBB9D5DC1059ED8ull, 0x629A292A367CD507ull, 0x9159015A3070DD17ull, 0x152FECD8F70E5939ull,
        0x67332667FFC00B31ull, 0x8EB44A8768581511ull, 0xDB0C2E0D64F98FA7ull, 0x47B5481DBEFA4FA4ull
    };

    digest(state, data, size, out, SHA384_SIZE);
}

bool sha512_self_test()
{
    static const uint8_t expected[SHA512_SIZE] = {
        0xDD, 0xAF, 0x35, 0xA1, 0x93, 0x61, 0x7A, 0xBA, 0xCC, 0x41, 0x73, 0x49, 0xAE, 0x20, 0x41, 0x31,
        0x12, 0xE6, 0xFA, 0x4E, 0x89, 0xA9, 0x7E, 0xA2, 0x0A, 0x9E, 0xEE, 0xE6, 0x4B, 0x55, 0xD3, 0x9A,
        0x21, 0x92, 0x99, 0x2A, 0x27, 0x4F, 0xC1, 0xA8, 0x36, 0xBA, 0x3C, 0x23, 0xA3, 0xFE, 0xEB, 0xBD,
        0x45, 0x4D, 0x44, 0x23, 0x64, 0x3C, 0xE8, 0x0E, 0x2A, 0x9A, 0xC9, 0x4F, 0xA5, 0x4C, 0xA4, 0x9F
    };

    uint8_t result[SHA512_SIZE];
    sha512("abc", 3, result);

    return !memcmp(result, expected, sizeof(expected));
}
