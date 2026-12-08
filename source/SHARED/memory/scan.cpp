#include "includes.hpp"

static constexpr int RUN_HOPS_MAX = 32;
static constexpr int CANDIDATES_MAX = 8;
static constexpr int CALLEES_MAX = 128;
static constexpr size_t XREF_LENGTH = 7;
static constexpr size_t CALL_LENGTH = 5;
static constexpr size_t TOLERANCE_DIVISOR = 8;
static constexpr uint8_t OP_CALL = 0xE8;
static constexpr uint8_t OP_JMP = 0xE9;
static constexpr uint8_t OP_RET = 0xC3;
static constexpr uint8_t OP_INT3 = 0xCC;
static constexpr uint8_t OP_NOP = 0x90;

struct callee_t
{
    uintptr_t target;
    int       calls;
    bool      tail;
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

static bool inside(const void* at, const void* object, size_t size)
{
    return (uintptr_t)at - (uintptr_t)object < size;
}

static bool matches(const uint8_t* at, const pattern_t& pattern)
{
    for (size_t i = 0; i < pattern.size; ++i)
        if ((at[i] ^ pattern.bytes[i]) & pattern.mask[i])
            return false;

    return true;
}

static size_t misses(const uint8_t* at, const pattern_t& pattern, size_t limit)
{
    size_t count = 0;

    for (size_t i = 0; i < pattern.size; ++i)
        if (((at[i] ^ pattern.bytes[i]) & pattern.mask[i]) && ++count > limit)
            break;

    return count;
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

static int collect_xrefs(const uintptr_t* targets, int target_count, uintptr_t* out, int max)
{
    int count = 0;

    walk(scan_code(), XREF_LENGTH, [&](const uint8_t* at, const uint8_t* last)
    {
        for (; at <= last; ++at)
        {
            if ((at[0] & 0xF8) != 0x48 || (at[1] != 0x8D && at[1] != 0x8B) || (at[2] & 0xC7) != 0x05)
                continue;

            int32_t displacement;
            memcpy(&displacement, at + 3, sizeof(displacement));

            const uintptr_t target = (uintptr_t)(at + XREF_LENGTH) + (uintptr_t)(int64_t)displacement;

            for (int i = 0; i < target_count; ++i)
            {
                if (targets[i] != target)
                    continue;

                out[count++] = (uintptr_t)at;

                if (count == max)
                    return true;

                break;
            }
        }

        return false;
    });

    return count;
}

static int note_callee(callee_t* callees, int count, uintptr_t target, bool tail)
{
    for (int i = 0; i < count; ++i)
    {
        if (callees[i].target != target)
            continue;

        ++callees[i].calls;
        callees[i].tail = callees[i].tail || tail;
        return count;
    }

    if (count < CALLEES_MAX)
        callees[count++] = { target, 1, tail };

    return count;
}

static uint64_t absolute_gap(uintptr_t a, uintptr_t b)
{
    return a > b ? a - b : b - a;
}

scan_range_t scan_code()
{
    if (!get_base_address())
        return { 0, 0 };

    return { g_execStart, g_execEnd };
}

scan_range_t scan_module()
{
    if (!get_base_address())
        return { 0, 0 };

    return { g_execStart, g_moduleEnd };
}

uintptr_t scan_pattern(const char* text, const scan_range_t& range)
{
    pattern_t pattern;

    if (!pattern_parse(text, pattern))
        return 0;

    uintptr_t found = 0;

    walk(range, pattern.size, [&](const uint8_t* at, const uint8_t* last)
    {
        for (; at <= last; ++at)
        {
            if (!matches(at, pattern) || inside(at, &pattern, sizeof(pattern)))
                continue;

            found = (uintptr_t)at;
            return true;
        }

        return false;
    });

    return found;
}

uintptr_t scan_pattern(const char* text)
{
    return scan_pattern(text, scan_code());
}

uintptr_t scan_pattern_tolerant(const char* text, const scan_range_t& range)
{
    pattern_t pattern;

    if (!pattern_parse(text, pattern))
        return 0;

    size_t fixed = 0;

    for (size_t i = 0; i < pattern.size; ++i)
        if (pattern.mask[i])
            ++fixed;

    const size_t tolerance = fixed / TOLERANCE_DIVISOR + 1;
    size_t best_misses = tolerance + 1;
    uintptr_t best = 0;

    walk(range, pattern.size, [&](const uint8_t* at, const uint8_t* last)
    {
        for (; at <= last; ++at)
        {
            if (inside(at, &pattern, sizeof(pattern)))
                continue;

            const size_t missed = misses(at, pattern, tolerance);

            if (missed >= best_misses)
                continue;

            best_misses = missed;
            best = (uintptr_t)at;

            if (!missed)
                return true;
        }

        return false;
    });

    return best;
}

uintptr_t scan_pattern_tolerant(const char* text)
{
    return scan_pattern_tolerant(text, scan_code());
}

int scan_strings(const char* text, bool ignore_case, const scan_range_t& range, uintptr_t* out, int max)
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

uintptr_t scan_string(const char* text, bool ignore_case)
{
    uintptr_t found[CANDIDATES_MAX];
    const int count = string_candidates(text, ignore_case, found, CANDIDATES_MAX);

    for (int i = 0; i < count; ++i)
        if (readable(found[i] - 1, 1) && !*(const uint8_t*)(found[i] - 1))
            return found[i];

    return count ? found[0] : 0;
}

int scan_xrefs(uintptr_t target, uintptr_t* out, int max)
{
    if (!target || !out || max <= 0)
        return 0;

    return collect_xrefs(&target, 1, out, max);
}

uintptr_t scan_string_xref(const char* text, bool ignore_case)
{
    uintptr_t found[CANDIDATES_MAX];
    const int count = string_candidates(text, ignore_case, found, CANDIDATES_MAX);

    if (!count)
        return 0;

    uintptr_t xref = 0;

    return collect_xrefs(found, count, &xref, 1) ? xref : 0;
}

uintptr_t function_start(uintptr_t address, size_t max_back)
{
    if (!in_exec(address, 1))
        return 0;

    const uintptr_t lowest = g_execStart + 1;
    uintptr_t floor = address > max_back ? address - max_back : 0;

    if (floor < lowest)
        floor = lowest;

    uintptr_t fallback = 0;

    for (uintptr_t at = address; at >= floor; --at)
    {
        if (!in_exec(at - 1, 5))
            return fallback;

        const uint8_t* code = (const uint8_t*)at;
        const uint8_t previous = code[-1];

        if (code[0] == 0x55 && code[1] == 0x48 && ((code[2] == 0x89 && code[3] == 0xE5) || (code[2] == 0x8B && code[3] == 0xEC)))
            return at;

        if (!fallback && (previous == OP_INT3 || previous == OP_NOP) && code[0] == 0x48 && (code[1] == 0x83 || code[1] == 0x81) && code[2] == 0xEC)
            fallback = at;
    }

    return fallback;
}

uintptr_t call_target(uintptr_t instruction)
{
    if (!in_exec(instruction, CALL_LENGTH))
        return 0;

    const uint8_t* code = (const uint8_t*)instruction;

    if (code[0] != OP_CALL && code[0] != OP_JMP)
        return 0;

    int32_t relative;
    memcpy(&relative, code + 1, sizeof(relative));

    const uintptr_t target = instruction + CALL_LENGTH + (uintptr_t)(int64_t)relative;

    return in_exec(target, 1) ? target : 0;
}

uintptr_t callee_after_string(const char* text, size_t window)
{
    const uintptr_t xref = scan_string_xref(text, true);

    if (!xref)
        return 0;

    for (size_t i = 0; i < window; ++i)
    {
        if (!in_exec(xref + i, CALL_LENGTH))
            return 0;

        if (*(const uint8_t*)(xref + i) != OP_CALL)
            continue;

        const uintptr_t target = call_target(xref + i);

        if (target)
            return target;
    }

    return 0;
}

uintptr_t tail_callee(uintptr_t function, size_t max_length, size_t near_window)
{
    if (!in_exec(function, 1))
        return 0;

    callee_t callees[CALLEES_MAX];
    int count = 0;

    for (size_t i = 0; i < max_length;)
    {
        const uintptr_t at = function + i;

        if (!in_exec(at, CALL_LENGTH))
            break;

        const uint8_t opcode = *(const uint8_t*)at;

        if (opcode != OP_CALL && opcode != OP_JMP)
        {
            ++i;
            continue;
        }

        const uintptr_t target = call_target(at);

        if (target && function_start(target) != function)
        {
            const bool returns_next = in_exec(at + CALL_LENGTH, 1) && *(const uint8_t*)(at + CALL_LENGTH) == OP_RET;

            count = note_callee(callees, count, target, opcode == OP_JMP || returns_next);
        }

        i += CALL_LENGTH;
    }

    if (!count)
        return 0;

    uintptr_t nearest = 0;
    uint64_t closest = near_window;

    for (int i = 0; i < count; ++i)
    {
        const uint64_t gap = absolute_gap(callees[i].target, function);

        if (gap < closest)
        {
            closest = gap;
            nearest = callees[i].target;
        }
    }

    if (nearest)
        return nearest;

    for (int i = 0; i < count; ++i)
        if (callees[i].calls > 1 && callees[i].tail)
            return callees[i].target;

    for (int i = 0; i < count; ++i)
        if (callees[i].tail)
            return callees[i].target;

    int most = 0;
    uintptr_t busiest = 0;

    for (int i = 0; i < count; ++i)
    {
        if (callees[i].calls > most)
        {
            most = callees[i].calls;
            busiest = callees[i].target;
        }
    }

    return busiest;
}

uintptr_t first_callee(uintptr_t function, size_t max_length)
{
    if (!in_exec(function, 1))
        return 0;

    for (size_t i = 0; i < max_length; ++i)
    {
        const uintptr_t at = function + i;

        if (!in_exec(at, CALL_LENGTH))
            break;

        const uint8_t opcode = *(const uint8_t*)at;

        if (opcode != OP_CALL && opcode != OP_JMP)
            continue;

        const uintptr_t target = call_target(at);

        if (target && target != function)
            return target;
    }

    return 0;
}
