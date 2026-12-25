#include "includes.hpp"

#include <immintrin.h>

static constexpr int AES128_ROUNDS = 10;
static constexpr int AES256_ROUNDS = 14;
static constexpr int LANES = 8;

static __m128i load(const void* at)
{
    return _mm_loadu_si128((const __m128i*)at);
}

static void store(void* at, __m128i value)
{
    _mm_storeu_si128((__m128i*)at, value);
}

static __m128i expand(__m128i key, __m128i assist)
{
    key = _mm_xor_si128(key, _mm_slli_si128(key, 4));
    key = _mm_xor_si128(key, _mm_slli_si128(key, 4));
    key = _mm_xor_si128(key, _mm_slli_si128(key, 4));

    return _mm_xor_si128(key, assist);
}

template <int Constant>
static __m128i expand_first(__m128i key, __m128i last)
{
    return expand(key, _mm_shuffle_epi32(_mm_aeskeygenassist_si128(last, Constant), 0xFF));
}

static __m128i expand_second(__m128i key, __m128i last)
{
    return expand(key, _mm_shuffle_epi32(_mm_aeskeygenassist_si128(last, 0), 0xAA));
}

void aes256_decrypt_key(aes256_t* key, const uint8_t bytes[AES256_KEY])
{
    __m128i k[AES256_ROUNDS + 1];

    k[0] = load(bytes);
    k[1] = load(bytes + 16);
    k[2] = expand_first<0x01>(k[0], k[1]);
    k[3] = expand_second(k[1], k[2]);
    k[4] = expand_first<0x02>(k[2], k[3]);
    k[5] = expand_second(k[3], k[4]);
    k[6] = expand_first<0x04>(k[4], k[5]);
    k[7] = expand_second(k[5], k[6]);
    k[8] = expand_first<0x08>(k[6], k[7]);
    k[9] = expand_second(k[7], k[8]);
    k[10] = expand_first<0x10>(k[8], k[9]);
    k[11] = expand_second(k[9], k[10]);
    k[12] = expand_first<0x20>(k[10], k[11]);
    k[13] = expand_second(k[11], k[12]);
    k[14] = expand_first<0x40>(k[12], k[13]);

    store(key->rounds[0], k[AES256_ROUNDS]);

    for (int i = 1; i < AES256_ROUNDS; ++i)
        store(key->rounds[i], _mm_aesimc_si128(k[AES256_ROUNDS - i]));

    store(key->rounds[AES256_ROUNDS], k[0]);
}

template <int Count>
static void decrypt_lanes(const aes256_t& key, __m128i* lanes)
{
    __m128i round = load(key.rounds[0]);

    for (int i = 0; i < Count; ++i)
        lanes[i] = _mm_xor_si128(lanes[i], round);

    for (int r = 1; r < AES256_ROUNDS; ++r)
    {
        round = load(key.rounds[r]);

        for (int i = 0; i < Count; ++i)
            lanes[i] = _mm_aesdec_si128(lanes[i], round);
    }

    round = load(key.rounds[AES256_ROUNDS]);

    for (int i = 0; i < Count; ++i)
        lanes[i] = _mm_aesdeclast_si128(lanes[i], round);
}

void aes256_ecb_decrypt(const aes256_t& key, const uint8_t in[AES_BLOCK], uint8_t out[AES_BLOCK])
{
    __m128i lane = load(in);

    decrypt_lanes<1>(key, &lane);
    store(out, lane);
}

template <int Count>
static __m128i cbc_lanes(const aes256_t& key, __m128i before, uint8_t* data)
{
    __m128i in[Count];
    __m128i lanes[Count];

    for (int i = 0; i < Count; ++i)
        in[i] = lanes[i] = load(data + (size_t)i * AES_BLOCK);

    decrypt_lanes<Count>(key, lanes);

    for (int i = 0; i < Count; ++i)
        store(data + (size_t)i * AES_BLOCK, _mm_xor_si128(lanes[i], i ? in[i - 1] : before));

    return in[Count - 1];
}

bool aes256_cbc_decrypt(const aes256_t& key, const uint8_t iv[AES_BLOCK], uint8_t* data, size_t size, size_t* plain)
{
    if (!size || size % AES_BLOCK)
        return false;

    __m128i before = load(iv);
    size_t at = 0;

    for (; at + LANES * AES_BLOCK <= size; at += LANES * AES_BLOCK)
        before = cbc_lanes<LANES>(key, before, data + at);

    for (; at < size; at += AES_BLOCK)
        before = cbc_lanes<1>(key, before, data + at);

    const uint8_t padding = data[size - 1];

    if (!padding || padding > AES_BLOCK)
        return false;

    for (size_t i = size - padding; i < size; ++i)
        if (data[i] != padding)
            return false;

    *plain = size - padding;

    return true;
}

static __m128i encrypt_one(const gcm_t& key, __m128i lane)
{
    lane = _mm_xor_si128(lane, load(key.rounds[0]));

    for (int r = 1; r < AES128_ROUNDS; ++r)
        lane = _mm_aesenc_si128(lane, load(key.rounds[r]));

    return _mm_aesenclast_si128(lane, load(key.rounds[AES128_ROUNDS]));
}

static __m128i flip(__m128i value)
{
    return _mm_shuffle_epi8(value, _mm_set_epi8(0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12, 13, 14, 15));
}

struct product_t
{
    __m128i low;
    __m128i high;
};

static product_t multiply(__m128i a, __m128i b)
{
    const __m128i middle = _mm_xor_si128(_mm_clmulepi64_si128(a, b, 0x10), _mm_clmulepi64_si128(a, b, 0x01));

    return {
        _mm_xor_si128(_mm_clmulepi64_si128(a, b, 0x00), _mm_slli_si128(middle, 8)),
        _mm_xor_si128(_mm_clmulepi64_si128(a, b, 0x11), _mm_srli_si128(middle, 8)),
    };
}

static __m128i reduce(product_t p)
{
    const __m128i low_carry = _mm_srli_epi32(p.low, 31);
    const __m128i high_carry = _mm_srli_epi32(p.high, 31);

    p.low = _mm_or_si128(_mm_slli_epi32(p.low, 1), _mm_slli_si128(low_carry, 4));
    p.high = _mm_or_si128(_mm_or_si128(_mm_slli_epi32(p.high, 1), _mm_slli_si128(high_carry, 4)), _mm_srli_si128(low_carry, 12));

    const __m128i folded = _mm_xor_si128(_mm_xor_si128(_mm_slli_epi32(p.low, 31), _mm_slli_epi32(p.low, 30)), _mm_slli_epi32(p.low, 25));

    p.low = _mm_xor_si128(p.low, _mm_slli_si128(folded, 12));

    __m128i rest = _mm_xor_si128(_mm_xor_si128(_mm_srli_epi32(p.low, 1), _mm_srli_epi32(p.low, 2)), _mm_srli_epi32(p.low, 7));

    rest = _mm_xor_si128(rest, _mm_srli_si128(folded, 4));

    return _mm_xor_si128(p.high, _mm_xor_si128(p.low, rest));
}

void gcm_key(gcm_t* key, const uint8_t bytes[GCM_KEY])
{
    __m128i k = load(bytes);

    store(key->rounds[0], k);
    store(key->rounds[1], k = expand_first<0x01>(k, k));
    store(key->rounds[2], k = expand_first<0x02>(k, k));
    store(key->rounds[3], k = expand_first<0x04>(k, k));
    store(key->rounds[4], k = expand_first<0x08>(k, k));
    store(key->rounds[5], k = expand_first<0x10>(k, k));
    store(key->rounds[6], k = expand_first<0x20>(k, k));
    store(key->rounds[7], k = expand_first<0x40>(k, k));
    store(key->rounds[8], k = expand_first<0x80>(k, k));
    store(key->rounds[9], k = expand_first<0x1B>(k, k));
    store(key->rounds[10], expand_first<0x36>(k, k));

    const __m128i first = flip(encrypt_one(*key, _mm_setzero_si128()));
    __m128i power = first;

    for (int i = 0; i < GCM_POWERS; ++i)
    {
        store(key->powers[i], power);
        power = reduce(multiply(power, first));
    }
}

static __m128i hash_blocks(const gcm_t& key, __m128i sum, const uint8_t* data, size_t size)
{
    size_t at = 0;

    for (; at + GCM_POWERS * AES_BLOCK <= size; at += GCM_POWERS * AES_BLOCK)
    {
        product_t total = multiply(_mm_xor_si128(sum, flip(load(data + at))), load(key.powers[GCM_POWERS - 1]));

        for (int i = 1; i < GCM_POWERS; ++i)
        {
            const product_t part = multiply(flip(load(data + at + (size_t)i * AES_BLOCK)), load(key.powers[GCM_POWERS - 1 - i]));

            total.low = _mm_xor_si128(total.low, part.low);
            total.high = _mm_xor_si128(total.high, part.high);
        }

        sum = reduce(total);
    }

    while (at < size)
    {
        uint8_t block[AES_BLOCK] = {};
        const size_t take = size - at < AES_BLOCK ? size - at : AES_BLOCK;

        memcpy(block, data + at, take);
        sum = reduce(multiply(_mm_xor_si128(sum, flip(load(block))), load(key.powers[0])));
        at += take;
    }

    return sum;
}

static __m128i counter_block(const uint8_t nonce[GCM_NONCE], uint32_t counter)
{
    uint8_t block[AES_BLOCK];

    memcpy(block, nonce, GCM_NONCE);

    for (int i = 0; i < 4; ++i)
        block[GCM_NONCE + (size_t)i] = (uint8_t)(counter >> (24 - 8 * i));

    return load(block);
}

static void count_over(const gcm_t& key, const uint8_t nonce[GCM_NONCE], uint8_t* data, size_t size)
{
    const __m128i order = _mm_set_epi8(12, 13, 14, 15, 11, 10, 9, 8, 7, 6, 5, 4, 3, 2, 1, 0);
    __m128i counter = _mm_shuffle_epi8(counter_block(nonce, 2), order);
    const __m128i one = _mm_set_epi32(1, 0, 0, 0);
    size_t at = 0;

    for (; at + LANES * AES_BLOCK <= size; at += LANES * AES_BLOCK)
    {
        __m128i lanes[LANES];
        __m128i round = load(key.rounds[0]);

        for (__m128i& lane : lanes)
        {
            lane = _mm_xor_si128(_mm_shuffle_epi8(counter, order), round);
            counter = _mm_add_epi32(counter, one);
        }

        for (int r = 1; r < AES128_ROUNDS; ++r)
        {
            round = load(key.rounds[r]);

            for (__m128i& lane : lanes)
                lane = _mm_aesenc_si128(lane, round);
        }

        round = load(key.rounds[AES128_ROUNDS]);

        for (int i = 0; i < LANES; ++i)
        {
            uint8_t* const block = data + at + (size_t)i * AES_BLOCK;

            store(block, _mm_xor_si128(load(block), _mm_aesenclast_si128(lanes[i], round)));
        }
    }

    while (at < size)
    {
        uint8_t stream[AES_BLOCK];
        const size_t take = size - at < AES_BLOCK ? size - at : AES_BLOCK;

        store(stream, encrypt_one(key, _mm_shuffle_epi8(counter, order)));
        counter = _mm_add_epi32(counter, one);

        for (size_t i = 0; i < take; ++i)
            data[at + i] ^= stream[i];

        at += take;
    }
}

static void make_tag(const gcm_t& key, const uint8_t nonce[GCM_NONCE], const void* extra, size_t extra_size, const uint8_t* data, size_t size, uint8_t tag[GCM_TAG])
{
    __m128i sum = hash_blocks(key, _mm_setzero_si128(), (const uint8_t*)extra, extra_size);

    sum = hash_blocks(key, sum, data, size);
    sum = reduce(multiply(_mm_xor_si128(sum, _mm_set_epi64x((long long)(extra_size * 8), (long long)(size * 8))), load(key.powers[0])));
    store(tag, _mm_xor_si128(flip(sum), encrypt_one(key, counter_block(nonce, 1))));
}

void gcm_encrypt(const gcm_t& key, const uint8_t nonce[GCM_NONCE], const void* extra, size_t extra_size, uint8_t* data, size_t size, uint8_t tag[GCM_TAG])
{
    count_over(key, nonce, data, size);
    make_tag(key, nonce, extra, extra_size, data, size, tag);
}

bool gcm_decrypt(const gcm_t& key, const uint8_t nonce[GCM_NONCE], const void* extra, size_t extra_size, uint8_t* data, size_t size, const uint8_t tag[GCM_TAG])
{
    uint8_t expected[GCM_TAG];
    uint8_t different = 0;

    make_tag(key, nonce, extra, extra_size, data, size, expected);

    for (size_t i = 0; i < GCM_TAG; ++i)
        different |= (uint8_t)(expected[i] ^ tag[i]);

    if (different)
        return false;

    count_over(key, nonce, data, size);

    return true;
}
