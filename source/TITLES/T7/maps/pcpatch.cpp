#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/pcpatch.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>

static constexpr size_t HEADER_SIZE = 0x248;
static constexpr size_t FD_RECORD = 2 * HEADER_SIZE;
static constexpr size_t FD_RECORD_SIZE = 0x28;
static constexpr size_t HEADER_ZONE_SIZE = 0x90;
static constexpr size_t HEADER_EXTERNAL_END = 0xA0;
static constexpr size_t HEADER_BLOCK_SIZES = 0xA8;
static constexpr size_t HEADER_BLOCKS_BYTES = 10 * sizeof(uint64_t);
static constexpr char FASTFILE_EXT[] = ".ff";
static constexpr char PATCH_EXT[] = ".fd";
static constexpr uint8_t VCDIFF_MAGIC[4] = { 0xD6, 0xC3, 0xC4, 0x00 };
static constexpr size_t DELTA_START = 1 << 20;
static constexpr size_t SECTION_CACHE_BYTES = 256ull << 20;
static constexpr size_t DELTA_GROWTH = 2;
static constexpr int VARINT_BYTES = 10;
static constexpr int NEAR_SLOTS = 4;
static constexpr int SAME_SLOTS = 768;
static constexpr int MODE_SELF = 0;
static constexpr int MODE_HERE = 1;
static constexpr int MODE_NEAR_FIRST = 2;
static constexpr int MODE_SAME_FIRST = 6;
static constexpr int MODES = 9;
static constexpr uint8_t WINDOW_SOURCE = 1;
static constexpr uint8_t WINDOW_TARGET = 2;
static constexpr uint8_t WINDOW_SEGMENTS = 3;
static constexpr uint8_t WINDOW_ADLER = 8;
static constexpr uint8_t WINDOW_EXTRA = 4;

enum vcdiff_op_t : uint8_t
{
    OP_NOOP,
    OP_ADD,
    OP_RUN,
    OP_COPY,
};

struct vcdiff_half_t
{
    uint8_t op;
    uint8_t size;
    uint8_t mode;
};

struct vcdiff_entry_t
{
    vcdiff_half_t first;
    vcdiff_half_t second;
};

static vcdiff_entry_t g_table[256];
static bool g_table_ready;

static void build_table()
{
    if (g_table_ready)
        return;

    int n = 0;

    g_table[n++] = { { OP_RUN, 0, 0 }, { OP_NOOP, 0, 0 } };

    for (int size = 0; size <= 17; ++size)
        g_table[n++] = { { OP_ADD, (uint8_t)size, 0 }, { OP_NOOP, 0, 0 } };

    for (int mode = 0; mode < MODES; ++mode)
    {
        g_table[n++] = { { OP_COPY, 0, (uint8_t)mode }, { OP_NOOP, 0, 0 } };

        for (int size = 4; size <= 18; ++size)
            g_table[n++] = { { OP_COPY, (uint8_t)size, (uint8_t)mode }, { OP_NOOP, 0, 0 } };
    }

    for (int mode = 0; mode < MODE_SAME_FIRST; ++mode)
        for (int add = 1; add <= 4; ++add)
            for (int copy = 4; copy <= 6; ++copy)
                g_table[n++] = { { OP_ADD, (uint8_t)add, 0 }, { OP_COPY, (uint8_t)copy, (uint8_t)mode } };

    for (int mode = MODE_SAME_FIRST; mode < MODES; ++mode)
        for (int add = 1; add <= 4; ++add)
            g_table[n++] = { { OP_ADD, (uint8_t)add, 0 }, { OP_COPY, 4, (uint8_t)mode } };

    for (int mode = 0; mode < MODES; ++mode)
        g_table[n++] = { { OP_COPY, 4, (uint8_t)mode }, { OP_ADD, 1, 0 } };

    g_table_ready = n == 256;
}

static bool fail(char* error, size_t size, const char* format, ...) __attribute__((format(printf, 3, 4)));

static bool fail(char* error, size_t size, const char* format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(error, size, format, args);
    va_end(args);

    return false;
}

static bool varint(const uint8_t* data, size_t end, size_t* at, uint64_t* value)
{
    uint64_t v = 0;

    for (int i = 0; i < VARINT_BYTES && *at < end; ++i)
    {
        const uint8_t c = data[(*at)++];

        v = (v << 7) | (c & 0x7F);

        if (c < 0x80)
        {
            *value = v;
            return true;
        }
    }

    return false;
}

struct cached_section_t
{
    uint64_t base;
    size_t   length;
    uint8_t* data;
    uint64_t used;
};

struct source_t
{
    zone_sections_t*  sections;
    cached_section_t* known;
    uint32_t          known_count;
    uint32_t          capacity_count;
    bool              ended;
    uint64_t          known_end;
    size_t            cached_bytes;
    uint64_t          clock;
};

static void evict(source_t* source, uint32_t keep_first, uint32_t keep_last)
{
    while (source->cached_bytes > SECTION_CACHE_BYTES)
    {
        int oldest = -1;

        for (uint32_t i = 0; i < source->known_count; ++i)
            if (source->known[i].data && (i < keep_first || i > keep_last) && (oldest < 0 || source->known[i].used < source->known[oldest].used))
                oldest = (int)i;

        if (oldest < 0)
            return;

        codx_free(source->known[oldest].data);
        source->known[oldest].data = nullptr;
        source->cached_bytes -= source->known[oldest].length;
    }
}

static bool learn_section(source_t* source, char* error, size_t error_size)
{
    if (source->known_count == source->capacity_count)
    {
        const uint32_t wanted = source->capacity_count ? source->capacity_count * 2 : 64;
        cached_section_t* const grown = (cached_section_t*)codx_realloc(source->known, sizeof(cached_section_t) * wanted);

        if (!grown)
            return fail(error, error_size, "out of memory for the section list");

        source->known = grown;
        source->capacity_count = wanted;
    }

    cached_section_t& c = source->known[source->known_count];
    bool last = false;

    if (!t7_zone_sections_unpack(source->sections, source->known_count, &c.data, &c.length, &last))
        return fail(error, error_size, "section %u of the PC zone could not be read", source->known_count);

    c.base = source->known_end;
    c.used = ++source->clock;
    source->known_end += c.length;
    source->cached_bytes += c.length;
    source->ended = last || source->known_count + 1 >= t7_zone_sections_count(source->sections);
    ++source->known_count;

    return true;
}

static const uint8_t* section_data(source_t* source, uint32_t index, char* error, size_t error_size)
{
    cached_section_t& c = source->known[index];

    if (!c.data && c.length)
    {
        bool last = false;
        size_t length = 0;

        if (!t7_zone_sections_unpack(source->sections, index, &c.data, &length, &last) || length != c.length)
        {
            codx_free(c.data);
            c.data = nullptr;
            fail(error, error_size, "section %u of the PC zone could not be read again", index);
            return nullptr;
        }

        source->cached_bytes += c.length;
    }

    c.used = ++source->clock;

    return c.data;
}

static uint32_t section_of(const source_t* source, uint64_t at)
{
    uint32_t low = 0;
    uint32_t high = source->known_count;

    while (high - low > 1)
    {
        const uint32_t middle = (low + high) / 2;

        if (source->known[middle].base <= at)
            low = middle;
        else
            high = middle;
    }

    return low;
}

static bool source_prepare(source_t* source, uint64_t at, uint64_t size, char* error, size_t error_size)
{
    while (source->known_end < at + size && !source->ended)
    {
        if (!learn_section(source, error, error_size))
            return false;

        evict(source, source->known_count - 1, source->known_count - 1);
    }

    if (source->known_end < at + size || !source->known_count)
        return fail(error, error_size, "a window reads past the PC zone");

    return true;
}

static bool source_copy(source_t* source, uint64_t at, uint64_t size, uint8_t* out, char* error, size_t error_size)
{
    uint64_t done = 0;

    while (done < size)
    {
        const uint32_t index = section_of(source, at + done);
        const uint8_t* const data = section_data(source, index, error, error_size);
        const cached_section_t& c = source->known[index];

        if (!data || at + done < c.base || at + done >= c.base + c.length)
            return fail(error, error_size, "a copy reads outside the PC zone sections");

        const uint64_t from = at + done - c.base;
        const uint64_t take = c.length - from < size - done ? c.length - from : size - done;

        memcpy(out + done, data + from, (size_t)take);
        done += take;
        evict(source, index, index);
    }

    return true;
}

static void close_source(source_t* source)
{
    for (uint32_t i = 0; i < source->known_count; ++i)
        codx_free(source->known[i].data);

    codx_free(source->known);
    t7_zone_sections_close(source->sections);
}

static bool decode(const uint8_t* delta, size_t delta_size, source_t* source, uint64_t source_size, uint8_t* out, uint64_t out_size, char* error,
    size_t error_size)
{
    if (delta_size < 5 || memcmp(delta, VCDIFF_MAGIC, sizeof(VCDIFF_MAGIC)) || (delta[4] & 3))
        return fail(error, error_size, "the delta is not plain VCDIFF");

    size_t p = 5;
    uint64_t produced = 0;

    while (p < delta_size)
    {
        const uint8_t indicator = delta[p++];
        const uint8_t segments = indicator & WINDOW_SEGMENTS;
        uint64_t seg_size = 0;
        uint64_t seg_pos = 0;
        uint64_t skip = 0;

        if (segments == WINDOW_SEGMENTS)
            return fail(error, error_size, "a window has both source and target segments");

        if (segments && (!varint(delta, delta_size, &p, &seg_size) || !varint(delta, delta_size, &p, &seg_pos)))
            return fail(error, error_size, "a window segment does not parse");

        if (segments == WINDOW_SOURCE && (indicator & WINDOW_EXTRA) && !varint(delta, delta_size, &p, &skip))
            return fail(error, error_size, "a window extra field does not parse");

        uint64_t delta_length = 0;
        uint64_t target_length = 0;
        uint64_t data_length = 0;
        uint64_t inst_length = 0;
        uint64_t addr_length = 0;

        if (!varint(delta, delta_size, &p, &delta_length))
            return fail(error, error_size, "a window length does not parse");

        const size_t delta_start = p;

        if (!varint(delta, delta_size, &p, &target_length) || p >= delta_size)
            return fail(error, error_size, "a window target length does not parse");

        if (delta[p++])
            return fail(error, error_size, "a window compresses its sections");

        if (!varint(delta, delta_size, &p, &data_length) || !varint(delta, delta_size, &p, &inst_length) || !varint(delta, delta_size, &p, &addr_length))
            return fail(error, error_size, "a window section length does not parse");

        size_t data = p;
        size_t inst = data + (size_t)data_length;
        size_t addr = inst + (size_t)inst_length;
        const size_t inst_end = addr;
        const size_t addr_end = addr + (size_t)addr_length;

        if (addr_end != delta_start + delta_length || addr_end > delta_size)
            return fail(error, error_size, "a window's sections do not add up");

        if (produced + target_length > out_size)
            return fail(error, error_size, "the delta writes past the patched size");

        const uint8_t* segment = nullptr;

        if (segments == WINDOW_SOURCE)
        {
            if (seg_pos + seg_size > source_size)
                return fail(error, error_size, "a window reads past the PC zone");

            if (!source_prepare(source, seg_pos, seg_size, error, error_size))
                return false;
        }
        else if (segments == WINDOW_TARGET)
        {
            if (seg_pos + seg_size > produced)
                return fail(error, error_size, "a window reads output not written yet");

            segment = out + seg_pos;
        }

        uint8_t* const base = out + produced;
        uint64_t t = 0;
        uint64_t near_slot[NEAR_SLOTS] = {};
        uint64_t same_slot[SAME_SLOTS] = {};
        int next_near = 0;

        while (inst < inst_end)
        {
            const vcdiff_entry_t& entry = g_table[delta[inst++]];
            const vcdiff_half_t halves[2] = { entry.first, entry.second };

            for (const vcdiff_half_t& half : halves)
            {
                if (half.op == OP_NOOP)
                    continue;

                uint64_t n = half.size;

                if (!n && !varint(delta, inst_end, &inst, &n))
                    return fail(error, error_size, "an instruction size does not parse");

                if (t + n > target_length)
                    return fail(error, error_size, "an instruction writes past its window");

                if (half.op == OP_ADD)
                {
                    if (data + n > inst)
                        return fail(error, error_size, "an add reads past the data section");

                    memcpy(base + t, delta + data, (size_t)n);
                    data += (size_t)n;
                }
                else if (half.op == OP_RUN)
                {
                    if (data >= inst)
                        return fail(error, error_size, "a run reads past the data section");

                    memset(base + t, delta[data++], (size_t)n);
                }
                else
                {
                    const uint64_t here = seg_size + t;
                    uint64_t address = 0;
                    uint64_t v = 0;

                    if (half.mode == MODE_SELF)
                    {
                        if (!varint(delta, addr_end, &addr, &address))
                            return fail(error, error_size, "a copy address does not parse");
                    }
                    else if (half.mode == MODE_HERE)
                    {
                        if (!varint(delta, addr_end, &addr, &v) || v > here)
                            return fail(error, error_size, "a copy address does not parse");

                        address = here - v;
                    }
                    else if (half.mode < MODE_SAME_FIRST)
                    {
                        if (!varint(delta, addr_end, &addr, &v))
                            return fail(error, error_size, "a copy address does not parse");

                        address = near_slot[half.mode - MODE_NEAR_FIRST] + v;
                    }
                    else
                    {
                        if (addr >= addr_end)
                            return fail(error, error_size, "a copy address does not parse");

                        address = same_slot[(half.mode - MODE_SAME_FIRST) * 256 + delta[addr++]];
                    }

                    near_slot[next_near] = address;
                    next_near = (next_near + 1) % NEAR_SLOTS;
                    same_slot[address % SAME_SLOTS] = address;

                    if (address < seg_size)
                    {
                        if (address + n > seg_size)
                            return fail(error, error_size, "a copy reads past its segment");

                        if (segments == WINDOW_SOURCE)
                        {
                            if (!source_copy(source, seg_pos + address, n, base + t, error, error_size))
                                return false;
                        }
                        else
                        {
                            memcpy(base + t, segment + address, (size_t)n);
                        }
                    }
                    else
                    {
                        const uint64_t start = address - seg_size;

                        if (start >= t)
                            return fail(error, error_size, "a copy reads output not written yet");

                        const uint64_t span = t - start;
                        uint64_t copied = 0;

                        while (copied < n)
                        {
                            const uint64_t chunk = n - copied < span ? n - copied : span;

                            memcpy(base + t + copied, base + start + copied, (size_t)chunk);
                            copied += chunk;
                        }
                    }
                }

                t += n;
            }
        }

        if (t != target_length)
            return fail(error, error_size, "a window decoded %llu of %llu bytes", (unsigned long long)t, (unsigned long long)target_length);

        p = addr_end + ((indicator & WINDOW_ADLER) ? 4 : 0);
        produced += target_length;
    }

    if (produced != out_size)
        return fail(error, error_size, "the delta produced %llu bytes, the patched header declares %llu", (unsigned long long)produced,
            (unsigned long long)out_size);

    return true;
}

static bool read_file(const char* path, uint64_t offset, uint8_t* out, size_t size)
{
    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
        return false;

    size_t done = 0;

    while (done < size)
    {
        const ssize_t got = sceKernelPread(fd, out + done, size - done, (off_t)(offset + done));

        if (got <= 0)
            break;

        done += (size_t)got;
    }

    sceKernelClose(fd);

    return done == size;
}

static uint8_t* inflate_delta(const char* path, uint64_t offset, size_t* size)
{
    zone_inflate_t* const z = t7_zone_inflate_open(path, offset);

    if (!z)
        return nullptr;

    size_t capacity = DELTA_START;
    size_t used = 0;
    uint8_t* buffer = (uint8_t*)codx_malloc(capacity);

    while (buffer)
    {
        const size_t got = t7_zone_inflate_read(z, buffer + used, capacity - used);

        used += got;

        if (t7_zone_inflate_failed(z))
        {
            codx_free(buffer);
            buffer = nullptr;
            break;
        }

        if (used < capacity)
            break;

        uint8_t* const grown = (uint8_t*)codx_realloc(buffer, capacity * DELTA_GROWTH);

        if (!grown)
        {
            codx_free(buffer);
            buffer = nullptr;
            break;
        }

        buffer = grown;
        capacity *= DELTA_GROWTH;
    }

    t7_zone_inflate_close(z);
    *size = used;

    return buffer;
}

bool t7_pcpatch_path(const char* zone_path, char* out, size_t size)
{
    const size_t length = strlen(zone_path);
    const size_t ext = sizeof(FASTFILE_EXT) - 1;

    if (length <= ext || strcasecmp(zone_path + length - ext, FASTFILE_EXT) || length + 1 > size)
        return false;

    memcpy(out, zone_path, length - ext);
    memcpy(out + length - ext, PATCH_EXT, sizeof(PATCH_EXT));

    SceKernelStat st;

    return sceKernelStat(out, &st) == SCE_OK && (uint64_t)st.st_size > FD_RECORD + FD_RECORD_SIZE;
}

static pcpatch_result_t read_record(const char* zone_path, const uint8_t* header, char* path, size_t path_size, uint8_t* record, char* error,
    size_t error_size)
{
    if (!t7_pcpatch_path(zone_path, path, path_size))
        return PCPATCH_NONE;

    if (!read_file(path, 0, record, FD_RECORD + FD_RECORD_SIZE))
    {
        fail(error, error_size, "%s could not be read", path);
        return PCPATCH_FAILED;
    }

    return memcmp(record + HEADER_SIZE, header, HEADER_SIZE) ? PCPATCH_OTHER_BASE : PCPATCH_APPLIED;
}

pcpatch_result_t t7_pcpatch_size(const char* zone_path, const uint8_t* header, uint64_t* patched_size, char* error, size_t error_size)
{
    char path[512];
    uint8_t record[FD_RECORD + FD_RECORD_SIZE];
    const pcpatch_result_t found = read_record(zone_path, header, path, sizeof(path), record, error, error_size);

    if (found == PCPATCH_APPLIED)
        memcpy(patched_size, record + HEADER_ZONE_SIZE, sizeof(*patched_size));

    return found;
}

pcpatch_result_t t7_pcpatch_read(const char* zone_path, uint8_t* header, uint8_t** zone, uint64_t* patched_size, char* error, size_t error_size)
{
    char path[512];
    uint8_t record[FD_RECORD + FD_RECORD_SIZE];
    const pcpatch_result_t found = read_record(zone_path, header, path, sizeof(path), record, error, error_size);

    if (found != PCPATCH_APPLIED)
        return found;

    build_table();

    if (!g_table_ready)
    {
        fail(error, error_size, "the VCDIFF code table did not build");
        return PCPATCH_FAILED;
    }

    uint64_t delta_at = 0;
    uint64_t size = 0;
    uint64_t source_size = 0;

    memcpy(&delta_at, record + FD_RECORD, sizeof(delta_at));
    memcpy(&size, record + HEADER_ZONE_SIZE, sizeof(size));
    memcpy(&source_size, header + HEADER_ZONE_SIZE, sizeof(source_size));

    size_t delta_size = 0;
    uint8_t* const delta = inflate_delta(path, delta_at, &delta_size);

    if (!delta)
    {
        fail(error, error_size, "the delta in %s could not be unpacked", path);
        return PCPATCH_FAILED;
    }

    uint8_t* const out = (uint8_t*)codx_malloc(size ? (size_t)size : 1);
    source_t source = {};

    source.sections = t7_zone_sections_open(zone_path);

    if (!source.sections)
    {
        fail(error, error_size, "the PC zone %s could not be opened by sections", zone_path);
        codx_free(out);
        codx_free(delta);
        return PCPATCH_FAILED;
    }

    if (!out)
    {
        fail(error, error_size, "out of memory for the %.1f MB patched zone", (double)size / (1024.0 * 1024.0));
        close_source(&source);
        codx_free(delta);
        return PCPATCH_FAILED;
    }

    const bool ok = decode(delta, delta_size, &source, source_size, out, size, error, error_size);

    close_source(&source);
    codx_free(delta);

    if (!ok)
    {
        codx_free(out);
        return PCPATCH_FAILED;
    }

    *zone = out;
    *patched_size = size;
    memcpy(header + HEADER_ZONE_SIZE, record + HEADER_ZONE_SIZE, HEADER_EXTERNAL_END - HEADER_ZONE_SIZE);
    memcpy(header + HEADER_BLOCK_SIZES, record + HEADER_BLOCK_SIZES, HEADER_BLOCKS_BYTES);

    return PCPATCH_APPLIED;
}
