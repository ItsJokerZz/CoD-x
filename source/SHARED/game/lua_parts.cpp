#include "includes.hpp"
#include "SHARED/memory/arena.hpp"

static constexpr int EXPLAINED_MAX = 4;
static constexpr uint32_t FINGERPRINT_BASIS = 2166136261u;
static constexpr uint32_t FINGERPRINT_PRIME = 16777619u;

static int count_lines(const char* text, size_t length)
{
    int lines = 0;

    for (size_t i = 0; i < length; ++i)
        if (text[i] == '\n')
            ++lines;

    if (length && text[length - 1] != '\n')
        ++lines;

    return lines;
}

const char* lua_parts_join(lua_script_parts_t* script)
{
    if (script->joined)
        return script->joined;

    size_t size = 1;

    for (size_t i = 0; i < script->count; ++i)
        size += strlen(script->parts[i].text) + 1;

    char* const buffer = (char*)codx_malloc(size);

    if (!buffer)
        return nullptr;

    size_t at = 0;

    for (size_t i = 0; i < script->count; ++i)
    {
        const char* const text = script->parts[i].text;
        const size_t length = strlen(text);

        memcpy(buffer + at, text, length);
        at += length;

        if (length && text[length - 1] != '\n')
            buffer[at++] = '\n';
    }

    buffer[at] = 0;
    script->joined = buffer;

    uint32_t fingerprint = FINGERPRINT_BASIS;

    for (size_t i = 0; i < at; ++i)
        fingerprint = (fingerprint ^ (uint8_t)buffer[i]) * FINGERPRINT_PRIME;

    printf("[lua] %s is built from %d parts (fingerprint %08x)\n", script->file, (int)script->count, fingerprint);

    return buffer;
}

int lua_parts_locate(const lua_script_parts_t* script, int line, const char** part)
{
    int first = 1;

    for (size_t i = 0; i < script->count; ++i)
    {
        const char* const text = script->parts[i].text;
        const int lines = count_lines(text, strlen(text));

        if (line < first + lines)
        {
            *part = script->parts[i].name;
            return line - first + 1;
        }

        first += lines;
    }

    return 0;
}

void lua_parts_explain(const lua_script_parts_t* script, const char* folder, const char* message)
{
    if (!message || script->count < 2)
        return;

    char key[96];
    const int key_length = snprintf(key, sizeof(key), "%s/%s:", folder, script->file);

    if (key_length <= 0 || (size_t)key_length >= sizeof(key))
        return;

    int explained = 0;

    for (const char* at = strstr(message, key); at && explained < EXPLAINED_MAX; at = strstr(at + 1, key))
    {
        const char* const digits = at + key_length;
        const int line = atoi(digits);
        const char* part = nullptr;

        if (*digits < '0' || *digits > '9' || line <= 0)
            continue;

        const int local = lua_parts_locate(script, line, &part);

        if (!local)
            continue;

        printf("[lua]   %s%d is %s.lua:%d\n", key, line, part, local);
        ++explained;
    }
}
