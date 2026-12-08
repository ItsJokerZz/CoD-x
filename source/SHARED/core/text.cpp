#include "includes.hpp"

static constexpr uint32_t FNV32_OFFSET = 2166136261u;
static constexpr uint32_t FNV32_PRIME = 16777619u;
static constexpr uint64_t FNV64_OFFSET = 14695981039346656037ull;
static constexpr uint64_t FNV64_PRIME = 1099511628211ull;

static bool is_color_code(const char* text)
{
    return text[0] == '^' && text[1] >= '0' && text[1] <= '9';
}

bool str_equals_nocase(const char* a, const char* b)
{
    if (!a || !b)
        return a == b;

    for (; *a && *b; ++a, ++b)
        if (ascii_lower(*a) != ascii_lower(*b))
            return false;

    return *a == *b;
}

bool path_equals_nocase(const char* a, const char* b)
{
    if (!a || !b)
        return a == b;

    for (;; ++a, ++b)
    {
        if (path_fold(*a) != path_fold(*b))
            return false;

        if (!*a)
            return true;
    }
}

bool str_starts_with_nocase(const char* text, const char* prefix)
{
    if (!text || !prefix)
        return false;

    for (; *prefix; ++text, ++prefix)
        if (ascii_lower(*text) != ascii_lower(*prefix))
            return false;

    return true;
}

bool str_contains_nocase(const char* text, const char* needle)
{
    if (!text || !needle)
        return false;

    for (; *text; ++text)
        if (str_starts_with_nocase(text, needle))
            return true;

    return !*needle;
}

size_t str_copy(char* out, size_t size, const char* text)
{
    if (!out || !size)
        return 0;

    size_t length = 0;

    while (text && text[length] && length + 1 < size)
    {
        out[length] = text[length];
        ++length;
    }

    out[length] = 0;
    return length;
}

bool parse_int(const char* text, int64_t min, int64_t max, int64_t* out)
{
    if (!text || !out)
        return false;

    while (is_whitespace(*text))
        ++text;

    bool negative = false;

    if (*text == '-' || *text == '+')
        negative = *text++ == '-';

    uint64_t base = 10;

    if (text[0] == '0' && (text[1] == 'x' || text[1] == 'X'))
    {
        base = 16;
        text += 2;
    }

    uint64_t value = 0;
    bool any = false;

    for (;; ++text)
    {
        const char c = *text;
        uint64_t digit;

        if (c >= '0' && c <= '9')
            digit = (uint64_t)(c - '0');
        else if (base == 16 && c >= 'a' && c <= 'f')
            digit = (uint64_t)(c - 'a' + 10);
        else if (base == 16 && c >= 'A' && c <= 'F')
            digit = (uint64_t)(c - 'A' + 10);
        else
            break;

        if (value > (UINT64_MAX - digit) / base)
            return false;

        value = value * base + digit;
        any = true;
    }

    while (is_whitespace(*text))
        ++text;

    if (!any || *text)
        return false;

    const uint64_t limit = (uint64_t)INT64_MAX + (negative ? 1 : 0);

    if (value > limit)
        return false;

    const int64_t result = negative ? (int64_t)(0 - value) : (int64_t)value;

    if (result < min || result > max)
        return false;

    *out = result;
    return true;
}

bool parse_float(const char* text, float min, float max, float* out)
{
    if (!text || !out)
        return false;

    char* end = nullptr;
    const float value = strtof(text, &end);

    if (end == text)
        return false;

    while (is_whitespace(*end))
        ++end;

    if (*end || !(value >= min && value <= max))
        return false;

    *out = value;
    return true;
}

int hex_digit(char c)
{
    if (c >= '0' && c <= '9')
        return c - '0';

    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;

    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;

    return -1;
}

bool parse_bool(const char* text, bool* out)
{
    if (!text)
        return false;

    if (!strcmp(text, "1") || !strcmp(text, "on") || !strcmp(text, "true"))
        *out = true;
    else if (!strcmp(text, "0") || !strcmp(text, "off") || !strcmp(text, "false"))
        *out = false;
    else
        return false;

    return true;
}

bool parse_bool_or(const char* text, bool fallback)
{
    bool value = fallback;

    parse_bool(text, &value);

    return value;
}

size_t name_filter(char* out, size_t size, const char* text, size_t max_chars, bool keep_space)
{
    if (!out || !size)
        return 0;

    size_t used = 0;

    for (const char* at = text; at && *at && used + 1 < size && (!max_chars || used < max_chars); ++at)
    {
        const char c = *at;

        if (c < 32 || c > 126 || (c == ' ' && !keep_space) || c == '%' || c == '~' || c == '\\' || c == '"' || c == ';')
            continue;

        out[used++] = c;
    }

    out[used] = 0;

    return used;
}

uint32_t fnv1a(const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t hash = FNV32_OFFSET;

    for (size_t i = 0; bytes && i < size; ++i)
        hash = (hash ^ bytes[i]) * FNV32_PRIME;

    return hash;
}

uint64_t fnv1a64(const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;
    uint64_t hash = FNV64_OFFSET;

    for (size_t i = 0; bytes && i < size; ++i)
        hash = (hash ^ bytes[i]) * FNV64_PRIME;

    return hash;
}

size_t strip_color_codes(char* text)
{
    if (!text)
        return 0;

    size_t length = 0;

    for (size_t i = 0; text[i]; ++i)
    {
        if (is_color_code(text + i))
            ++i;
        else
            text[length++] = text[i];
    }

    text[length] = 0;
    return length;
}

size_t text_visible_length(const char* text)
{
    size_t length = 0;

    for (; text && *text; ++text)
    {
        if (is_color_code(text))
            ++text;
        else
            ++length;
    }

    return length;
}

void error_text(char* error, size_t size, const char* format, ...)
{
    if (!error || !size)
        return;

    va_list args;
    va_start(args, format);
    vsnprintf(error, size, format, args);
    va_end(args);
}
