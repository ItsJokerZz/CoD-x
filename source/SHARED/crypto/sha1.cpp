#include "includes.hpp"

#include <cpuid.h>
#include <immintrin.h>

static constexpr size_t BLOCK = 64;
static constexpr unsigned LEAF_FEATURES = 7;
static constexpr unsigned SHA_BIT = 1u << 29;

template <int Round>
__attribute__((target("sha,sse4.1"), always_inline)) static inline void four_rounds(__m128i& state, __m128i& e, __m128i w[4])
{
    __m128i& now = w[Round & 3];

    if constexpr (Round >= 4)
        now = _mm_sha1msg2_epu32(_mm_xor_si128(_mm_sha1msg1_epu32(now, w[(Round + 1) & 3]), w[(Round + 2) & 3]), w[(Round + 3) & 3]);

    const __m128i before = state;

    state = _mm_sha1rnds4_epu32(state, Round ? _mm_sha1nexte_epu32(e, now) : _mm_add_epi32(e, now), Round / 5);
    e = before;
}

template <int... Rounds>
__attribute__((target("sha,sse4.1"), always_inline)) static inline void all_rounds(__m128i& state, __m128i& e, __m128i w[4], std::integer_sequence<int, Rounds...>)
{
    (four_rounds<Rounds>(state, e, w), ...);
}

__attribute__((target("sha,sse4.1"))) static void sha1_blocks_fast(uint32_t out[5], const uint8_t* data, size_t count)
{
    const __m128i order = _mm_set_epi64x(0x0001020304050607ll, 0x08090a0b0c0d0e0fll);
    __m128i state = _mm_shuffle_epi32(_mm_loadu_si128((const __m128i*)out), 0x1B);
    __m128i e = _mm_set_epi32((int)out[4], 0, 0, 0);

    for (; count; --count, data += BLOCK)
    {
        const __m128i state_before = state;
        const __m128i e_before = e;
        __m128i w[4];

        for (int i = 0; i < 4; ++i)
            w[i] = _mm_shuffle_epi8(_mm_loadu_si128((const __m128i*)(data + i * 16)), order);

        all_rounds(state, e, w, std::make_integer_sequence<int, 20>());
        e = _mm_sha1nexte_epu32(e, e_before);
        state = _mm_add_epi32(state, state_before);
    }

    _mm_storeu_si128((__m128i*)out, _mm_shuffle_epi32(state, 0x1B));
    out[4] = (uint32_t)_mm_extract_epi32(e, 3);
}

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

static bool fast_works()
{
    unsigned a = 0, b = 0, c = 0, d = 0;

    if (!__get_cpuid_count(LEAF_FEATURES, 0, &a, &b, &c, &d) || !(b & SHA_BIT))
        return false;

    uint8_t data[BLOCK * 2];
    uint32_t fast[5] = { 1, 2, 3, 4, 5 };
    uint32_t slow[5] = { 1, 2, 3, 4, 5 };

    for (size_t i = 0; i < sizeof(data); ++i)
        data[i] = (uint8_t)(i * 37 + 11);

    sha1_blocks_fast(fast, data, 2);
    sha1_block(slow, data);
    sha1_block(slow, data + BLOCK);

    return !memcmp(fast, slow, sizeof(slow));
}

static void sha1_blocks(uint32_t state[5], const uint8_t* data, size_t count)
{
    static const bool fast = fast_works();

    if (fast)
    {
        sha1_blocks_fast(state, data, count);
        return;
    }

    for (; count; --count, data += BLOCK)
        sha1_block(state, data);
}

void sha1_begin(sha1_t* hash)
{
    static constexpr uint32_t INITIAL[5] = { 0x67452301, 0xEFCDAB89, 0x98BADCFE, 0x10325476, 0xC3D2E1F0 };

    memcpy(hash->state, INITIAL, sizeof(hash->state));
    hash->size = 0;
}

void sha1_add(sha1_t* hash, const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;

    while (size)
    {
        const size_t held = (size_t)(hash->size % sizeof(hash->block));

        if (!held && size >= sizeof(hash->block))
        {
            const size_t count = size / sizeof(hash->block);

            sha1_blocks(hash->state, bytes, count);
            hash->size += count * sizeof(hash->block);
            bytes += count * sizeof(hash->block);
            size -= count * sizeof(hash->block);
            continue;
        }

        const size_t room = sizeof(hash->block) - held;
        const size_t take = size < room ? size : room;

        memcpy(hash->block + held, bytes, take);
        hash->size += take;
        bytes += take;
        size -= take;

        if (take == room)
            sha1_blocks(hash->state, hash->block, 1);
    }
}

void sha1_end(sha1_t* hash, uint8_t out[SHA1_SIZE])
{
    const uint64_t bits = hash->size * 8;
    const size_t held = (size_t)(hash->size % sizeof(hash->block));
    uint8_t tail[128] = { 0x80 };
    const size_t padding = (held < 56 ? 56 : 120) - held;

    for (int i = 0; i < 8; ++i)
        tail[padding + (size_t)i] = (uint8_t)(bits >> (56 - 8 * i));

    sha1_add(hash, tail, padding + 8);

    for (size_t i = 0; i < SHA1_SIZE; ++i)
        out[i] = (uint8_t)(hash->state[i / 4] >> (24 - 8 * (i % 4)));
}

void sha1(const void* data, size_t size, uint8_t out[SHA1_SIZE])
{
    sha1_t hash;

    sha1_begin(&hash);

    if (data)
        sha1_add(&hash, data, size);

    sha1_end(&hash, out);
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
