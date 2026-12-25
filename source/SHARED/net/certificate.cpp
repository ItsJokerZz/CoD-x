#include "includes.hpp"

static constexpr int CHAIN_MAX = 6;
static constexpr uint8_t TAG_BOOLEAN = 0x01;
static constexpr uint8_t TAG_INTEGER = 0x02;
static constexpr uint8_t TAG_BITS = 0x03;
static constexpr uint8_t TAG_BYTES = 0x04;
static constexpr uint8_t TAG_OID = 0x06;
static constexpr uint8_t TAG_UTC_TIME = 0x17;
static constexpr uint8_t TAG_TIME = 0x18;
static constexpr uint8_t TAG_SEQUENCE = 0x30;
static constexpr uint8_t TAG_DNS_NAME = 0x82;
static constexpr uint8_t TAG_VERSION = 0xA0;
static constexpr uint8_t TAG_EXTENSIONS = 0xA3;
static constexpr uint8_t USAGE_SIGN_CERTIFICATES = 0x04;
static constexpr uint16_t SCHEME_P256_SHA256 = 0x0403;
static constexpr uint16_t SCHEME_P384_SHA384 = 0x0503;
static constexpr size_t ANSWER_PAD = 64;
static constexpr char ANSWER_LABEL[] = "TLS 1.3, server CertificateVerify";

static constexpr uint8_t OID_EC_KEY[] = { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x02, 0x01 };
static constexpr uint8_t OID_P256[] = { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x03, 0x01, 0x07 };
static constexpr uint8_t OID_P384[] = { 0x2B, 0x81, 0x04, 0x00, 0x22 };
static constexpr uint8_t OID_SHA256[] = { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x02 };
static constexpr uint8_t OID_SHA384[] = { 0x2A, 0x86, 0x48, 0xCE, 0x3D, 0x04, 0x03, 0x03 };
static constexpr uint8_t OID_KEY_USAGE[] = { 0x55, 0x1D, 0x0F };
static constexpr uint8_t OID_ALT_NAMES[] = { 0x55, 0x1D, 0x11 };
static constexpr uint8_t OID_BASIC[] = { 0x55, 0x1D, 0x13 };
static constexpr uint8_t OID_POLICIES[] = { 0x55, 0x1D, 0x20 };
static constexpr uint8_t OID_PURPOSES[] = { 0x55, 0x1D, 0x25 };
static constexpr uint8_t OID_SERVER[] = { 0x2B, 0x06, 0x01, 0x05, 0x05, 0x07, 0x03, 0x01 };

struct span_t
{
    const uint8_t* at;
    size_t         size;
};

struct certificate_t
{
    span_t   body;
    span_t   issuer;
    span_t   subject;
    span_t   signature;
    span_t   names;
    ec_key_t key;
    uint64_t starts;
    uint64_t ends;
    int      path;
    bool     long_hash;
    bool     authority;
    bool     may_sign;
    bool     serves;
};

static bool take(span_t* from, uint8_t tag, span_t* out, span_t* whole = nullptr)
{
    if (from->size < 2 || from->at[0] != tag)
        return false;

    size_t head = 2;
    size_t length = from->at[1];

    if (length & 0x80)
    {
        const size_t bytes = length & 0x7F;

        if (!bytes || bytes > 3 || from->size < 2 + bytes)
            return false;

        length = 0;

        for (size_t i = 0; i < bytes; ++i)
            length = length << 8 | from->at[2 + i];

        head += bytes;
    }

    if (length > from->size - head)
        return false;

    if (whole)
        *whole = { from->at, head + length };

    *out = { from->at + head, length };
    from->at += head + length;
    from->size -= head + length;

    return true;
}

template <size_t N>
static bool is_oid(const span_t& value, const uint8_t (&oid)[N])
{
    return value.size == N && !memcmp(value.at, oid, N);
}

static bool same(const span_t& a, const span_t& b)
{
    return a.size == b.size && !memcmp(a.at, b.at, a.size);
}

static uint64_t to_seconds(const int part[6])
{
    const int64_t year = part[0] - (part[1] <= 2);
    const int64_t era = year / 400;
    const int64_t of_era = year - era * 400;
    const int64_t of_year = (153 * (part[1] + (part[1] > 2 ? -3 : 9)) + 2) / 5 + part[2] - 1;
    const int64_t days = era * 146097 + of_era * 365 + of_era / 4 - of_era / 100 + of_year - 719468;

    return (uint64_t)(((days * 24 + part[3]) * 60 + part[4]) * 60 + part[5]);
}

static bool take_time(span_t* from, uint64_t* out)
{
    span_t text;
    const bool brief = take(from, TAG_UTC_TIME, &text);

    if (!brief && !take(from, TAG_TIME, &text))
        return false;

    const size_t lead = brief ? 2 : 4;
    int part[6] = {};

    if (text.size != lead + 11 || text.at[lead + 10] != 'Z')
        return false;

    for (size_t i = 0; i < lead + 10; ++i)
    {
        if (text.at[i] < '0' || text.at[i] > '9')
            return false;

        int* const value = &part[i < lead ? 0 : 1 + (i - lead) / 2];

        *value = *value * 10 + (text.at[i] - '0');
    }

    if (brief)
        part[0] += part[0] < 50 ? 2000 : 1900;

    if (part[0] < 1970 || part[1] < 1 || part[1] > 12 || part[2] < 1 || part[2] > 31)
        return false;

    *out = to_seconds(part);

    return true;
}

static bool read_key(span_t from, ec_key_t* key)
{
    span_t kind;
    span_t oid;
    span_t curve;
    span_t bits;

    if (!take(&from, TAG_SEQUENCE, &kind) || !take(&kind, TAG_OID, &oid) || !is_oid(oid, OID_EC_KEY) || !take(&kind, TAG_OID, &curve) || !take(&from, TAG_BITS, &bits))
        return false;

    if (is_oid(curve, OID_P256))
        key->curve = ec_curve_t::P256;
    else if (is_oid(curve, OID_P384))
        key->curve = ec_curve_t::P384;
    else
        return false;

    if (bits.size < 2 || bits.at[0] || bits.size - 1 > sizeof(key->point))
        return false;

    key->size = bits.size - 1;
    memcpy(key->point, bits.at + 1, key->size);

    return true;
}

static bool read_basic(span_t value, certificate_t* out)
{
    span_t list;
    span_t part;

    if (!take(&value, TAG_SEQUENCE, &list))
        return false;

    if (take(&list, TAG_BOOLEAN, &part))
        out->authority = part.size == 1 && part.at[0];

    if (take(&list, TAG_INTEGER, &part))
    {
        if (part.size != 1 || part.at[0] > 0x7F)
            return false;

        out->path = part.at[0];
    }

    return !list.size;
}

static bool read_purposes(span_t value, certificate_t* out)
{
    span_t list;
    span_t oid;

    if (!take(&value, TAG_SEQUENCE, &list))
        return false;

    out->serves = false;

    while (take(&list, TAG_OID, &oid))
        out->serves |= is_oid(oid, OID_SERVER);

    return !list.size;
}

static bool read_extensions(span_t from, certificate_t* out)
{
    span_t list;
    span_t extension;

    if (!take(&from, TAG_SEQUENCE, &list))
        return false;

    while (list.size)
    {
        span_t oid;
        span_t flag;
        span_t value;
        span_t bits;
        bool critical = false;

        if (!take(&list, TAG_SEQUENCE, &extension) || !take(&extension, TAG_OID, &oid))
            return false;

        if (take(&extension, TAG_BOOLEAN, &flag))
            critical = flag.size == 1 && flag.at[0];

        if (!take(&extension, TAG_BYTES, &value))
            return false;

        if (is_oid(oid, OID_BASIC))
        {
            if (!read_basic(value, out))
                return false;
        }
        else if (is_oid(oid, OID_PURPOSES))
        {
            if (!read_purposes(value, out))
                return false;
        }
        else if (is_oid(oid, OID_KEY_USAGE))
        {
            if (!take(&value, TAG_BITS, &bits) || bits.size < 2)
                return false;

            out->may_sign = bits.at[1] & USAGE_SIGN_CERTIFICATES;
        }
        else if (is_oid(oid, OID_ALT_NAMES))
        {
            if (!take(&value, TAG_SEQUENCE, &out->names))
                return false;
        }
        else if (critical && !is_oid(oid, OID_POLICIES))
        {
            return false;
        }
    }

    return true;
}

static bool read_certificate(span_t from, certificate_t* out)
{
    span_t outer;
    span_t body;
    span_t kind;
    span_t oid;
    span_t bits;
    span_t part;

    *out = {};
    out->path = CHAIN_MAX;
    out->may_sign = true;
    out->serves = true;

    if (!take(&from, TAG_SEQUENCE, &outer) || from.size || !take(&outer, TAG_SEQUENCE, &body, &out->body))
        return false;

    if (!take(&outer, TAG_SEQUENCE, &kind) || !take(&kind, TAG_OID, &oid) || !take(&outer, TAG_BITS, &bits) || outer.size || bits.size < 2 || bits.at[0])
        return false;

    out->long_hash = is_oid(oid, OID_SHA384);

    if (!out->long_hash && !is_oid(oid, OID_SHA256))
        return false;

    out->signature = { bits.at + 1, bits.size - 1 };

    if (!take(&body, TAG_VERSION, &part) || !take(&body, TAG_INTEGER, &part) || !take(&body, TAG_SEQUENCE, &kind))
        return false;

    span_t inner;

    if (!take(&kind, TAG_OID, &inner) || !same(inner, oid) || !take(&body, TAG_SEQUENCE, &out->issuer) || !take(&body, TAG_SEQUENCE, &part))
        return false;

    if (!take_time(&part, &out->starts) || !take_time(&part, &out->ends) || !take(&body, TAG_SEQUENCE, &out->subject) || !take(&body, TAG_SEQUENCE, &part) || !read_key(part, &out->key))
        return false;

    return take(&body, TAG_EXTENSIONS, &part) && !body.size && read_extensions(part, out);
}

static bool signed_by(const certificate_t& certificate, const ec_key_t& key)
{
    uint8_t hash[SHA384_SIZE];
    size_t size = SHA256_SIZE;

    if (certificate.long_hash)
    {
        sha384(certificate.body.at, certificate.body.size, hash);
        size = SHA384_SIZE;
    }
    else
    {
        sha256(certificate.body.at, certificate.body.size, hash);
    }

    return ecdsa_verify(key, hash, size, certificate.signature.at, certificate.signature.size);
}

static bool name_matches(const span_t& name, const char* host)
{
    const size_t length = strlen(host);

    if (name.size > 2 && name.at[0] == '*' && name.at[1] == '.')
    {
        const char* const rest = strchr(host, '.');

        return rest && rest != host && strlen(rest) == name.size - 1 && !strncasecmp(rest, (const char*)name.at + 1, name.size - 1);
    }

    return length == name.size && !strncasecmp(host, (const char*)name.at, length);
}

static bool names_host(const certificate_t& certificate, const char* host)
{
    span_t names = certificate.names;

    while (names.size)
    {
        span_t name;
        const uint8_t tag = names.at[0];

        if (!take(&names, tag, &name))
            return false;

        if (tag == TAG_DNS_NAME && name_matches(name, host))
            return true;
    }

    return false;
}

static bool signed_by_authority(const certificate_t& certificate)
{
    size_t count = 0;
    const ec_key_t* const keys = certificate_authorities(&count);

    for (size_t i = 0; i < count; ++i)
        if (signed_by(certificate, keys[i]))
            return true;

    return false;
}

static size_t read_length(const uint8_t* at, int bytes)
{
    size_t value = 0;

    for (int i = 0; i < bytes; ++i)
        value = value << 8 | at[i];

    return value;
}

static bool next_certificate(span_t* list, span_t* out)
{
    if (list->size < 3)
        return false;

    const size_t size = read_length(list->at, 3);

    if (!size || size > list->size - 3 || list->size - 3 - size < 2)
        return false;

    const size_t extras = read_length(list->at + 3 + size, 2);
    const size_t whole = 3 + size + 2 + extras;

    if (whole > list->size)
        return false;

    *out = { list->at + 3, size };
    list->at += whole;
    list->size -= whole;

    return true;
}

bool certificate_chain_check(const uint8_t* body, size_t size, const char* host, uint64_t now, ec_key_t* key)
{
    if (size < 4 || body[0] || read_length(body + 1, 3) != size - 4)
        return false;

    span_t list = { body + 4, size - 4 };
    certificate_t below = {};

    for (int i = 0; i < CHAIN_MAX; ++i)
    {
        span_t der;
        certificate_t certificate;

        if (!next_certificate(&list, &der) || !read_certificate(der, &certificate) || now < certificate.starts || now > certificate.ends)
            return false;

        if (!i)
        {
            if (!certificate.serves || !names_host(certificate, host))
                return false;

            *key = certificate.key;
        }
        else if (!certificate.authority || !certificate.may_sign || !certificate.serves || certificate.path < i - 1 || !same(below.issuer, certificate.subject) || !signed_by(below, certificate.key))
        {
            return false;
        }

        if (signed_by_authority(certificate))
            return true;

        below = certificate;
    }

    return false;
}

bool certificate_answer_check(const ec_key_t& key, const uint8_t* body, size_t size, const uint8_t transcript[SHA256_SIZE])
{
    if (size < 4 || read_length(body + 2, 2) != size - 4)
        return false;

    const size_t scheme = read_length(body, 2);
    uint8_t text[ANSWER_PAD + sizeof(ANSWER_LABEL) + SHA256_SIZE];
    uint8_t hash[SHA384_SIZE];

    memset(text, ' ', ANSWER_PAD);
    memcpy(text + ANSWER_PAD, ANSWER_LABEL, sizeof(ANSWER_LABEL));
    memcpy(text + ANSWER_PAD + sizeof(ANSWER_LABEL), transcript, SHA256_SIZE);

    if (scheme == SCHEME_P256_SHA256 && key.curve == ec_curve_t::P256)
    {
        sha256(text, sizeof(text), hash);

        return ecdsa_verify(key, hash, SHA256_SIZE, body + 4, size - 4);
    }

    if (scheme != SCHEME_P384_SHA384 || key.curve != ec_curve_t::P384)
        return false;

    sha384(text, sizeof(text), hash);

    return ecdsa_verify(key, hash, SHA384_SIZE, body + 4, size - 4);
}
