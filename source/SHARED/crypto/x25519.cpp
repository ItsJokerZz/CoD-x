#include "includes.hpp"

using wide_t = unsigned __int128;

static constexpr int LIMBS = 5;
static constexpr int LIMB_BITS = 51;
static constexpr uint64_t LIMB_MASK = (1ull << LIMB_BITS) - 1;
static constexpr uint64_t FOLD = 19;
static constexpr uint64_t CURVE_A24 = 121665;
static constexpr uint64_t TWICE_P0 = 0xFFFFFFFFFFFDAull;
static constexpr uint64_t TWICE_P = 0xFFFFFFFFFFFFEull;

struct field_t
{
    uint64_t v[LIMBS];
};

static uint64_t load64(const uint8_t* bytes)
{
    uint64_t value;

    memcpy(&value, bytes, sizeof(value));

    return value;
}

static void field_load(field_t* out, const uint8_t bytes[X25519_SIZE])
{
    out->v[0] = load64(bytes) & LIMB_MASK;
    out->v[1] = (load64(bytes + 6) >> 3) & LIMB_MASK;
    out->v[2] = (load64(bytes + 12) >> 6) & LIMB_MASK;
    out->v[3] = (load64(bytes + 19) >> 1) & LIMB_MASK;
    out->v[4] = (load64(bytes + 24) >> 12) & LIMB_MASK;
}

static void field_carry(field_t* a)
{
    uint64_t carry = 0;

    for (uint64_t& limb : a->v)
    {
        limb += carry;
        carry = limb >> LIMB_BITS;
        limb &= LIMB_MASK;
    }

    a->v[0] += carry * FOLD;
}

static void field_store(uint8_t out[X25519_SIZE], const field_t& a)
{
    field_t t = a;

    field_carry(&t);
    field_carry(&t);

    uint64_t extra = (t.v[0] + FOLD) >> LIMB_BITS;

    for (int i = 1; i < LIMBS; ++i)
        extra = (t.v[i] + extra) >> LIMB_BITS;

    t.v[0] += extra * FOLD;

    uint64_t carry = 0;

    for (uint64_t& limb : t.v)
    {
        limb += carry;
        carry = limb >> LIMB_BITS;
        limb &= LIMB_MASK;
    }

    const uint64_t words[4] = {
        t.v[0] | (t.v[1] << 51),
        (t.v[1] >> 13) | (t.v[2] << 38),
        (t.v[2] >> 26) | (t.v[3] << 25),
        (t.v[3] >> 39) | (t.v[4] << 12),
    };

    memcpy(out, words, sizeof(words));
}

static field_t field_add(const field_t& a, const field_t& b)
{
    field_t out;

    for (int i = 0; i < LIMBS; ++i)
        out.v[i] = a.v[i] + b.v[i];

    return out;
}

static field_t field_sub(const field_t& a, const field_t& b)
{
    field_t out;

    for (int i = 0; i < LIMBS; ++i)
        out.v[i] = a.v[i] + (i ? TWICE_P : TWICE_P0) - b.v[i];

    field_carry(&out);

    return out;
}

static field_t field_reduce(wide_t t[LIMBS])
{
    field_t out;
    wide_t carry = 0;

    for (int i = 0; i < LIMBS; ++i)
    {
        t[i] += carry;
        out.v[i] = (uint64_t)t[i] & LIMB_MASK;
        carry = t[i] >> LIMB_BITS;
    }

    const wide_t low = (wide_t)out.v[0] + carry * FOLD;

    out.v[0] = (uint64_t)low & LIMB_MASK;
    out.v[1] += (uint64_t)(low >> LIMB_BITS);

    return out;
}

static field_t field_mul(const field_t& a, const field_t& b)
{
    wide_t t[LIMBS] = {};

    for (int i = 0; i < LIMBS; ++i)
        for (int j = 0; j < LIMBS; ++j)
            t[(i + j) % LIMBS] += (wide_t)a.v[i] * (i + j >= LIMBS ? b.v[j] * FOLD : b.v[j]);

    return field_reduce(t);
}

static field_t field_scale(const field_t& a, uint64_t by)
{
    wide_t t[LIMBS];

    for (int i = 0; i < LIMBS; ++i)
        t[i] = (wide_t)a.v[i] * by;

    return field_reduce(t);
}

static field_t field_square_times(field_t a, int times)
{
    while (times-- > 0)
        a = field_mul(a, a);

    return a;
}

static field_t field_invert(const field_t& z)
{
    const field_t z2 = field_square_times(z, 1);
    const field_t z9 = field_mul(field_square_times(z2, 2), z);
    const field_t z11 = field_mul(z9, z2);
    const field_t b5 = field_mul(field_square_times(z11, 1), z9);
    const field_t b10 = field_mul(field_square_times(b5, 5), b5);
    const field_t b20 = field_mul(field_square_times(b10, 10), b10);
    const field_t b40 = field_mul(field_square_times(b20, 20), b20);
    const field_t b50 = field_mul(field_square_times(b40, 10), b10);
    const field_t b100 = field_mul(field_square_times(b50, 50), b50);
    const field_t b200 = field_mul(field_square_times(b100, 100), b100);
    const field_t b250 = field_mul(field_square_times(b200, 50), b50);

    return field_mul(field_square_times(b250, 5), z11);
}

static void field_swap(field_t* a, field_t* b, uint64_t swap)
{
    const uint64_t mask = 0 - swap;

    for (int i = 0; i < LIMBS; ++i)
    {
        const uint64_t change = mask & (a->v[i] ^ b->v[i]);

        a->v[i] ^= change;
        b->v[i] ^= change;
    }
}

void x25519(uint8_t out[X25519_SIZE], const uint8_t scalar[X25519_SIZE], const uint8_t point[X25519_SIZE])
{
    uint8_t key[X25519_SIZE];
    field_t x1;

    memcpy(key, scalar, sizeof(key));
    key[0] &= 248;
    key[31] = (uint8_t)((key[31] & 127) | 64);
    field_load(&x1, point);

    field_t x2 = { { 1, 0, 0, 0, 0 } };
    field_t z2 = {};
    field_t x3 = x1;
    field_t z3 = { { 1, 0, 0, 0, 0 } };
    uint64_t swap = 0;

    for (int bit = 254; bit >= 0; --bit)
    {
        const uint64_t now = (key[bit / 8] >> (bit % 8)) & 1;

        field_swap(&x2, &x3, swap ^ now);
        field_swap(&z2, &z3, swap ^ now);
        swap = now;

        const field_t a = field_add(x2, z2);
        const field_t b = field_sub(x2, z2);
        const field_t aa = field_mul(a, a);
        const field_t bb = field_mul(b, b);
        const field_t e = field_sub(aa, bb);
        const field_t da = field_mul(field_sub(x3, z3), a);
        const field_t cb = field_mul(field_add(x3, z3), b);
        const field_t sum = field_add(da, cb);
        const field_t difference = field_sub(da, cb);

        x3 = field_mul(sum, sum);
        z3 = field_mul(x1, field_mul(difference, difference));
        x2 = field_mul(aa, bb);
        z2 = field_mul(e, field_add(aa, field_scale(e, CURVE_A24)));
    }

    field_swap(&x2, &x3, swap);
    field_swap(&z2, &z3, swap);
    field_store(out, field_mul(x2, field_invert(z2)));
    secure_zero(key, sizeof(key));
}

void x25519_public(uint8_t out[X25519_SIZE], const uint8_t scalar[X25519_SIZE])
{
    static constexpr uint8_t BASE[X25519_SIZE] = { 9 };

    x25519(out, scalar, BASE);
}
