#include "includes.hpp"
#include "SHARED/core/text.hpp"

struct info_pair_t
{
    const char* key;
    size_t      key_size;
    const char* value;
    size_t      value_size;
};

struct info_writer_t
{
    char*  out;
    size_t size;
    size_t used;
};

static const char* info_end(const char* info, size_t size)
{
    const void* terminator = memchr(info, 0, size);

    return terminator ? (const char*)terminator : info + size;
}

static const char* info_start(const char* info, const char* end)
{
    while (info < end && is_whitespace(*info))
        ++info;

    return info;
}

static bool next_pair(const char** cursor, const char* end, info_pair_t* pair)
{
    const char* p = *cursor;

    if (p >= end || *p != INFO_SEPARATOR)
        return false;

    pair->key = ++p;

    while (p < end && *p != INFO_SEPARATOR)
        ++p;

    pair->key_size = (size_t)(p - pair->key);

    if (p >= end)
        return false;

    pair->value = ++p;

    while (p < end && *p != INFO_SEPARATOR)
        ++p;

    pair->value_size = (size_t)(p - pair->value);
    *cursor = p;

    return true;
}

static bool pair_has_key(const info_pair_t& pair, const char* key, size_t key_size)
{
    return pair.key_size == key_size && !memcmp(pair.key, key, key_size);
}

static bool find_pair(const char* info, size_t size, const char* key, info_pair_t* found)
{
    if (!info || !size || !key || !key[0])
        return false;

    const char* end = info_end(info, size);
    const char* cursor = info_start(info, end);
    const size_t key_size = strlen(key);
    info_pair_t pair;

    while (next_pair(&cursor, end, &pair))
    {
        if (pair_has_key(pair, key, key_size))
        {
            *found = pair;
            return true;
        }
    }

    return false;
}

static bool ranges_overlap(const void* a, size_t a_size, const void* b, size_t b_size)
{
    const uintptr_t a_start = (uintptr_t)a;
    const uintptr_t b_start = (uintptr_t)b;

    return a_start < b_start + b_size && b_start < a_start + a_size;
}

static bool write_pair(info_writer_t* writer, const char* key, size_t key_size, const char* value, size_t value_size)
{
    const size_t need = 1 + key_size + 1 + value_size;

    if (need >= writer->size - writer->used)
        return false;

    char* at = writer->out + writer->used;

    *at++ = INFO_SEPARATOR;
    memcpy(at, key, key_size);
    at += key_size;
    *at++ = INFO_SEPARATOR;
    memcpy(at, value, value_size);

    writer->used += need;
    writer->out[writer->used] = 0;

    return true;
}

bool info_valid_token(const char* text)
{
    return text && !strchr(text, INFO_SEPARATOR);
}

bool info_find(const char* info, size_t size, const char* key, const char** value, size_t* value_size)
{
    info_pair_t pair;

    if (!find_pair(info, size, key, &pair))
        return false;

    if (value)
        *value = pair.value;

    if (value_size)
        *value_size = pair.value_size;

    return true;
}

bool info_get(const char* info, size_t size, const char* key, char* out, size_t out_size)
{
    if (!out || !out_size)
        return false;

    out[0] = 0;

    info_pair_t pair;

    if (!find_pair(info, size, key, &pair))
        return false;

    const size_t length = pair.value_size < out_size - 1 ? pair.value_size : out_size - 1;

    memcpy(out, pair.value, length);
    out[length] = 0;

    return true;
}

bool info_equals(const char* info, size_t size, const char* key, const char* expected)
{
    info_pair_t pair;

    if (!expected || !find_pair(info, size, key, &pair))
        return false;

    return pair.value_size == strlen(expected) && !memcmp(pair.value, expected, pair.value_size);
}

bool info_get_int(const char* info, size_t size, const char* key, int64_t min, int64_t max, int64_t* out)
{
    char text[32];
    info_pair_t pair;

    if (!find_pair(info, size, key, &pair) || pair.value_size >= sizeof(text))
        return false;

    memcpy(text, pair.value, pair.value_size);
    text[pair.value_size] = 0;

    return parse_int(text, min, max, out);
}

bool info_set(const char* info, size_t size, const char* key, const char* value, char* out, size_t out_size)
{
    if (!out || !out_size)
        return false;

    if (info && ranges_overlap(info, size, out, out_size))
        return false;

    out[0] = 0;

    if (!key || !key[0] || !info_valid_token(key) || !info_valid_token(value))
        return false;

    info_writer_t writer = { out, out_size, 0 };
    const size_t key_size = strlen(key);
    bool ok = true;

    if (info && size)
    {
        const char* end = info_end(info, size);
        const char* cursor = info_start(info, end);
        info_pair_t pair;

        while (ok && next_pair(&cursor, end, &pair))
            if (!pair_has_key(pair, key, key_size))
                ok = write_pair(&writer, pair.key, pair.key_size, pair.value, pair.value_size);
    }

    if (ok)
        ok = write_pair(&writer, key, key_size, value, strlen(value));

    if (!ok)
        out[0] = 0;

    return ok;
}
