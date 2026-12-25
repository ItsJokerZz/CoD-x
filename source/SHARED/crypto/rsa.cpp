#include "includes.hpp"

static constexpr int WORDS_MAX = (int)(RSA_BYTES_MAX / sizeof(uint32_t));
static constexpr size_t PADDING_MIN = 11;
static constexpr size_t EXPONENT_DIGITS_MAX = 16;

struct number_t
{
    uint32_t words[WORDS_MAX];
};

static bool read_hex(const char* text, uint8_t* out, size_t capacity, size_t* size)
{
    while (*text == '0')
        ++text;

    const size_t digits = strlen(text);
    const size_t bytes = (digits + 1) / 2;

    if (!digits || bytes > capacity)
        return false;

    memset(out, 0, bytes);

    for (size_t i = 0; i < digits; ++i)
    {
        const int digit = hex_digit(text[digits - 1 - i]);

        if (digit < 0)
            return false;

        out[bytes - 1 - i / 2] |= (uint8_t)(digit << (i % 2 * 4));
    }

    *size = bytes;

    return true;
}

static void from_bytes(const uint8_t* bytes, size_t size, number_t* out)
{
    memset(out, 0, sizeof(*out));

    for (size_t i = 0; i < size; ++i)
        out->words[i / 4] |= (uint32_t)bytes[size - 1 - i] << (i % 4 * 8);
}

static void to_bytes(const number_t& number, uint8_t* out, size_t size)
{
    for (size_t i = 0; i < size; ++i)
        out[size - 1 - i] = (uint8_t)(number.words[i / 4] >> (i % 4 * 8));
}

static bool below(const number_t& a, const number_t& b, int words)
{
    for (int i = words - 1; i >= 0; --i)
        if (a.words[i] != b.words[i])
            return a.words[i] < b.words[i];

    return false;
}

static void add_mod(number_t* a, const number_t& b, const number_t& modulus, int words)
{
    uint64_t carry = 0;

    for (int i = 0; i < words; ++i)
    {
        carry += (uint64_t)a->words[i] + b.words[i];
        a->words[i] = (uint32_t)carry;
        carry >>= 32;
    }

    if (!carry && below(*a, modulus, words))
        return;

    int64_t borrow = 0;

    for (int i = 0; i < words; ++i)
    {
        borrow += (int64_t)a->words[i] - modulus.words[i];
        a->words[i] = (uint32_t)borrow;
        borrow >>= 32;
    }
}

static void multiply_mod(number_t* a, const number_t& b, const number_t& modulus, int words)
{
    number_t out = {};

    for (int bit = words * 32 - 1; bit >= 0; --bit)
    {
        const number_t twice = out;

        add_mod(&out, twice, modulus, words);

        if (b.words[bit / 32] >> (bit % 32) & 1)
            add_mod(&out, *a, modulus, words);
    }

    *a = out;
}

bool rsa_encrypt(const char* modulus, const char* exponent, const void* plain, size_t size, uint8_t* out, size_t capacity, size_t* out_size)
{
    uint8_t block[RSA_BYTES_MAX];
    size_t bytes = 0;
    number_t n;
    number_t base;

    if (strlen(exponent) > EXPONENT_DIGITS_MAX || !read_hex(modulus, block, sizeof(block), &bytes) || bytes > capacity || size + PADDING_MIN > bytes)
        return false;

    from_bytes(block, bytes, &n);

    const uint64_t power = strtoull(exponent, nullptr, 16);
    const size_t padding = bytes - size - 3;

    if (!power || !(n.words[0] & 1) || !random_bytes(block, bytes))
        return false;

    block[0] = 0;
    block[1] = 2;

    for (size_t i = 0; i < padding; ++i)
        while (!block[2 + i])
            if (!random_bytes(&block[2 + i], 1))
                return false;

    block[2 + padding] = 0;
    memcpy(block + 3 + padding, plain, size);
    from_bytes(block, bytes, &base);

    const int words = (int)((bytes + 3) / 4);
    number_t value = base;

    for (int bit = 62 - __builtin_clzll(power); bit >= 0; --bit)
    {
        const number_t same = value;

        multiply_mod(&value, same, n, words);

        if (power >> bit & 1)
            multiply_mod(&value, base, n, words);
    }

    to_bytes(value, out, bytes);
    *out_size = bytes;
    secure_zero(block, sizeof(block));
    secure_zero(&base, sizeof(base));

    return true;
}
