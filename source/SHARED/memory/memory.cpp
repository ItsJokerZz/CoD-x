#include "includes.hpp"

#include <smmintrin.h>

static constexpr size_t TEXT_WINDOW = 64;


uint64_t get_base_address()
{
    static uint64_t cached = 0;
    if (cached)
        return cached;

    SceKernelVirtualQueryInfo info;
    void* address = nullptr;

    while (sceKernelVirtualQuery(address, SCE_KERNEL_VQ_FIND_NEXT, &info, sizeof(info)) >= 0)
    {
        uintptr_t s = (uintptr_t)info.start;
        uintptr_t e = (uintptr_t)info.end;

        if (e <= s)
            break;

        address = (void*)e;

        if (info.protection == 5 && !strcmp(info.name, "executable"))
        {
            cached = s;
            g_execStart = s;
            g_execEnd = e;
            g_moduleEnd = e;

            SceKernelVirtualQueryInfo next;
            uintptr_t probe = e;

            for (int hop = 0; hop < 16; ++hop)
            {
                if (sceKernelVirtualQuery((void*)probe, 0, &next, sizeof(next)) < 0)
                    break;

                uintptr_t ns = (uintptr_t)next.start;
                uintptr_t ne = (uintptr_t)next.end;

                if (ne <= ns)
                    break;
                if (ns > g_moduleEnd)
                    break;
                if ((next.protection & 1) == 0)
                    break;

                g_moduleEnd = ne;
                probe = ne;
            }

            return cached;
        }
    }

    return 0;
}

uintptr_t readable_end(uintptr_t address)
{
    SceKernelVirtualQueryInfo info;

    if (address < USER_ADDRESS_MIN || address >= USER_ADDRESS_END || sceKernelVirtualQuery((void*)address, 0, &info, sizeof(info)) < 0)
        return 0;

    const uintptr_t start = (uintptr_t)info.start;
    const uintptr_t end = (uintptr_t)info.end;

    if (address < start || address >= end || !(info.protection & SCE_KERNEL_PROT_CPU_READ))
        return 0;

    return end;
}

bool has_text(uintptr_t address, const char* text)
{
    const size_t length = strlen(text);
    const uintptr_t end = readable_end(address);

    if (!end)
        return false;

    size_t available = end - address;

    if (available > TEXT_WINDOW)
        available = TEXT_WINDOW;

    const char* chars = (const char*)address;

    for (size_t i = 0; i + length <= available && chars[i]; ++i)
        if (!memcmp(chars + i, text, length))
            return true;

    return false;
}

bool read_text(char* out, size_t size, uintptr_t address)
{
    if (!out || !size)
        return false;

    const uintptr_t end = address ? readable_end(address) : 0;
    size_t used = 0;

    for (; address + used < end && used + 1 < size; ++used)
    {
        const char c = ((const char*)address)[used];

        if (!c)
            break;

        out[used] = c == '\n' || c == '\r' ? ' ' : c;
    }

    out[used] = 0;

    return used > 0;
}

static constexpr uintptr_t MAP_NEAR_RANGE = 0x7FF00000;
static constexpr uintptr_t MAP_NEAR_STEP = 0x100000;
static constexpr uintptr_t MAP_NEAR_ALIGN = 0x10000;

bool valid_address(uint64_t address)
{
    return address >= USER_ADDRESS_MIN && address < USER_ADDRESS_END;
}

static bool region_allows(uintptr_t address, size_t size, int protection)
{
    if (!valid_address(address) || address + size < address)
        return false;

    const uintptr_t last = address + size;
    uintptr_t at = address;

    while (at < last)
    {
        SceKernelVirtualQueryInfo info;

        if (sceKernelVirtualQuery((void*)at, 0, &info, sizeof(info)) < 0)
            return false;

        const uintptr_t start = (uintptr_t)info.start;
        const uintptr_t end = (uintptr_t)info.end;

        if (at < start || end <= at || (info.protection & protection) != protection)
            return false;

        at = end;
    }

    return true;
}

bool readable(uintptr_t address, size_t size)
{
    return region_allows(address, size, SCE_KERNEL_PROT_CPU_READ);
}

bool writable(uintptr_t address, size_t size)
{
    return region_allows(address, size, SCE_KERNEL_PROT_CPU_WRITE);
}

bool unprotect(uintptr_t address, size_t size)
{
    return sceKernelMprotect((const void*)address, size, PROT_READ | PROT_WRITE | PROT_EXEC) == SCE_OK;
}

void* map_near(uintptr_t anchor, size_t size, int prot)
{
    const uintptr_t low = anchor > MAP_NEAR_RANGE ? anchor - MAP_NEAR_RANGE : USER_ADDRESS_MIN;
    const uintptr_t high = anchor + MAP_NEAR_RANGE - size;

    for (uintptr_t step = MAP_NEAR_STEP; step < MAP_NEAR_RANGE; step += MAP_NEAR_STEP)
    {
        for (int down = 0; down < 2; ++down)
        {
            const uintptr_t hint = down ? (anchor > step ? (anchor - step) & ~(MAP_NEAR_ALIGN - 1) : 0) : (anchor + step) & ~(MAP_NEAR_ALIGN - 1);

            if (hint < low || hint >= high)
                continue;

            void* mapped = nullptr;

            if (sceKernelMmap((void*)hint, size, prot, MAP_PRIVATE | MAP_ANON, -1, 0, &mapped) < 0 || !mapped || mapped == MAP_FAILED)
                continue;

            if ((uintptr_t)mapped >= low && (uintptr_t)mapped < high)
                return mapped;

            sceKernelMunmap(mapped, size);
        }
    }

    return nullptr;
}

bool pattern_parse(const char* text, pattern_t& pattern)
{
    pattern.size = 0;

    if (!text)
        return false;

    while (*text)
    {
        while (*text == ' ')
            ++text;

        if (!*text)
            break;

        if (pattern.size == PATTERN_MAX)
            return false;

        uint8_t byte = 0;
        uint8_t mask = 0xFF;

        if (text[0] == '?' && (text[1] == '?' || text[1] == ' ' || !text[1]))
        {
            mask = 0;
            text += text[1] == '?' ? 2 : 1;
        }
        else
        {
            const bool any_high = text[0] == '?';
            const bool any_low = text[1] == '?';
            const int high = any_high ? 0 : hex_digit(text[0]);
            const int low = any_low ? 0 : hex_digit(text[1]);

            if (high < 0 || low < 0)
                return false;

            byte = (uint8_t)(high << 4 | low);
            mask = (uint8_t)((any_high ? 0 : 0xF0) | (any_low ? 0 : 0x0F));
            text += 2;
        }

        if (*text && *text != ' ')
            return false;

        pattern.bytes[pattern.size] = byte;
        pattern.mask[pattern.size] = mask;
        ++pattern.size;
    }

    return pattern.size > 0;
}

bool pattern_match(uintptr_t address, const pattern_t& pattern)
{
    if (!pattern.size || !readable(address, pattern.size))
        return false;

    const uint8_t* code = (const uint8_t*)address;

    for (size_t i = 0; i < pattern.size; ++i)
        if ((code[i] ^ pattern.bytes[i]) & pattern.mask[i])
            return false;

    return true;
}

bool pattern_match(uintptr_t address, const char* text)
{
    pattern_t pattern;

    return pattern_parse(text, pattern) && pattern_match(address, pattern);
}

bool bytes_match(uintptr_t address, const void* expected, size_t size)
{
    return expected && size && readable(address, size) && !memcmp((const void*)address, expected, size);
}

size_t bytes_format(uintptr_t address, size_t size, char* out, size_t capacity)
{
    if (!out || !capacity)
        return 0;

    out[0] = 0;

    if (!readable(address, size))
        return str_copy(out, capacity, "unreadable");

    const uint8_t* bytes = (const uint8_t*)address;
    size_t length = 0;

    for (size_t i = 0; i < size && length + 4 <= capacity; ++i)
        length += (size_t)snprintf(out + length, capacity - length, i ? " %02X" : "%02X", bytes[i]);

    return length;
}

static constexpr size_t STREAM_LINE = 64;
static constexpr uintptr_t STREAM_ALIGN = 15;

void copy_from_gpu(void* destination, const void* source, size_t size)
{
    uint8_t* out = (uint8_t*)destination;
    const uint8_t* in = (const uint8_t*)source;

    if (((uintptr_t)in & STREAM_ALIGN) || ((uintptr_t)out & STREAM_ALIGN))
    {
        memcpy(out, in, size);
        return;
    }

    size_t lines = size / STREAM_LINE;

    while (lines--)
    {
        const __m128i a = _mm_stream_load_si128((__m128i*)in);
        const __m128i b = _mm_stream_load_si128((__m128i*)(in + 16));
        const __m128i c = _mm_stream_load_si128((__m128i*)(in + 32));
        const __m128i d = _mm_stream_load_si128((__m128i*)(in + 48));

        _mm_store_si128((__m128i*)out, a);
        _mm_store_si128((__m128i*)(out + 16), b);
        _mm_store_si128((__m128i*)(out + 32), c);
        _mm_store_si128((__m128i*)(out + 48), d);
        in += STREAM_LINE;
        out += STREAM_LINE;
    }

    memcpy(out, in, size % STREAM_LINE);
}
