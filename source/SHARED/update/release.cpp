#include "includes.hpp"

static constexpr size_t MARK_NAME = sizeof("CoD-x release ") - 1;
static constexpr size_t MARK_MAX = 48;
static constexpr size_t READ_SIZE = 512 * 1024;

extern "C" __attribute__((visibility("hidden"))) const char codx_release_mark[];

static const char* release_mark()
{
    const char* mark = codx_release_mark;

    __asm__ volatile("" : "+r"(mark));

    return mark;
}

static bool take_number(const char** text, int* out)
{
    const char* at = *text;
    int value = 0;

    if (*at < '0' || *at > '9')
        return false;

    for (; *at >= '0' && *at <= '9'; ++at)
    {
        if (value > 100000)
            return false;

        value = value * 10 + (*at - '0');
    }

    *text = at;
    *out = value;

    return true;
}

bool release_parse(const char* text, release_t* out)
{
    *out = {};

    if (*text == 'v' || *text == 'V')
        ++text;

    if (!take_number(&text, &out->major) || *text++ != '.' || !take_number(&text, &out->minor))
        return false;

    if (*text == '.' && (++text, !take_number(&text, &out->build)))
        return false;

    return !*text;
}

release_t release_running()
{
    release_t release = {};

    release_parse(release_mark() + MARK_NAME, &release);

    return release;
}

int release_compare(const release_t& a, const release_t& b)
{
    if (a.major != b.major)
        return a.major < b.major ? -1 : 1;

    if (a.minor != b.minor)
        return a.minor < b.minor ? -1 : 1;

    return a.build == b.build ? 0 : a.build < b.build ? -1 : 1;
}

static bool find_release(const uint8_t* data, size_t size, release_t* out)
{
    const char* const mark = release_mark();

    for (size_t at = 0; at + MARK_MAX <= size; ++at)
    {
        const uint8_t* const found = (const uint8_t*)memchr(data + at, mark[0], size - MARK_MAX - at + 1);

        if (!found)
            return false;

        at = (size_t)(found - data);

        if (memcmp(found, mark, MARK_NAME))
            continue;

        char text[MARK_MAX - MARK_NAME + 1] = {};

        memcpy(text, found + MARK_NAME, sizeof(text) - 1);

        if (release_parse(text, out) && out->build)
            return true;
    }

    return false;
}

bool release_in_file(const char* path, release_t* out)
{
    const int file = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (file < 0)
        return false;

    size_t mapped = 0;
    uint8_t* const data = (uint8_t*)pages_map(READ_SIZE, &mapped);
    size_t held = 0;
    bool found = false;

    while (data && !found)
    {
        const ssize_t got = sceKernelRead(file, data + held, READ_SIZE - held);

        if (got <= 0)
            break;

        held += (size_t)got;
        found = find_release(data, held, out);

        if (held >= MARK_MAX)
        {
            memmove(data, data + held - MARK_MAX + 1, MARK_MAX - 1);
            held = MARK_MAX - 1;
        }
    }

    if (data)
        pages_unmap(data, mapped);

    sceKernelClose(file);

    return found;
}
