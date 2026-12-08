#include "includes.hpp"

static constexpr int LIMBS = 9;
static constexpr size_t LIMB_BYTES = LIMBS * 8;
static constexpr size_t DIGEST_BLOCKS = 4;
static constexpr size_t SEED_BUFFER = 1 + P521_INPUT_MAX + P521_INPUT_MAX + P521_BYTES;
static constexpr int SIGN_ATTEMPTS = 8;
static constexpr int MESSAGE_SHIFT = (int)(P521_BYTES * 8) - 521;
static constexpr uint8_t KEY_DOMAIN = 0x01;
static constexpr uint8_t NONCE_DOMAIN = 0x02;

using bn = uint64_t[LIMBS];
using bn2 = uint64_t[LIMBS * 2];

struct ec_point_t
{
    bn x;
    bn y;
    bn z;
};

static const bn CURVE_P = {
    0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull,
    0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull,
    0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0x00000000000001FFull
};

static const bn CURVE_N = {
    0xBB6FB71E91386409ull, 0x3BB5C9B8899C47AEull, 0x7FCC0148F709A5D0ull,
    0x51868783BF2F966Bull, 0xFFFFFFFFFFFFFFFAull, 0xFFFFFFFFFFFFFFFFull,
    0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0x00000000000001FFull
};

static const bn CURVE_B = {
    0xEF451FD46B503F00ull, 0x3573DF883D2C34F1ull, 0x1652C0BD3BB1BF07ull,
    0x56193951EC7E937Bull, 0xB8B489918EF109E1ull, 0xA2DA725B99B315F3ull,
    0x929A21A0B68540EEull, 0x953EB9618E1C9A1Full, 0x0000000000000051ull
};

static const bn BASE_X = {
    0xF97E7E31C2E5BD66ull, 0x3348B3C1856A429Bull, 0xFE1DC127A2FFA8DEull,
    0xA14B5E77EFE75928ull, 0xF828AF606B4D3DBAull, 0x9C648139053FB521ull,
    0x9E3ECB662395B442ull, 0x858E06B70404E9CDull, 0x00000000000000C6ull
};

static const bn BASE_Y = {
    0x88BE94769FD16650ull, 0x353C7086A272C240ull, 0xC550B9013FAD0761ull,
    0x97EE72995EF42640ull, 0x17AFBD17273E662Cull, 0x98F54449579B4468ull,
    0x5C8A5FB42C7D1BD9ull, 0x39296A789A3BC004ull, 0x0000000000000118ull
};

static void bn_zero(bn r)
{
    memset(r, 0, sizeof(bn));
}

static void bn_copy(bn r, const bn a)
{
    memcpy(r, a, sizeof(bn));
}

static void bn_set(bn r, uint64_t value)
{
    bn_zero(r);
    r[0] = value;
}

static bool bn_is_zero(const bn a)
{
    uint64_t any = 0;

    for (int i = 0; i < LIMBS; ++i)
        any |= a[i];

    return !any;
}

static int bn_cmp(const bn a, const bn b)
{
    for (int i = LIMBS - 1; i >= 0; --i)
        if (a[i] != b[i])
            return a[i] > b[i] ? 1 : -1;

    return 0;
}

static bool bn_bit(const bn a, int bit)
{
    return (a[bit / 64] >> (bit % 64)) & 1;
}

static uint64_t bn_add(bn r, const bn a, const bn b)
{
    uint64_t carry = 0;

    for (int i = 0; i < LIMBS; ++i)
    {
        const uint64_t sum = a[i] + b[i];
        const uint64_t total = sum + carry;

        carry = (sum < a[i] || total < sum) ? 1 : 0;
        r[i] = total;
    }

    return carry;
}

static uint64_t bn_sub(bn r, const bn a, const bn b)
{
    uint64_t borrow = 0;

    for (int i = 0; i < LIMBS; ++i)
    {
        const uint64_t diff = a[i] - b[i];
        const uint64_t total = diff - borrow;

        borrow = (a[i] < b[i] || diff < borrow) ? 1 : 0;
        r[i] = total;
    }

    return borrow;
}

static void bn_shl1(bn a)
{
    uint64_t carry = 0;

    for (int i = 0; i < LIMBS; ++i)
    {
        const uint64_t next = a[i] >> 63;

        a[i] = (a[i] << 1) | carry;
        carry = next;
    }
}

static void bn_shr(bn a, int bits)
{
    for (int i = 0; i < LIMBS; ++i)
    {
        const uint64_t high = i + 1 < LIMBS ? a[i + 1] << (64 - bits) : 0;

        a[i] = (a[i] >> bits) | high;
    }
}

static void bn_mul(bn2 r, const bn a, const bn b)
{
    memset(r, 0, sizeof(bn2));

    for (int i = 0; i < LIMBS; ++i)
    {
        uint64_t carry = 0;

        for (int j = 0; j < LIMBS; ++j)
        {
            const __uint128_t current = (__uint128_t)a[i] * b[j] + r[i + j] + carry;

            r[i + j] = (uint64_t)current;
            carry = (uint64_t)(current >> 64);
        }

        r[i + LIMBS] += carry;
    }
}

static void bn_from_bytes(bn r, const uint8_t* bytes, size_t size)
{
    bn_zero(r);

    if (size > LIMB_BYTES)
    {
        bytes += size - LIMB_BYTES;
        size = LIMB_BYTES;
    }

    for (size_t i = 0; i < size; ++i)
    {
        const size_t position = size - 1 - i;

        r[position / 8] |= (uint64_t)bytes[i] << (8 * (position % 8));
    }
}

static void bn_to_bytes(uint8_t* bytes, size_t size, const bn a)
{
    for (size_t i = 0; i < size; ++i)
    {
        const size_t position = size - 1 - i;

        bytes[i] = position / 8 < (size_t)LIMBS ? (uint8_t)(a[position / 8] >> (8 * (position % 8))) : (uint8_t)0;
    }
}

static void fp_reduce_once(bn a)
{
    if (bn_cmp(a, CURVE_P) >= 0)
    {
        bn t;

        bn_sub(t, a, CURVE_P);
        bn_copy(a, t);
    }
}

static void fp_reduce_product(bn r, const bn2 t)
{
    bn low;
    bn high;

    for (int i = 0; i < LIMBS; ++i)
        low[i] = t[i];

    low[8] &= 0x1FFull;

    for (int i = 0; i < LIMBS; ++i)
        high[i] = (t[i + 8] >> 9) | (i + 9 < LIMBS * 2 ? t[i + 9] << 55 : 0);

    bn_add(r, low, high);

    fp_reduce_once(r);
    fp_reduce_once(r);
}

static void fp_mul(bn r, const bn a, const bn b)
{
    bn2 t;

    bn_mul(t, a, b);
    fp_reduce_product(r, t);
}

static void fp_add(bn r, const bn a, const bn b)
{
    bn_add(r, a, b);

    fp_reduce_once(r);
    fp_reduce_once(r);
}

static void fp_sub(bn r, const bn a, const bn b)
{
    if (bn_cmp(a, b) >= 0)
    {
        bn_sub(r, a, b);
        return;
    }

    bn t;

    bn_sub(t, b, a);
    bn_sub(r, CURVE_P, t);
}

static void fp_pow(bn r, const bn a, const bn e)
{
    bn base;
    bn acc;

    bn_copy(base, a);
    bn_set(acc, 1);

    for (int bit = 0; bit < LIMBS * 64; ++bit)
    {
        if (bn_bit(e, bit))
            fp_mul(acc, acc, base);

        fp_mul(base, base, base);
    }

    bn_copy(r, acc);
}

static void fp_inv(bn r, const bn a)
{
    bn two;
    bn exponent;

    bn_set(two, 2);
    bn_sub(exponent, CURVE_P, two);
    fp_pow(r, a, exponent);
}

static void sc_reduce_product(bn r, const bn2 t)
{
    bn remainder;

    bn_zero(remainder);

    for (int bit = LIMBS * 128 - 1; bit >= 0; --bit)
    {
        bn_shl1(remainder);

        remainder[0] |= (t[bit / 64] >> (bit % 64)) & 1;

        if (bn_cmp(remainder, CURVE_N) >= 0)
        {
            bn reduced;

            bn_sub(reduced, remainder, CURVE_N);
            bn_copy(remainder, reduced);
        }
    }

    bn_copy(r, remainder);
}

static void sc_reduce(bn r, const bn a)
{
    bn2 t;

    memset(t, 0, sizeof(t));
    memcpy(t, a, sizeof(bn));

    sc_reduce_product(r, t);
}

static void sc_mul(bn r, const bn a, const bn b)
{
    bn2 t;

    bn_mul(t, a, b);
    sc_reduce_product(r, t);
}

static void sc_add(bn r, const bn a, const bn b)
{
    bn sum;

    bn_add(sum, a, b);

    if (bn_cmp(sum, CURVE_N) >= 0)
    {
        bn reduced;

        bn_sub(reduced, sum, CURVE_N);
        bn_copy(r, reduced);
    }
    else
    {
        bn_copy(r, sum);
    }
}

static void sc_pow(bn r, const bn a, const bn e)
{
    bn base;
    bn acc;

    bn_copy(base, a);
    bn_set(acc, 1);

    for (int bit = 0; bit < LIMBS * 64; ++bit)
    {
        if (bn_bit(e, bit))
            sc_mul(acc, acc, base);

        sc_mul(base, base, base);
    }

    bn_copy(r, acc);
}

static void sc_inv(bn r, const bn a)
{
    bn two;
    bn exponent;

    bn_set(two, 2);
    bn_sub(exponent, CURVE_N, two);
    sc_pow(r, a, exponent);
}

static void ec_set_infinity(ec_point_t* p)
{
    bn_set(p->x, 1);
    bn_set(p->y, 1);
    bn_zero(p->z);
}

static void ec_double(ec_point_t* r, const ec_point_t* p)
{
    if (bn_is_zero(p->z))
    {
        *r = *p;
        return;
    }

    bn delta, gamma, beta, alpha, t0, t1, t2;

    fp_mul(delta, p->z, p->z);
    fp_mul(gamma, p->y, p->y);
    fp_mul(beta, p->x, gamma);

    fp_sub(t0, p->x, delta);
    fp_add(t1, p->x, delta);
    fp_mul(t2, t0, t1);
    fp_add(alpha, t2, t2);
    fp_add(alpha, alpha, t2);

    fp_mul(t0, alpha, alpha);
    fp_add(t1, beta, beta);
    fp_add(t1, t1, t1);
    fp_add(t2, t1, t1);
    fp_sub(r->x, t0, t2);

    fp_add(t0, p->y, p->z);
    fp_mul(t0, t0, t0);
    fp_sub(t0, t0, gamma);
    fp_sub(r->z, t0, delta);

    fp_sub(t0, t1, r->x);
    fp_mul(t0, alpha, t0);
    fp_mul(t1, gamma, gamma);
    fp_add(t2, t1, t1);
    fp_add(t2, t2, t2);
    fp_add(t2, t2, t2);
    fp_sub(r->y, t0, t2);
}

static void ec_add_affine(ec_point_t* r, const ec_point_t* p, const bn qx, const bn qy)
{
    if (bn_is_zero(p->z))
    {
        bn_copy(r->x, qx);
        bn_copy(r->y, qy);
        bn_set(r->z, 1);
        return;
    }

    bn z2, z3, u2, s2, h, i, j, rr, v, t0, t1;

    fp_mul(z2, p->z, p->z);
    fp_mul(z3, z2, p->z);
    fp_mul(u2, qx, z2);
    fp_mul(s2, qy, z3);

    fp_sub(h, u2, p->x);
    fp_sub(rr, s2, p->y);

    if (bn_is_zero(h))
    {
        if (bn_is_zero(rr))
            ec_double(r, p);
        else
            ec_set_infinity(r);

        return;
    }

    fp_add(t0, h, h);
    fp_mul(i, t0, t0);
    fp_mul(j, h, i);

    fp_add(t0, rr, rr);
    fp_mul(v, p->x, i);

    fp_mul(t1, t0, t0);
    fp_sub(t1, t1, j);
    fp_add(rr, v, v);
    fp_sub(r->x, t1, rr);

    fp_sub(t1, v, r->x);
    fp_mul(t1, t0, t1);
    fp_mul(rr, p->y, j);
    fp_add(rr, rr, rr);
    fp_sub(r->y, t1, rr);

    fp_add(t1, p->z, h);
    fp_mul(t1, t1, t1);
    fp_sub(t1, t1, z2);
    fp_mul(t0, h, h);
    fp_sub(r->z, t1, t0);
}

static void ec_mul_base(bn out_x, bn out_y, const bn k)
{
    ec_point_t acc;

    ec_set_infinity(&acc);

    for (int bit = 520; bit >= 0; --bit)
    {
        ec_point_t next;

        ec_double(&next, &acc);
        acc = next;

        if (bn_bit(k, bit))
        {
            ec_add_affine(&next, &acc, BASE_X, BASE_Y);
            acc = next;
        }
    }

    if (bn_is_zero(acc.z))
    {
        bn_zero(out_x);
        bn_zero(out_y);
        return;
    }

    bn z_inv, z2, z3;

    fp_inv(z_inv, acc.z);
    fp_mul(z2, z_inv, z_inv);
    fp_mul(z3, z2, z_inv);

    fp_mul(out_x, acc.x, z2);
    fp_mul(out_y, acc.y, z3);
}

static void scalar_from_seed(bn out, const uint8_t* seed, size_t size, uint8_t domain)
{
    uint8_t wide[DIGEST_BLOCKS * SHA1_SIZE];

    for (size_t block = 0; block < DIGEST_BLOCKS; ++block)
    {
        uint8_t buffer[2 + SEED_BUFFER];

        buffer[0] = domain;
        buffer[1] = (uint8_t)block;
        memcpy(buffer + 2, seed, size);

        sha1(buffer, 2 + size, wide + block * SHA1_SIZE);
    }

    bn value;
    bn reduced;

    bn_from_bytes(value, wide + sizeof(wide) - LIMB_BYTES, LIMB_BYTES);
    sc_reduce(reduced, value);

    if (bn_is_zero(reduced))
        reduced[0] = 1;

    bn_copy(out, reduced);
}

static void message_to_scalar(bn out, const uint8_t* message, size_t size)
{
    if (size < P521_BYTES)
    {
        bn_from_bytes(out, message, size);
        return;
    }

    bn_from_bytes(out, message, P521_BYTES);
    bn_shr(out, MESSAGE_SHIFT);
}

bool p521_key_from_seed(const uint8_t* seed, size_t seed_size, uint8_t private_key[P521_BYTES], uint8_t public_key[P521_PUBLIC_BYTES])
{
    if (!seed || !seed_size || seed_size > P521_SEED_MAX || !private_key || !public_key)
        return false;

    bn d;
    bn qx;
    bn qy;

    scalar_from_seed(d, seed, seed_size, KEY_DOMAIN);
    ec_mul_base(qx, qy, d);

    if (bn_is_zero(qx) && bn_is_zero(qy))
        return false;

    bn_to_bytes(private_key, P521_BYTES, d);

    public_key[0] = 0x04;
    bn_to_bytes(public_key + 1, P521_BYTES, qx);
    bn_to_bytes(public_key + 1 + P521_BYTES, P521_BYTES, qy);

    return true;
}

bool p521_sign(const uint8_t private_key[P521_BYTES], const uint8_t* message, size_t message_size, const uint8_t* nonce, size_t nonce_size, uint8_t* signature,
    size_t capacity, size_t* signature_size)
{
    if (!private_key || !message || !message_size || message_size > P521_INPUT_MAX || (!nonce && nonce_size) || nonce_size > P521_INPUT_MAX || !signature || !signature_size)
        return false;

    bn d;

    bn_from_bytes(d, private_key, P521_BYTES);

    if (bn_is_zero(d) || bn_cmp(d, CURVE_N) >= 0)
        return false;

    bn e;
    bn e_reduced;

    message_to_scalar(e, message, message_size);
    sc_reduce(e_reduced, e);

    for (int attempt = 0; attempt < SIGN_ATTEMPTS; ++attempt)
    {
        uint8_t seed[SEED_BUFFER];
        size_t used = 0;

        seed[used++] = (uint8_t)attempt;

        if (nonce_size)
            memcpy(seed + used, nonce, nonce_size);

        used += nonce_size;

        memcpy(seed + used, message, message_size);
        used += message_size;

        memcpy(seed + used, private_key, P521_BYTES);
        used += P521_BYTES;

        bn k;

        scalar_from_seed(k, seed, used, (uint8_t)(NONCE_DOMAIN + attempt));

        if (bn_is_zero(k))
            continue;

        bn rx;
        bn ry;
        bn r;

        ec_mul_base(rx, ry, k);
        sc_reduce(r, rx);

        if (bn_is_zero(r))
            continue;

        bn k_inv;
        bn dr;
        bn sum;
        bn s;

        sc_inv(k_inv, k);
        sc_mul(dr, d, r);
        sc_add(sum, e_reduced, dr);
        sc_mul(s, k_inv, sum);

        if (bn_is_zero(s))
            continue;

        uint8_t r_bytes[P521_BYTES];
        uint8_t s_bytes[P521_BYTES];
        uint8_t body[P521_SIGNATURE_MAX];

        bn_to_bytes(r_bytes, sizeof(r_bytes), r);
        bn_to_bytes(s_bytes, sizeof(s_bytes), s);

        const size_t r_size = der_integer(body, sizeof(body), r_bytes, sizeof(r_bytes));
        const size_t s_size = r_size ? der_integer(body + r_size, sizeof(body) - r_size, s_bytes, sizeof(s_bytes)) : 0;
        const size_t total = s_size ? der_sequence(signature, capacity, body, r_size + s_size) : 0;

        if (!total)
            return false;

        *signature_size = total;
        return true;
    }

    return false;
}

bool p521_public_der(const uint8_t public_key[P521_PUBLIC_BYTES], uint8_t* out, size_t capacity, size_t* size)
{
    static const uint8_t prefix[] = { 0x03, 0x02, 0x07, 0x00, 0x02, 0x01, (uint8_t)P521_BYTES };

    if (!public_key || !out || !size || public_key[0] != 0x04)
        return false;

    uint8_t body[P521_PUBLIC_DER_MAX];
    size_t body_size = sizeof(prefix);

    memcpy(body, prefix, sizeof(prefix));

    for (size_t coordinate = 0; coordinate < 2; ++coordinate)
    {
        const size_t written = der_integer(body + body_size, sizeof(body) - body_size, public_key + 1 + coordinate * P521_BYTES, P521_BYTES);

        if (!written)
            return false;

        body_size += written;
    }

    const size_t total = der_sequence(out, capacity, body, body_size);

    if (!total)
        return false;

    *size = total;
    return true;
}

bool p521_self_test()
{
    bn lhs, x3, three, tmp, rhs;

    fp_mul(lhs, BASE_Y, BASE_Y);
    fp_mul(x3, BASE_X, BASE_X);
    fp_mul(x3, x3, BASE_X);

    bn_set(three, 3);
    fp_mul(tmp, three, BASE_X);

    fp_sub(rhs, x3, tmp);
    fp_add(rhs, rhs, CURVE_B);

    if (bn_cmp(lhs, rhs))
        return false;

    bn one, n_minus_one, qx, qy, expected_y;

    bn_set(one, 1);
    bn_sub(n_minus_one, CURVE_N, one);

    ec_mul_base(qx, qy, n_minus_one);
    fp_sub(expected_y, CURVE_P, BASE_Y);

    return !bn_cmp(qx, BASE_X) && !bn_cmp(qy, expected_y);
}

bool crypto_self_test()
{
    return sha1_self_test() && sha512_self_test() && p521_self_test();
}
