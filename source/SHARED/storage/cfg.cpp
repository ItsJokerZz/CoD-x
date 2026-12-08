#include "includes.hpp"

static constexpr size_t CFG_MAX = 0x100000;

static bool is_blank(char c)
{
    return c == ' ' || c == '\t';
}

static bool is_line_break(char c)
{
    return c == '\r' || c == '\n';
}

static bool is_comment(const char* line)
{
    return !*line || line[0] == '#' || (line[0] == '/' && line[1] == '/');
}

static bool valid_key(const char* key)
{
    if (!key || !key[0])
        return false;

    for (; *key; ++key)
        if (is_blank(*key) || is_line_break(*key))
            return false;

    return true;
}

static bool valid_value(const char* value)
{
    if (!value)
        return false;

    for (; *value; ++value)
        if (is_line_break(*value))
            return false;

    return true;
}

static bool line_has_key(const char* line, const char* end, const char* key)
{
    while (line < end && is_blank(*line))
        ++line;

    if (line >= end || is_comment(line))
        return false;

    const size_t length = strlen(key);

    if ((size_t)(end - line) < length)
        return false;

    for (size_t i = 0; i < length; ++i)
        if (ascii_lower(line[i]) != ascii_lower(key[i]))
            return false;

    return (size_t)(end - line) == length || is_blank(line[length]) || is_line_break(line[length]);
}

bool cfg_parse(char* text, cfg_fn on_entry, void* user)
{
    if (!text || !on_entry)
        return false;

    for (char* line = text; *line;)
    {
        char* next = line;

        while (*next && *next != '\n')
            ++next;

        const bool last = !*next;
        *next = 0;

        char* end = next;

        while (end > line && (is_blank(end[-1]) || end[-1] == '\r'))
            --end;

        *end = 0;

        while (is_blank(*line))
            ++line;

        if (!is_comment(line))
        {
            char* key_end = line;

            while (*key_end && !is_blank(*key_end))
                ++key_end;

            char* value = key_end;

            if (*value)
            {
                *key_end = 0;
                value = key_end + 1;

                while (is_blank(*value))
                    ++value;
            }

            if (!on_entry(line, value, user))
                return true;
        }

        if (last)
            break;

        line = next + 1;
    }

    return true;
}

bool cfg_load(const char* path, cfg_fn on_entry, void* user)
{
    size_t size = 0;
    uint8_t* text = file_read_all(path, CFG_MAX, &size);

    if (!text)
        return false;

    const bool ok = cfg_parse((char*)text, on_entry, user);
    codx_free(text);
    return ok;
}

bool cfg_set(const char* path, const char* key, const char* value)
{
    if (!path || !valid_key(key) || !valid_value(value))
        return false;

    size_t size = 0;
    uint8_t* existing = file_read_all(path, CFG_MAX, &size);

    if (!existing && file_exists(path))
        return false;

    const char* text = existing ? (const char*)existing : "";
    const size_t text_size = existing ? size : 0;

    char* out = (char*)codx_malloc(text_size + strlen(key) + strlen(value) + 4);

    if (!out)
    {
        codx_free(existing);
        return false;
    }

    size_t length = 0;
    bool replaced = false;

    for (size_t at = 0; at < text_size;)
    {
        size_t end = at;

        while (end < text_size && text[end] != '\n')
            ++end;

        const size_t next = end < text_size ? end + 1 : end;

        if (!replaced && line_has_key(text + at, text + end, key))
        {
            length += (size_t)sprintf(out + length, "%s %s\n", key, value);
            replaced = true;
        }
        else
        {
            memcpy(out + length, text + at, next - at);
            length += next - at;
        }

        at = next;
    }

    if (!replaced)
    {
        if (length && out[length - 1] != '\n')
            out[length++] = '\n';

        length += (size_t)sprintf(out + length, "%s %s\n", key, value);
    }

    const bool ok = file_write_atomic(path, out, length);
    codx_free(out);
    codx_free(existing);
    return ok;
}
