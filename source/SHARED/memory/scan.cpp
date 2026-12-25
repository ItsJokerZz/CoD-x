#include "includes.hpp"

static constexpr int RUN_HOPS_MAX = 32;
static constexpr int CANDIDATES_MAX = 8;

struct scan_range_t
{
    uintptr_t start;
    uintptr_t end;
};

static uintptr_t run_end(uintptr_t address)
{
    uintptr_t cursor = address;
    uintptr_t end = 0;

    for (int hop = 0; hop < RUN_HOPS_MAX; ++hop)
    {
        const uintptr_t next = readable_end(cursor);

        if (!next || next <= cursor)
            break;

        end = next;
        cursor = next;
    }

    return end;
}

static uintptr_t next_mapped(uintptr_t address)
{
    SceKernelVirtualQueryInfo info;

    if (sceKernelVirtualQuery((void*)address, SCE_KERNEL_VQ_FIND_NEXT, &info, sizeof(info)) < 0)
        return 0;

    const uintptr_t start = (uintptr_t)info.start;
    const uintptr_t end = (uintptr_t)info.end;

    return start > address ? start : end;
}

template <typename Visit>
static bool walk(const scan_range_t& range, size_t need, Visit visit)
{
    uintptr_t cursor = range.start < USER_ADDRESS_MIN ? USER_ADDRESS_MIN : range.start;
    const uintptr_t stop = range.end > USER_ADDRESS_END ? USER_ADDRESS_END : range.end;

    if (!need || cursor >= stop)
        return false;

    while (cursor < stop)
    {
        const uintptr_t mapped = run_end(cursor);

        if (!mapped)
        {
            const uintptr_t next = next_mapped(cursor);

            if (next <= cursor)
                break;

            cursor = next;
            continue;
        }

        const uintptr_t limit = mapped < stop ? mapped : stop;

        if (limit - cursor >= need && visit((const uint8_t*)cursor, (const uint8_t*)(limit - need)))
            return true;

        cursor = limit;
    }

    return false;
}

static bool same_text(const uint8_t* at, const char* text, size_t length, bool ignore_case)
{
    for (size_t i = 0; i < length; ++i)
    {
        const char a = (char)at[i];
        const char b = text[i];

        if (ignore_case ? ascii_lower(a) != ascii_lower(b) : a != b)
            return false;
    }

    return true;
}

static scan_range_t scan_code()
{
    if (!get_base_address())
        return { 0, 0 };

    return { g_execStart, g_execEnd };
}

static scan_range_t scan_module()
{
    if (!get_base_address())
        return { 0, 0 };

    return { g_execStart, g_moduleEnd };
}

static int scan_strings(const char* text, bool ignore_case, const scan_range_t& range, uintptr_t* out, int max)
{
    if (!text || !text[0] || !out || max <= 0)
        return 0;

    const size_t length = strlen(text);
    int count = 0;

    walk(range, length + 1, [&](const uint8_t* at, const uint8_t* last)
    {
        for (; at <= last; ++at)
        {
            if (at[length] || (const char*)at == text || !same_text(at, text, length, ignore_case))
                continue;

            out[count++] = (uintptr_t)at;

            if (count == max)
                return true;
        }

        return false;
    });

    return count;
}

static int string_candidates(const char* text, bool ignore_case, uintptr_t* out, int max)
{
    const scan_range_t code = scan_code();
    int count = scan_strings(text, ignore_case, code, out, max);

    if (!count)
    {
        const scan_range_t data = { code.end, scan_module().end };

        count = scan_strings(text, ignore_case, data, out, max);
    }

    return count;
}

uintptr_t scan_string(const char* text, bool ignore_case)
{
    uintptr_t found[CANDIDATES_MAX];
    const int count = string_candidates(text, ignore_case, found, CANDIDATES_MAX);

    for (int i = 0; i < count; ++i)
        if (readable(found[i] - 1, 1) && !*(const uint8_t*)(found[i] - 1))
            return found[i];

    return count ? found[0] : 0;
}
