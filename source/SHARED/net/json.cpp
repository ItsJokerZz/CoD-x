#include "includes.hpp"
#include "SHARED/core/text.hpp"

static constexpr size_t UTF8_MAX = 4;
static constexpr int64_t INTEGER_CAP = 100000000000000ll;
static constexpr uint32_t REPLACEMENT = 0xFFFD;

static bool at_end(const json_t* json)
{
    return json->cur >= json->end;
}

static void fail(json_t* json)
{
    json->cur = json->end;
}

static void skip_space(json_t* json)
{
    while (!at_end(json) && is_whitespace(*json->cur))
        ++json->cur;
}

static bool is_digit(char c)
{
    return c >= '0' && c <= '9';
}

static bool read_hex4(const char* cur, const char* end, uint32_t* out)
{
    if (end - cur < 4)
        return false;

    uint32_t value = 0;

    for (int i = 0; i < 4; ++i)
    {
        const int digit = hex_digit(cur[i]);

        if (digit < 0)
            return false;

        value = (value << 4) | (uint32_t)digit;
    }

    *out = value;
    return true;
}

static size_t encode_utf8(uint32_t code, char* out)
{
    if (code < 0x80)
    {
        out[0] = (char)code;
        return 1;
    }

    if (code < 0x800)
    {
        out[0] = (char)(0xC0 | (code >> 6));
        out[1] = (char)(0x80 | (code & 0x3F));
        return 2;
    }

    if (code < 0x10000)
    {
        out[0] = (char)(0xE0 | (code >> 12));
        out[1] = (char)(0x80 | ((code >> 6) & 0x3F));
        out[2] = (char)(0x80 | (code & 0x3F));
        return 3;
    }

    out[0] = (char)(0xF0 | (code >> 18));
    out[1] = (char)(0x80 | ((code >> 12) & 0x3F));
    out[2] = (char)(0x80 | ((code >> 6) & 0x3F));
    out[3] = (char)(0x80 | (code & 0x3F));
    return 4;
}

static bool is_continuation(char c)
{
    return ((uint8_t)c & 0xC0) == 0x80;
}

static size_t sequence_length(char lead)
{
    const uint8_t byte = (uint8_t)lead;

    if (byte >= 0xF0 && byte < 0xF8)
        return 4;

    if (byte >= 0xE0 && byte < 0xF0)
        return 3;

    if (byte >= 0xC0 && byte < 0xE0)
        return 2;

    return 1;
}

static bool read_escape(json_t* json, char* bytes, size_t* count)
{
    if (at_end(json))
        return false;

    const char escape = *json->cur++;

    *count = 1;

    switch (escape)
    {
    case '"':
    case '\\':
    case '/':
        bytes[0] = escape;
        return true;
    case 'b':
        bytes[0] = '\b';
        return true;
    case 'f':
        bytes[0] = '\f';
        return true;
    case 'n':
        bytes[0] = '\n';
        return true;
    case 'r':
        bytes[0] = '\r';
        return true;
    case 't':
        bytes[0] = '\t';
        return true;
    case 'u':
        break;
    default:
        return false;
    }

    uint32_t code;

    if (!read_hex4(json->cur, json->end, &code))
        return false;

    json->cur += 4;

    if (code >= 0xD800 && code < 0xDC00)
    {
        uint32_t low;

        if (json->end - json->cur >= 6 && json->cur[0] == '\\' && json->cur[1] == 'u' && read_hex4(json->cur + 2, json->end, &low) && low >= 0xDC00 && low < 0xE000)
        {
            json->cur += 6;
            code = 0x10000 + ((code - 0xD800) << 10) + (low - 0xDC00);
        }
        else
        {
            code = REPLACEMENT;
        }
    }
    else if (code >= 0xDC00 && code < 0xE000)
    {
        code = REPLACEMENT;
    }

    if (!code)
        code = REPLACEMENT;

    *count = encode_utf8(code, bytes);
    return true;
}

static bool read_string(json_t* json, char* out, size_t size)
{
    skip_space(json);

    if (at_end(json) || *json->cur != '"')
        return false;

    ++json->cur;

    const bool store = out && size;
    size_t used = 0;
    bool full = false;

    if (store)
        out[0] = 0;

    while (!at_end(json))
    {
        const char c = *json->cur++;

        if (c == '"')
            return true;

        char bytes[UTF8_MAX];
        size_t count = 1;

        if (c == '\\')
        {
            if (!read_escape(json, bytes, &count))
            {
                fail(json);
                return false;
            }
        }
        else
        {
            bytes[0] = c;
            count = sequence_length(c);

            for (size_t i = 1; i < count; ++i)
            {
                if (at_end(json) || !is_continuation(*json->cur))
                {
                    count = i;
                    break;
                }

                bytes[i] = *json->cur++;
            }
        }

        if (!store || full)
            continue;

        if (used + count >= size)
        {
            full = true;
            continue;
        }

        memcpy(out + used, bytes, count);
        used += count;
        out[used] = 0;
    }

    fail(json);
    return false;
}

static bool read_literal(json_t* json, const char* literal)
{
    const size_t length = strlen(literal);

    if ((size_t)(json->end - json->cur) < length || memcmp(json->cur, literal, length))
        return false;

    const char* after = json->cur + length;

    if (after < json->end && (is_digit(*after) || (*after >= 'a' && *after <= 'z') || (*after >= 'A' && *after <= 'Z')))
        return false;

    json->cur = after;
    return true;
}

void json_init(json_t* json, const char* data, size_t size)
{
    json->cur = data;
    json->end = data ? data + size : data;
}

bool json_object(json_t* json)
{
    skip_space(json);

    if (at_end(json) || *json->cur != '{')
        return false;

    ++json->cur;
    return true;
}

bool json_member(json_t* json, char* key, size_t size)
{
    skip_space(json);

    if (at_end(json))
        return false;

    if (*json->cur == '}')
    {
        ++json->cur;
        return false;
    }

    if (*json->cur == ',')
    {
        ++json->cur;
        skip_space(json);
    }

    if (!read_string(json, key, size))
    {
        fail(json);
        return false;
    }

    skip_space(json);

    if (at_end(json) || *json->cur != ':')
    {
        fail(json);
        return false;
    }

    ++json->cur;
    return true;
}

bool json_array(json_t* json)
{
    skip_space(json);

    if (at_end(json) || *json->cur != '[')
        return false;

    ++json->cur;
    return true;
}

bool json_item(json_t* json)
{
    skip_space(json);

    if (at_end(json))
        return false;

    if (*json->cur == ',')
    {
        ++json->cur;
        skip_space(json);
    }

    if (at_end(json))
        return false;

    if (*json->cur == ']')
    {
        ++json->cur;
        return false;
    }

    return true;
}

bool json_string(json_t* json, char* out, size_t size)
{
    return read_string(json, out, size);
}

bool json_integer(json_t* json, int64_t* out)
{
    skip_space(json);

    const char* p = json->cur;
    bool negative = false;

    if (p < json->end && *p == '-')
    {
        negative = true;
        ++p;
    }

    if (p >= json->end || !is_digit(*p))
        return false;

    int64_t value = 0;

    while (p < json->end && is_digit(*p))
    {
        if (value < INTEGER_CAP)
            value = value * 10 + (*p - '0');

        ++p;
    }

    if (p < json->end && *p == '.')
    {
        ++p;

        while (p < json->end && is_digit(*p))
            ++p;
    }

    if (p < json->end && (*p == 'e' || *p == 'E'))
    {
        ++p;

        if (p < json->end && (*p == '+' || *p == '-'))
            ++p;

        while (p < json->end && is_digit(*p))
            ++p;
    }

    json->cur = p;
    *out = negative ? -value : value;
    return true;
}

bool json_boolean(json_t* json, bool* out)
{
    skip_space(json);

    if (read_literal(json, "true"))
    {
        *out = true;
        return true;
    }

    if (read_literal(json, "false"))
    {
        *out = false;
        return true;
    }

    return false;
}

bool json_skip(json_t* json)
{
    skip_space(json);

    if (at_end(json))
        return false;

    const char first = *json->cur;

    if (first == '"')
        return read_string(json, nullptr, 0);

    if (first == '{' || first == '[')
    {
        size_t depth = 0;

        while (!at_end(json))
        {
            const char c = *json->cur;

            if (c == '"')
            {
                if (!read_string(json, nullptr, 0))
                    return false;

                continue;
            }

            ++json->cur;

            if (c == '{' || c == '[')
            {
                ++depth;
            }
            else if ((c == '}' || c == ']') && --depth == 0)
            {
                return true;
            }
        }

        return false;
    }

    const char* start = json->cur;

    while (!at_end(json) && *json->cur != ',' && *json->cur != ']' && *json->cur != '}' && !is_whitespace(*json->cur))
        ++json->cur;

    if (json->cur == start)
    {
        fail(json);
        return false;
    }

    return true;
}
