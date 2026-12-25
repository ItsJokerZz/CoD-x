#include "TITLES/T7/includes.hpp"
#include "SHARED/memory/arena.hpp"

static constexpr size_t PATCH_HEADER = 1208;
static constexpr size_t PATCH_HEADER_SIZE_AT = 0x490;
static constexpr size_t PATCH_COMPRESSION_AT = 13;
static constexpr uint8_t PATCH_ZLIB = 6;
static constexpr uint8_t DELTA_MAGIC[3] = { 0xD6, 0xC3, 0xC4 };
static constexpr uint8_t DELTA_HEADER_ALLOWED = 0x0C;
static constexpr size_t DELTA_HEADER = 5;
static constexpr uint8_t WINDOW_SOURCE = 1;
static constexpr uint8_t WINDOW_TARGET = 2;
static constexpr uint8_t WINDOW_READ_AT = 4;
static constexpr uint8_t WINDOW_CHECKSUM = 8;
static constexpr size_t CHECKSUM_BYTES = 4;
static constexpr size_t PEEK_BYTES = 16;
static constexpr size_t DELTA_BUFFER = 4u * 1024 * 1024;
static constexpr int SOURCE_CACHE_BLOCKS = 16;
static constexpr uint32_t OPS_GROW = 65536;
static constexpr int NEAR_SLOTS = 4;
static constexpr int SAME_SLOTS = 3 * 256;

enum op_kind_t : uint8_t
{
    OP_NONE,
    OP_ADD,
    OP_RUN,
    OP_COPY,
    OP_TARGET,
};

struct code_half_t
{
    uint8_t kind;
    uint8_t size;
    uint8_t mode;
};

struct code_t
{
    code_half_t half[2];
};

struct op_t
{
    uint8_t  kind;
    uint32_t at;
    uint32_t size;
    uint64_t from;
};

struct delta_reader_t
{
    zone_inflate_t* inflater;
    uint8_t*        buffer;
    size_t          capacity;
    size_t          start;
    size_t          end;
};

static code_t g_codes[256] = {};
static bool g_codes_built = false;

static void build_codes()
{
    if (g_codes_built)
        return;

    int n = 0;

    g_codes[n++] = { { { OP_RUN, 0, 0 }, { OP_NONE, 0, 0 } } };
    g_codes[n++] = { { { OP_ADD, 0, 0 }, { OP_NONE, 0, 0 } } };

    for (int size = 1; size <= 17; ++size)
        g_codes[n++] = { { { OP_ADD, (uint8_t)size, 0 }, { OP_NONE, 0, 0 } } };

    for (int mode = 0; mode < 9; ++mode)
    {
        g_codes[n++] = { { { OP_COPY, 0, (uint8_t)mode }, { OP_NONE, 0, 0 } } };

        for (int size = 4; size <= 18; ++size)
            g_codes[n++] = { { { OP_COPY, (uint8_t)size, (uint8_t)mode }, { OP_NONE, 0, 0 } } };
    }

    for (int mode = 0; mode < 6; ++mode)
        for (int add = 1; add <= 4; ++add)
            for (int copy = 4; copy <= 6; ++copy)
                g_codes[n++] = { { { OP_ADD, (uint8_t)add, 0 }, { OP_COPY, (uint8_t)copy, (uint8_t)mode } } };

    for (int mode = 6; mode < 9; ++mode)
        for (int add = 1; add <= 4; ++add)
            g_codes[n++] = { { { OP_ADD, (uint8_t)add, 0 }, { OP_COPY, 4, (uint8_t)mode } } };

    for (int mode = 0; mode < 9; ++mode)
        g_codes[n++] = { { { OP_COPY, 4, (uint8_t)mode }, { OP_ADD, 1, 0 } } };

    g_codes_built = n == 256;
}

static bool fail(char* error, size_t error_size, const char* format, ...) __attribute__((format(printf, 3, 4)));

static bool fail(char* error, size_t error_size, const char* format, ...)
{
    if (error && error_size && !error[0])
    {
        va_list arguments;
        va_start(arguments, format);
        vsnprintf(error, error_size, format, arguments);
        va_end(arguments);
    }

    return false;
}

static bool reader_fill(delta_reader_t* r, size_t want)
{
    if (r->end - r->start >= want)
        return true;

    if (r->start)
    {
        memmove(r->buffer, r->buffer + r->start, r->end - r->start);
        r->end -= r->start;
        r->start = 0;
    }

    if (want > r->capacity)
    {
        uint8_t* const grown = (uint8_t*)codx_realloc(r->buffer, want);

        if (!grown)
            return false;

        r->buffer = grown;
        r->capacity = want;
    }

    while (r->end < want)
    {
        const size_t got = t7_zone_inflate_read(r->inflater, r->buffer + r->end, r->capacity - r->end);

        if (!got)
            return false;

        r->end += got;
    }

    return true;
}

static bool reader_skip(delta_reader_t* r, size_t size)
{
    const size_t buffered = r->end - r->start;

    if (size <= buffered)
    {
        r->start += size;
        return true;
    }

    size -= buffered;
    r->start = 0;
    r->end = 0;

    while (size)
    {
        const size_t want = size < r->capacity ? size : r->capacity;
        const size_t got = t7_zone_inflate_read(r->inflater, r->buffer, want);

        if (!got)
            return false;

        size -= got;
    }

    return true;
}

static bool reader_byte(delta_reader_t* r, uint8_t* out)
{
    if (!reader_fill(r, 1))
        return false;

    *out = r->buffer[r->start++];
    return true;
}

static bool reader_varint(delta_reader_t* r, uint64_t* out)
{
    uint64_t value = 0;

    for (int i = 0; i < 10; ++i)
    {
        uint8_t byte;

        if (!reader_byte(r, &byte))
            return false;

        value = (value << 7) | (byte & 0x7F);

        if (!(byte & 0x80))
        {
            *out = value;
            return true;
        }
    }

    return false;
}

static bool varint_at(const uint8_t* data, size_t size, size_t* at, uint64_t* out)
{
    uint64_t value = 0;

    for (int i = 0; i < 10 && *at < size; ++i)
    {
        const uint8_t byte = data[(*at)++];

        value = (value << 7) | (byte & 0x7F);

        if (!(byte & 0x80))
        {
            *out = value;
            return true;
        }
    }

    return false;
}

static bool overlaps(const zone_patch_range_t* ranges, int count, uint64_t start, uint64_t end)
{
    for (int i = 0; i < count; ++i)
        if (ranges[i].offset < end && ranges[i].offset + ranges[i].size > start)
            return true;

    return false;
}

static bool any_needed(const uint8_t* needed, uint32_t at, uint32_t size)
{
    for (uint32_t n = 0; n < size; ++n)
        if (needed[at + n])
            return true;

    return false;
}

struct window_t
{
    const uint8_t*            body;
    size_t                    body_size;
    uint64_t                  source_size;
    uint64_t                  source_at;
    uint64_t                  target_at;
    zone_reader_t*            source;
    const zone_patch_range_t* ranges;
    int                       count;
    char*                     error;
    size_t                    error_size;
};

static bool decode_ops(const window_t& w, const uint8_t* data, size_t data_size, const uint8_t* inst, size_t inst_size, const uint8_t* addr, size_t addr_size,
    uint64_t target_size, op_t** ops_out, uint32_t* count_out)
{
    uint64_t near[NEAR_SLOTS] = {};
    uint64_t same[SAME_SLOTS] = {};
    int next_near = 0;
    size_t d = 0;
    size_t k = 0;
    size_t a = 0;
    uint64_t t = 0;
    op_t* ops = nullptr;
    uint32_t count = 0;
    uint32_t capacity = 0;

    bool bad = false;

    while (k < inst_size && !bad)
    {
        const code_t& code = g_codes[inst[k++]];

        for (const code_half_t& half : code.half)
        {
            if (half.kind == OP_NONE)
                continue;

            uint64_t size = half.size;

            if ((!size && !varint_at(inst, inst_size, &k, &size)) || t + size > target_size)
            {
                bad = true;
                break;
            }

            if (count == capacity)
            {
                op_t* const grown = (op_t*)codx_realloc(ops, (size_t)(capacity + OPS_GROW) * sizeof(op_t));

                if (!grown)
                {
                    codx_free(ops);
                    return fail(w.error, w.error_size, "out of memory for the delta instructions");
                }

                ops = grown;
                capacity += OPS_GROW;
            }

            op_t& op = ops[count++];

            op.kind = half.kind;
            op.at = (uint32_t)t;
            op.size = (uint32_t)size;
            op.from = 0;

            if (half.kind == OP_ADD)
            {
                if (d + size > data_size)
                {
                    bad = true;
                    break;
                }

                op.from = d;
                d += size;
            }
            else if (half.kind == OP_RUN)
            {
                if (d >= data_size)
                {
                    bad = true;
                    break;
                }

                op.from = d;
                d += 1;
            }
            else
            {
                const uint64_t here = w.source_size + t;
                uint64_t address = 0;
                uint64_t value = 0;

                if (half.mode == 0)
                {
                    if (!varint_at(addr, addr_size, &a, &address))
                    {
                        bad = true;
                        break;
                    }
                }
                else if (half.mode == 1)
                {
                    if (!varint_at(addr, addr_size, &a, &value) || value > here)
                    {
                        bad = true;
                        break;
                    }

                    address = here - value;
                }
                else if (half.mode < 2 + NEAR_SLOTS)
                {
                    if (!varint_at(addr, addr_size, &a, &value))
                    {
                        bad = true;
                        break;
                    }

                    address = near[half.mode - 2] + value;
                }
                else
                {
                    if (a >= addr_size)
                    {
                        bad = true;
                        break;
                    }

                    address = same[(half.mode - 2 - NEAR_SLOTS) * 256 + addr[a++]];
                }

                near[next_near] = address;
                next_near = (next_near + 1) % NEAR_SLOTS;
                same[address % SAME_SLOTS] = address;

                if (address < w.source_size)
                {
                    if (address + size > w.source_size)
                    {
                        bad = true;
                        break;
                    }

                    op.from = w.source_at + address;
                }
                else
                {
                    if (address - w.source_size >= t)
                    {
                        bad = true;
                        break;
                    }

                    op.kind = OP_TARGET;
                    op.from = address - w.source_size;
                }
            }

            t += size;
        }
    }

    if (bad || k < inst_size || t != target_size)
    {
        codx_free(ops);
        return fail(w.error, w.error_size, "the delta instructions do not decode (window at %llu)", (unsigned long long)w.target_at);
    }

    *ops_out = ops;
    *count_out = count;

    return true;
}

static bool decode_window(const window_t& w)
{
    size_t at = 0;
    uint64_t target_size = 0;
    uint64_t data_size = 0;
    uint64_t inst_size = 0;
    uint64_t addr_size = 0;

    if (!varint_at(w.body, w.body_size, &at, &target_size) || at >= w.body_size || w.body[at++] != 0 || !varint_at(w.body, w.body_size, &at, &data_size) ||
        !varint_at(w.body, w.body_size, &at, &inst_size) || !varint_at(w.body, w.body_size, &at, &addr_size) || at + data_size + inst_size + addr_size > w.body_size ||
        target_size > UINT32_MAX)
        return fail(w.error, w.error_size, "a delta window header is damaged");

    const uint8_t* const data = w.body + at;
    const uint8_t* const inst = data + data_size;
    const uint8_t* const addr = inst + inst_size;
    op_t* ops = nullptr;
    uint32_t count = 0;

    if (!decode_ops(w, data, (size_t)data_size, inst, (size_t)inst_size, addr, (size_t)addr_size, target_size, &ops, &count))
        return false;

    uint8_t* const needed = (uint8_t*)codx_calloc((size_t)target_size, 1);
    uint8_t* const target = (uint8_t*)codx_malloc((size_t)target_size);
    bool ok = needed && target;

    if (!ok)
        fail(w.error, w.error_size, "out of memory for a %llu byte delta window", (unsigned long long)target_size);

    if (ok)
    {
        for (int i = 0; i < w.count; ++i)
        {
            const uint64_t start = w.ranges[i].offset > w.target_at ? w.ranges[i].offset : w.target_at;
            const uint64_t range_end = w.ranges[i].offset + w.ranges[i].size;
            const uint64_t window_end = w.target_at + target_size;
            const uint64_t end = range_end < window_end ? range_end : window_end;

            if (end > start)
                memset(needed + (start - w.target_at), 1, (size_t)(end - start));
        }

        for (uint32_t i = count; i--;)
        {
            const op_t& op = ops[i];

            if (op.kind != OP_TARGET)
                continue;

            for (uint32_t n = op.size; n--;)
                if (needed[op.at + n])
                    needed[op.from + n] = 1;
        }

        for (uint32_t i = 0; i < count && ok; ++i)
        {
            const op_t& op = ops[i];
            uint8_t* const out = target + op.at;

            if (op.kind == OP_ADD)
                memcpy(out, data + op.from, op.size);
            else if (op.kind == OP_RUN)
                memset(out, data[op.from], op.size);
            else if (op.kind == OP_COPY)
            {
                if (any_needed(needed, op.at, op.size))
                    ok = t7_zone_reader_read(w.source, op.from, op.size, out, w.error, w.error_size);
            }
            else
            {
                for (uint32_t n = 0; n < op.size; ++n)
                    out[n] = target[op.from + n];
            }
        }
    }

    if (ok)
    {
        for (int i = 0; i < w.count; ++i)
        {
            const zone_patch_range_t& range = w.ranges[i];
            const uint64_t start = range.offset > w.target_at ? range.offset : w.target_at;
            const uint64_t window_end = w.target_at + target_size;
            const uint64_t end = range.offset + range.size < window_end ? range.offset + range.size : window_end;

            if (end > start)
                memcpy(range.out + (start - range.offset), target + (start - w.target_at), (size_t)(end - start));
        }
    }

    codx_free(ops);
    codx_free(needed);
    codx_free(target);

    return ok;
}

static bool read_header(const char* fd_path, char* error, size_t error_size)
{
    uint8_t header[PATCH_HEADER];
    const int fd = sceKernelOpen(fd_path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
        return fail(error, error_size, "%s cannot be opened", fd_path);

    const ssize_t got = sceKernelPread(fd, header, sizeof(header), 0);

    sceKernelClose(fd);

    uint64_t header_size = 0;

    memcpy(&header_size, header + PATCH_HEADER_SIZE_AT, sizeof(header_size));

    if (got != (ssize_t)sizeof(header) || !t7_zone_header_magic(header) || header_size != PATCH_HEADER)
        return fail(error, error_size, "%s is not a fastfile update", fd_path);

    if (header[PATCH_COMPRESSION_AT] != PATCH_ZLIB)
        return fail(error, error_size, "%s uses compression %u, only zlib (6) is read", fd_path, header[PATCH_COMPRESSION_AT]);

    return true;
}

bool t7_zone_patch_read(const char* ff_path, const char* fd_path, const zone_patch_range_t* ranges, int count, char* error, size_t error_size)
{
    if (error && error_size)
        error[0] = 0;

    build_codes();

    if (!g_codes_built)
        return fail(error, error_size, "the delta code table could not be built");

    if (count <= 0)
        return true;

    if (!read_header(fd_path, error, error_size))
        return false;

    uint64_t last = 0;

    for (int i = 0; i < count; ++i)
        last = ranges[i].offset + ranges[i].size > last ? ranges[i].offset + ranges[i].size : last;

    delta_reader_t reader = {};

    reader.inflater = t7_zone_inflate_open(fd_path, PATCH_HEADER);
    reader.buffer = (uint8_t*)codx_malloc(DELTA_BUFFER);
    reader.capacity = DELTA_BUFFER;

    zone_reader_t* const source = t7_zone_reader_open(ff_path, SOURCE_CACHE_BLOCKS, error, error_size);
    bool ok = reader.inflater && reader.buffer && source;

    if (!ok)
        fail(error, error_size, "%s could not be opened for reading (out of memory?)", fd_path);

    if (ok && (!reader_fill(&reader, DELTA_HEADER) || memcmp(reader.buffer, DELTA_MAGIC, sizeof(DELTA_MAGIC)) || (reader.buffer[4] & ~DELTA_HEADER_ALLOWED)))
        ok = fail(error, error_size, "%s does not hold a delta this reader knows", fd_path);

    reader.start = DELTA_HEADER;

    uint64_t target = 0;

    while (ok && target < last)
    {
        uint8_t indicator = 0;
        uint64_t source_size = 0;
        uint64_t source_at = 0;
        uint64_t delta_size = 0;
        uint64_t unused = 0;

        if (!reader_byte(&reader, &indicator))
        {
            ok = fail(error, error_size, "%s ends before the pictures (at %llu of %llu)", fd_path, (unsigned long long)target, (unsigned long long)last);
            break;
        }

        if (indicator & WINDOW_TARGET)
        {
            ok = fail(error, error_size, "%s uses target windows, which this reader does not handle", fd_path);
            break;
        }

        if ((indicator & WINDOW_SOURCE) && (!reader_varint(&reader, &source_size) || !reader_varint(&reader, &source_at) ||
                                               ((indicator & WINDOW_READ_AT) && !reader_varint(&reader, &unused))))
        {
            ok = fail(error, error_size, "a window header in %s is cut off", fd_path);
            break;
        }

        if (!reader_varint(&reader, &delta_size))
        {
            ok = fail(error, error_size, "a window header in %s is cut off", fd_path);
            break;
        }

        const size_t body_size = (size_t)delta_size + ((indicator & WINDOW_CHECKSUM) ? CHECKSUM_BYTES : 0);
        const size_t peek = body_size < PEEK_BYTES ? body_size : PEEK_BYTES;
        uint64_t target_size = 0;
        size_t at = 0;

        if (!reader_fill(&reader, peek) || !varint_at(reader.buffer + reader.start, peek, &at, &target_size))
        {
            ok = fail(error, error_size, "a window in %s is cut off", fd_path);
            break;
        }

        if (overlaps(ranges, count, target, target + target_size))
        {
            if (!reader_fill(&reader, body_size))
            {
                ok = fail(error, error_size, "a %zu byte window in %s could not be read", body_size, fd_path);
                break;
            }

            const window_t window = { reader.buffer + reader.start, (size_t)delta_size, source_size, source_at, target, source, ranges, count, error, error_size };

            ok = decode_window(window);
        }

        if (ok && !reader_skip(&reader, body_size))
            ok = fail(error, error_size, "%s ends inside a window", fd_path);

        target += target_size;
    }

    t7_zone_reader_close(source);
    t7_zone_inflate_close(reader.inflater);
    codx_free(reader.buffer);

    return ok;
}
