#include "includes.hpp"

static constexpr int LIMBS = 6;
static constexpr int LIMB_BITS = 64;
static constexpr uint8_t POINT_FULL = 0x04;
static constexpr uint8_t DER_INTEGER = 0x02;
static constexpr uint8_t DER_SEQUENCE = 0x30;

struct number_t
{
    uint64_t v[LIMBS];
};

struct curve_t
{
    int      size;
    number_t p;
    number_t n;
    number_t b;
    number_t x;
    number_t y;
};

struct field_t
{
    int      size;
    number_t m;
    number_t one;
    number_t square;
    uint64_t inverse;
};

struct point_t
{
    number_t x;
    number_t y;
    number_t z;
};

static constexpr curve_t CURVES[] = {
    {
        4,
        { 0xFFFFFFFFFFFFFFFFull, 0x00000000FFFFFFFFull, 0x0000000000000000ull, 0xFFFFFFFF00000001ull },
        { 0xF3B9CAC2FC632551ull, 0xBCE6FAADA7179E84ull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFF00000000ull },
        { 0x3BCE3C3E27D2604Bull, 0x651D06B0CC53B0F6ull, 0xB3EBBD55769886BCull, 0x5AC635D8AA3A93E7ull },
        { 0xF4A13945D898C296ull, 0x77037D812DEB33A0ull, 0xF8BCE6E563A440F2ull, 0x6B17D1F2E12C4247ull },
        { 0xCBB6406837BF51F5ull, 0x2BCE33576B315ECEull, 0x8EE7EB4A7C0F9E16ull, 0x4FE342E2FE1A7F9Bull }
    },
    {
        6,
        { 0x00000000FFFFFFFFull, 0xFFFFFFFF00000000ull, 0xFFFFFFFFFFFFFFFEull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull },
        { 0xECEC196ACCC52973ull, 0x581A0DB248B0A77Aull, 0xC7634D81F4372DDFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull, 0xFFFFFFFFFFFFFFFFull },
        { 0x2A85C8EDD3EC2AEFull, 0xC656398D8A2ED19Dull, 0x0314088F5013875Aull, 0x181D9C6EFE814112ull, 0x988E056BE3F82D19ull, 0xB3312FA7E23EE7E4ull },
        { 0x3A545E3872760AB7ull, 0x5502F25DBF55296Cull, 0x59F741E082542A38ull, 0x6E1D3B628BA79B98ull, 0x8EB1C71EF320AD74ull, 0xAA87CA22BE8B0537ull },
        { 0x7A431D7C90EA0E5Full, 0x0A60B1CE1D7E819Dull, 0xE9DA3113B5F0B8C0ull, 0xF8F41DBD289A147Cull, 0x5D9E98BF9292DC29ull, 0x3617DE4A96262C6Full }
    },
};

static bool is_zero(const number_t& a, int size)
{
    uint64_t any = 0;

    for (int i = 0; i < size; ++i)
        any |= a.v[i];

    return !any;
}

static int compare(const number_t& a, const number_t& b, int size)
{
    for (int i = size - 1; i >= 0; --i)
        if (a.v[i] != b.v[i])
            return a.v[i] < b.v[i] ? -1 : 1;

    return 0;
}

static uint64_t add_raw(number_t* out, const number_t& a, const number_t& b, int size)
{
    unsigned __int128 carry = 0;

    for (int i = 0; i < size; ++i)
    {
        carry += (unsigned __int128)a.v[i] + b.v[i];
        out->v[i] = (uint64_t)carry;
        carry >>= LIMB_BITS;
    }

    return (uint64_t)carry;
}

static uint64_t subtract_raw(number_t* out, const number_t& a, const number_t& b, int size)
{
    uint64_t borrow = 0;

    for (int i = 0; i < size; ++i)
    {
        const unsigned __int128 value = (unsigned __int128)a.v[i] - b.v[i] - borrow;

        out->v[i] = (uint64_t)value;
        borrow = (uint64_t)(value >> LIMB_BITS) & 1;
    }

    return borrow;
}

static number_t add(const field_t& f, const number_t& a, const number_t& b)
{
    number_t out = {};

    if (add_raw(&out, a, b, f.size) || compare(out, f.m, f.size) >= 0)
        subtract_raw(&out, out, f.m, f.size);

    return out;
}

static number_t subtract(const field_t& f, const number_t& a, const number_t& b)
{
    number_t out = {};

    if (subtract_raw(&out, a, b, f.size))
        add_raw(&out, out, f.m, f.size);

    return out;
}

static number_t multiply(const field_t& f, const number_t& a, const number_t& b)
{
    uint64_t t[LIMBS + 2] = {};

    for (int i = 0; i < f.size; ++i)
    {
        unsigned __int128 carry = 0;

        for (int j = 0; j < f.size; ++j)
        {
            carry += (unsigned __int128)a.v[j] * b.v[i] + t[j];
            t[j] = (uint64_t)carry;
            carry >>= LIMB_BITS;
        }

        carry += t[f.size];
        t[f.size] = (uint64_t)carry;
        t[f.size + 1] = (uint64_t)(carry >> LIMB_BITS);

        const uint64_t factor = t[0] * f.inverse;

        carry = ((unsigned __int128)factor * f.m.v[0] + t[0]) >> LIMB_BITS;

        for (int j = 1; j < f.size; ++j)
        {
            carry += (unsigned __int128)factor * f.m.v[j] + t[j];
            t[j - 1] = (uint64_t)carry;
            carry >>= LIMB_BITS;
        }

        carry += t[f.size];
        t[f.size - 1] = (uint64_t)carry;
        t[f.size] = t[f.size + 1] + (uint64_t)(carry >> LIMB_BITS);
    }

    number_t out = {};

    memcpy(out.v, t, (size_t)f.size * sizeof(uint64_t));

    if (t[f.size] || compare(out, f.m, f.size) >= 0)
        subtract_raw(&out, out, f.m, f.size);

    return out;
}

static field_t make_field(const number_t& modulus, int size)
{
    field_t f = {};
    uint64_t inverse = 1;

    f.size = size;
    f.m = modulus;

    for (int i = 0; i < 6; ++i)
        inverse *= 2 - modulus.v[0] * inverse;

    f.inverse = 0 - inverse;

    number_t value = {};

    value.v[0] = 1;

    for (int i = 0; i < size * LIMB_BITS; ++i)
        value = add(f, value, value);

    f.one = value;

    for (int i = 0; i < size * LIMB_BITS; ++i)
        value = add(f, value, value);

    f.square = value;

    return f;
}

static number_t enter(const field_t& f, const number_t& a)
{
    return multiply(f, a, f.square);
}

static number_t leave(const field_t& f, const number_t& a)
{
    number_t one = {};

    one.v[0] = 1;

    return multiply(f, a, one);
}

static bool bit_at(const number_t& a, int bit)
{
    return (a.v[bit / LIMB_BITS] >> (bit % LIMB_BITS)) & 1;
}

static number_t invert(const field_t& f, const number_t& a)
{
    number_t two = {};
    number_t power = {};
    number_t out = f.one;

    two.v[0] = 2;
    subtract_raw(&power, f.m, two, f.size);

    for (int bit = f.size * LIMB_BITS - 1; bit >= 0; --bit)
    {
        out = multiply(f, out, out);

        if (bit_at(power, bit))
            out = multiply(f, out, a);
    }

    return out;
}

static point_t twice(const field_t& f, const point_t& a)
{
    if (is_zero(a.z, f.size))
        return a;

    const number_t delta = multiply(f, a.z, a.z);
    const number_t gamma = multiply(f, a.y, a.y);
    const number_t beta = multiply(f, a.x, gamma);
    const number_t part = multiply(f, subtract(f, a.x, delta), add(f, a.x, delta));
    const number_t alpha = add(f, add(f, part, part), part);
    const number_t beta2 = add(f, beta, beta);
    const number_t beta4 = add(f, beta2, beta2);
    const number_t gamma2 = add(f, gamma, gamma);
    const number_t square = multiply(f, gamma2, gamma2);
    const number_t both = add(f, a.y, a.z);
    point_t out;

    out.x = subtract(f, multiply(f, alpha, alpha), add(f, beta4, beta4));
    out.z = subtract(f, subtract(f, multiply(f, both, both), gamma), delta);
    out.y = subtract(f, multiply(f, alpha, subtract(f, beta4, out.x)), add(f, square, square));

    return out;
}

static point_t join(const field_t& f, const point_t& a, const point_t& b)
{
    if (is_zero(a.z, f.size))
        return b;

    if (is_zero(b.z, f.size))
        return a;

    const number_t az = multiply(f, a.z, a.z);
    const number_t bz = multiply(f, b.z, b.z);
    const number_t ax = multiply(f, a.x, bz);
    const number_t bx = multiply(f, b.x, az);
    const number_t ay = multiply(f, a.y, multiply(f, b.z, bz));
    const number_t by = multiply(f, b.y, multiply(f, a.z, az));
    const number_t width = subtract(f, bx, ax);
    const number_t height = subtract(f, by, ay);

    if (is_zero(width, f.size))
        return is_zero(height, f.size) ? twice(f, a) : point_t{};

    const number_t width2 = multiply(f, width, width);
    const number_t width3 = multiply(f, width2, width);
    const number_t middle = multiply(f, ax, width2);
    point_t out;

    out.x = subtract(f, subtract(f, multiply(f, height, height), width3), add(f, middle, middle));
    out.y = subtract(f, multiply(f, height, subtract(f, middle, out.x)), multiply(f, ay, width3));
    out.z = multiply(f, multiply(f, a.z, b.z), width);

    return out;
}

static bool read_number(const uint8_t* data, size_t size, int limbs, number_t* out)
{
    *out = {};

    while (size && !*data)
    {
        ++data;
        --size;
    }

    if (size > (size_t)limbs * sizeof(uint64_t))
        return false;

    for (size_t i = 0; i < size; ++i)
        out->v[i / sizeof(uint64_t)] |= (uint64_t)data[size - 1 - i] << (8 * (i % sizeof(uint64_t)));

    return true;
}

static bool read_part(const uint8_t** at, const uint8_t* end, int limbs, number_t* out)
{
    if (end - *at < 3 || (*at)[0] != DER_INTEGER || (*at)[1] > 0x7F || (*at)[1] == 0 || end - *at < 2 + (*at)[1] || ((*at)[2] & 0x80))
        return false;

    const size_t size = (*at)[1];
    const bool fits = read_number(*at + 2, size, limbs, out);

    *at += 2 + size;

    return fits;
}

static bool read_signature(const uint8_t* signature, size_t size, int limbs, number_t* r, number_t* s)
{
    if (size < 2 || signature[0] != DER_SEQUENCE || signature[1] > 0x7F || (size_t)signature[1] + 2 != size)
        return false;

    const uint8_t* at = signature + 2;
    const uint8_t* const end = signature + size;

    return read_part(&at, end, limbs, r) && read_part(&at, end, limbs, s) && at == end;
}

static bool in_range(const number_t& a, const number_t& limit, int size)
{
    return !is_zero(a, size) && compare(a, limit, size) < 0;
}

static bool on_curve(const field_t& f, const curve_t& curve, const number_t& x, const number_t& y)
{
    const number_t triple = add(f, add(f, x, x), x);
    const number_t cube = multiply(f, multiply(f, x, x), x);
    const number_t right = add(f, subtract(f, cube, triple), enter(f, curve.b));

    return !compare(multiply(f, y, y), right, f.size);
}

bool ecdsa_verify(const ec_key_t& key, const uint8_t* hash, size_t hash_size, const uint8_t* signature, size_t signature_size)
{
    const curve_t& curve = CURVES[key.curve == ec_curve_t::P384 ? 1 : 0];
    const size_t width = (size_t)curve.size * sizeof(uint64_t);
    number_t r = {};
    number_t s = {};
    number_t x = {};
    number_t y = {};
    number_t digest = {};

    if (key.size != 1 + 2 * width || key.point[0] != POINT_FULL || !read_signature(signature, signature_size, curve.size, &r, &s))
        return false;

    read_number(key.point + 1, width, curve.size, &x);
    read_number(key.point + 1 + width, width, curve.size, &y);
    read_number(hash, hash_size < width ? hash_size : width, curve.size, &digest);

    if (!in_range(r, curve.n, curve.size) || !in_range(s, curve.n, curve.size) || compare(x, curve.p, curve.size) >= 0 || compare(y, curve.p, curve.size) >= 0)
        return false;

    const field_t field = make_field(curve.p, curve.size);
    const field_t order = make_field(curve.n, curve.size);
    const point_t base = { enter(field, curve.x), enter(field, curve.y), field.one };
    const point_t theirs = { enter(field, x), enter(field, y), field.one };

    if (!on_curve(field, curve, theirs.x, theirs.y))
        return false;

    if (compare(digest, curve.n, curve.size) >= 0)
        subtract_raw(&digest, digest, curve.n, curve.size);

    const number_t inverse = invert(order, enter(order, s));
    const number_t first = leave(order, multiply(order, enter(order, digest), inverse));
    const number_t second = leave(order, multiply(order, enter(order, r), inverse));
    const point_t sum = join(field, base, theirs);
    point_t at = {};

    for (int bit = curve.size * LIMB_BITS - 1; bit >= 0; --bit)
    {
        const bool one = bit_at(first, bit);
        const bool two = bit_at(second, bit);

        at = twice(field, at);

        if (one || two)
            at = join(field, at, one && two ? sum : one ? base : theirs);
    }

    if (is_zero(at.z, curve.size))
        return false;

    const number_t scale = multiply(field, at.z, at.z);

    if (!compare(multiply(field, enter(field, r), scale), at.x, curve.size))
        return true;

    number_t wrapped = {};

    if (add_raw(&wrapped, r, curve.n, curve.size) || compare(wrapped, curve.p, curve.size) >= 0)
        return false;

    return !compare(multiply(field, enter(field, wrapped), scale), at.x, curve.size);
}
