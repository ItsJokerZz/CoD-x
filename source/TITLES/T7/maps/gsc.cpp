#include "TITLES/T7/maps/gsc.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint8_t GSC_VERSION = 0x1C;
static constexpr size_t HEADER_SIZE = 0x48;
static constexpr size_t CODE_START = 0x14;
static constexpr size_t CODE_SIZE = 0x30;
static constexpr size_t EXPORTS_OFFSET = 0x20;
static constexpr size_t EXPORT_COUNT = 0x3A;
static constexpr size_t IMPORTS_OFFSET = 0x24;
static constexpr size_t IMPORT_COUNT = 0x3C;
static constexpr size_t INCLUDES_OFFSET = 0x0C;
static constexpr size_t INCLUDE_COUNT = 0x44;
static constexpr size_t EXPORT_SIZE = 20;
static constexpr size_t IMPORT_SIZE = 12;
static constexpr int64_t BEYOND = INT64_MAX;
static constexpr int64_t PADDING_MAX = 24;
static constexpr uint8_t IMPORT_KIND = 0xF;
static const char* const CALL_OPS[] = { nullptr, "GetFunction", "ScriptFunctionCall", "ScriptThreadCall", "ScriptMethodCall", "ScriptMethodThreadCall" };
static constexpr uint32_t SPACE_A = 775726276u;
static constexpr uint32_t SPACE_B = 867341309u;
static constexpr int KIND_POINTER = 1;
static constexpr int KIND_CALL = 2;
static constexpr int KIND_METHOD = 4;
static constexpr uint8_t FLAG_VARIADIC = 0x20;
static constexpr uint8_t FLAG_PRIVATE = 4;
static constexpr int MAX_LIST = 64;
static constexpr size_t TEXT_SIZE = 160;

static const uint8_t MAGIC[] = { 0x80, 'G', 'S', 'C', 0x0D, 0x0A, 0x00 };

struct export_ref_t
{
    int64_t  position;
    uint32_t crc;
    int64_t  offset;
};

struct function_t
{
    int64_t position;
    int64_t start;
    int64_t end;
};

struct text_list_t
{
    char items[MAX_LIST][TEXT_SIZE];
    int  count;
};

static uint32_t g_crc_table[256];
static bool g_crc_ready = false;

static uint16_t read16(const uint8_t* buffer, int64_t at)
{
    return (uint16_t)(buffer[at] | (buffer[at + 1] << 8));
}

static uint32_t read32(const uint8_t* buffer, int64_t at)
{
    return (uint32_t)buffer[at] | ((uint32_t)buffer[at + 1] << 8) | ((uint32_t)buffer[at + 2] << 16) | ((uint32_t)buffer[at + 3] << 24);
}

static void write16(uint8_t* buffer, int64_t at, uint16_t value)
{
    buffer[at] = (uint8_t)value;
    buffer[at + 1] = (uint8_t)(value >> 8);
}

static void write32(uint8_t* buffer, int64_t at, uint32_t value)
{
    buffer[at] = (uint8_t)value;
    buffer[at + 1] = (uint8_t)(value >> 8);
    buffer[at + 2] = (uint8_t)(value >> 16);
    buffer[at + 3] = (uint8_t)(value >> 24);
}

static int64_t align4(int64_t value)
{
    return (value + 3) & ~(int64_t)3;
}

static int64_t align8(int64_t value)
{
    return (value + 7) & ~(int64_t)7;
}

static int64_t align2(int64_t value)
{
    return (value + 1) & ~(int64_t)1;
}

static uint32_t crc_extend(uint32_t crc, const uint8_t* data, size_t size);

uint32_t t7_gsc_crc32(const uint8_t* data, size_t size)
{
    return ~crc_extend(0xFFFFFFFFu, data, size);
}

static uint32_t crc_extend(uint32_t crc, const uint8_t* data, size_t size)
{
    if (!g_crc_ready)
    {
        for (uint32_t n = 0; n < 256; ++n)
        {
            uint32_t c = n;

            for (int k = 0; k < 8; ++k)
                c = (c & 1) ? 0xEDB88320u ^ (c >> 1) : c >> 1;

            g_crc_table[n] = c;
        }

        g_crc_ready = true;
    }

    for (size_t i = 0; i < size; ++i)
        crc = g_crc_table[(crc ^ data[i]) & 0xFF] ^ (crc >> 8);

    return crc;
}

static const gsc_op_t* find_op(const gsc_tables_t* tables, uint16_t value)
{
    size_t low = 0;
    size_t high = tables->pc_value_count;

    while (low < high)
    {
        const size_t middle = (low + high) / 2;
        const uint16_t at = tables->pc_values[middle].value;

        if (at == value)
            return &tables->ops[tables->pc_values[middle].op];

        if (at < value)
            low = middle + 1;
        else
            high = middle;
    }

    return nullptr;
}

static int64_t operand_end(const uint8_t* buffer, int64_t size, uint8_t format, int64_t p)
{
    switch (format)
    {
        case GSC_OPERANDS_NONE:
            return p;
        case GSC_OPERANDS_U8:
            return p + 1;
        case GSC_OPERANDS_U16:
            return align2(p) + 2;
        case GSC_OPERANDS_U32:
        case GSC_OPERANDS_SWITCH:
            return align4(p) + 4;
        case GSC_OPERANDS_U64:
            return align8(p) + 8;
        case GSC_OPERANDS_VEC:
            return align4(p) + 12;
        case GSC_OPERANDS_U8_U32:
            return align4(p + 1) + 4;
        case GSC_OPERANDS_U8_U64:
            return align8(p + 1) + 8;
        case GSC_OPERANDS_ENDSWITCH:
        {
            const int64_t q = align4(p);

            if (q < 0 || q + 4 > size)
                return BEYOND;

            const uint32_t count = read32(buffer, q);
            int64_t r = q + 4;

            for (uint32_t i = 0; i < count && r <= size; ++i)
                r = align4(r) + 8;

            return r;
        }
        case GSC_OPERANDS_LOCALS:
        {
            if (p < 0 || p >= size)
                return BEYOND;

            const int count = buffer[p];
            int64_t r = p + 1;

            for (int i = 0; i < count; ++i)
                r = align4(r) + 4 + 1;

            return r;
        }
        default:
            return BEYOND;
    }
}

static int64_t bounded_operand_end(const uint8_t* buffer, int64_t size, uint8_t format, int64_t p, int64_t limit)
{
    if (format == GSC_OPERANDS_LOCALS && p >= limit)
        return BEYOND;

    if (format == GSC_OPERANDS_ENDSWITCH)
    {
        const int64_t q = align4(p);

        if (q + 4 > limit || read32(buffer, q) > (uint32_t)(limit - q - 4) / 8)
            return BEYOND;
    }

    return operand_end(buffer, size, format, p);
}

static bool ends_function(const gsc_op_t* op)
{
    return !strcmp(op->name, "End") || !strcmp(op->name, "Return");
}

static int64_t layout_end(const gsc_tables_t* tables, const uint8_t* buffer, int64_t size, int64_t start, int64_t next)
{
    const int64_t zeros = next - 8;

    if (zeros <= start || zeros + 8 > size)
        return -1;

    for (int64_t i = 0; i < 8; ++i)
        if (buffer[zeros + i])
            return -1;

    int64_t end = -1;
    int64_t p = start;

    while (true)
    {
        p = align2(p);

        if (p >= zeros)
            break;

        const gsc_op_t* const op = find_op(tables, read16(buffer, p));

        if (!op)
            break;

        p = bounded_operand_end(buffer, size, op->operands, p + 2, zeros);

        if (p > zeros)
            break;

        if (p > zeros - 8 && ends_function(op))
            end = p;
    }

    return end;
}

static bool only_zeros(const uint8_t* buffer, int64_t from, int64_t to)
{
    for (int64_t i = from; i < to; ++i)
        if (buffer[i])
            return false;

    return true;
}

static int64_t padded_end(const gsc_tables_t* tables, const uint8_t* buffer, int64_t size, int64_t start, int64_t next)
{
    if (next > size)
        return -1;

    for (int64_t p = align2(start); p + 2 <= next; p = align2(p))
    {
        const gsc_op_t* const op = find_op(tables, read16(buffer, p));

        if (!op)
            return -1;

        p = bounded_operand_end(buffer, size, op->operands, p + 2, next);

        if (p > next)
            return -1;

        if (ends_function(op) && next - p <= PADDING_MAX && only_zeros(buffer, p, next))
            return p;
    }

    return -1;
}

static bool pc_value_of(const gsc_tables_t* tables, const char* name, uint16_t* out)
{
    for (size_t i = 0; i < tables->pc_value_count; ++i)
    {
        if (strcmp(tables->ops[tables->pc_values[i].op].name, name))
            continue;

        *out = tables->pc_values[i].value;
        return true;
    }

    return false;
}

static void fill_calls(const gsc_tables_t* tables, uint8_t* buffer, int64_t size)
{
    const size_t import_count = read16(buffer, IMPORT_COUNT);
    int64_t at = read32(buffer, IMPORTS_OFFSET);

    for (size_t i = 0; i < import_count && at + (int64_t)IMPORT_SIZE <= size; ++i)
    {
        const int64_t references = read16(buffer, at + 8);
        const size_t kind = buffer[at + 11] & IMPORT_KIND;
        const int64_t list = at + (int64_t)IMPORT_SIZE;
        uint16_t value = 0;

        at = list + 4 * references;

        if (at > size)
            return;

        if (!kind || kind >= sizeof(CALL_OPS) / sizeof(CALL_OPS[0]) || !pc_value_of(tables, CALL_OPS[kind], &value))
            continue;

        for (int64_t r = 0; r < references; ++r)
        {
            const int64_t call = read32(buffer, list + 4 * r);

            if (call + 2 <= size && !read16(buffer, call))
                write16(buffer, call, value);
        }
    }
}

static const char* const OPERAND_NAMES[] = { "", "u8", "u16", "u32", "switch", "u64", "vec", "u8_u32", "u8_u64", "endswitch", "locals" };

static void describe_previous(const gsc_op_t* op, int64_t at, char* out, size_t size)
{
    if (!op)
        snprintf(out, size, "the function start");
    else if (op->operands != GSC_OPERANDS_NONE)
        snprintf(out, size, "%s (%s) at 0x%llx", op->name, OPERAND_NAMES[op->operands], (long long)at);
    else
        snprintf(out, size, "%s at 0x%llx", op->name, (long long)at);
}

static bool remap(const gsc_tables_t* tables, uint8_t* buffer, int64_t size, int64_t start, int64_t end, char* error, size_t error_size)
{
    const gsc_op_t* previous = nullptr;
    int64_t previous_at = 0;
    int64_t p = start;

    while (true)
    {
        p = align2(p);

        if (p >= end)
            break;

        if (p + 2 > size)
        {
            error_text(error, error_size, "GSC function 0x%llx..0x%llx runs past the end of the buffer", (long long)start, (long long)end);
            return false;
        }

        const uint16_t value = read16(buffer, p);
        const gsc_op_t* const op = find_op(tables, value);

        if (!op)
        {
            char text[TEXT_SIZE];
            describe_previous(previous, previous_at, text, sizeof(text));
            error_text(error, error_size, "invalid PC GSC opcode 0x%04x at 0x%llx in the function at 0x%llx..0x%llx, after %s", value, (long long)p, (long long)start,
                (long long)end, text);
            return false;
        }

        if (op->ps4 == GSC_NO_PS4)
        {
            error_text(error, error_size, "GSC opcode %s has no PS4 value", op->name);
            return false;
        }

        write16(buffer, p, op->ps4);
        previous = op;
        previous_at = p;
        p = operand_end(buffer, size, op->operands, p + 2);
    }

    if (p != end && align2(end) != p)
    {
        error_text(error, error_size, "GSC function 0x%llx..0x%llx decodes to 0x%llx", (long long)start, (long long)end, (long long)p);
        return false;
    }

    return true;
}

static int compare_exports(const void* left, const void* right)
{
    const export_ref_t* const a = (const export_ref_t*)left;
    const export_ref_t* const b = (const export_ref_t*)right;

    if (a->offset != b->offset)
        return a->offset < b->offset ? -1 : 1;

    return a->position < b->position ? -1 : (a->position > b->position ? 1 : 0);
}

static void drop_bad_includes(uint8_t* buffer, int64_t size)
{
    const uint32_t count = buffer[INCLUDE_COUNT];
    const uint32_t table = read32(buffer, INCLUDES_OFFSET);
    uint32_t kept = 0;

    if ((int64_t)table + 4ll * count > size)
        return;

    for (uint32_t i = 0; i < count; ++i)
    {
        const uint32_t name = read32(buffer, table + 4ull * i);

        if (name < size && buffer[name] == '#')
            continue;

        memcpy(buffer + table + 4ull * kept++, &name, sizeof(name));
    }

    buffer[INCLUDE_COUNT] = (uint8_t)kept;
}

bool t7_gsc_convert(const gsc_tables_t* tables, uint8_t* buffer, size_t buffer_size, char* error, size_t error_size)
{
    const int64_t size = (int64_t)buffer_size;

    if (buffer_size < HEADER_SIZE || memcmp(buffer, MAGIC, sizeof(MAGIC)))
    {
        error_text(error, error_size, "not a compiled GSC buffer");
        return false;
    }

    if (buffer[7] != GSC_VERSION)
    {
        error_text(error, error_size, "GSC version 0x%02x: only 0x1C (the version both executables load) converts", buffer[7]);
        return false;
    }

    const int64_t code_start = (int32_t)read32(buffer, CODE_START);
    const int64_t code_size = (int32_t)read32(buffer, CODE_SIZE);
    const int64_t exports_offset = (int32_t)read32(buffer, EXPORTS_OFFSET);
    const int64_t export_count = read16(buffer, EXPORT_COUNT);
    const int64_t code_end = code_start + code_size;

    if (exports_offset < 0 || exports_offset + (int64_t)EXPORT_SIZE * export_count > size || code_start < 0 || code_end > size || code_end < code_start)
    {
        error_text(error, error_size, "GSC header points outside the %lld-byte buffer", (long long)size);
        return false;
    }

    drop_bad_includes(buffer, size);
    fill_calls(tables, buffer, size);

    export_ref_t* const exports = (export_ref_t*)codx_calloc((size_t)export_count + 1, sizeof(export_ref_t));
    function_t* const functions = (function_t*)codx_calloc((size_t)export_count + 1, sizeof(function_t));
    bool ok = exports && functions;

    if (!ok)
        error_text(error, error_size, "out of memory for %lld GSC exports", (long long)export_count);

    for (int64_t i = 0; ok && i < export_count; ++i)
    {
        const int64_t position = exports_offset + (int64_t)EXPORT_SIZE * i;
        exports[i] = { position, read32(buffer, position), (int32_t)read32(buffer, position + 4) };
    }

    if (ok)
        qsort(exports, (size_t)export_count, sizeof(export_ref_t), compare_exports);

    for (int64_t k = 0; ok && k < export_count; ++k)
    {
        const int64_t start = exports[k].offset;
        int64_t end = -1;

        if (start < 0 || start > size)
        {
            error_text(error, error_size, "GSC export at 0x%llx is outside the buffer", (long long)start);
            ok = false;
            break;
        }

        if (k + 1 == export_count)
        {
            end = code_end;
        }
        else
        {
            const int64_t next = exports[k + 1].offset;

            const int64_t first = next - 15 > start + 1 ? next - 15 : start + 1;
            const int64_t last = next - 8 < size ? next - 8 : size;

            if (first <= last)
            {
                uint32_t state = crc_extend(0xFFFFFFFFu, buffer + start, (size_t)(first - 1 - start));

                for (int64_t candidate = first; candidate <= last; ++candidate)
                {
                    state = crc_extend(state, buffer + candidate - 1, 1);

                    if (~state == exports[k].crc)
                        end = candidate;
                }
            }

            if (end < 0)
                end = layout_end(tables, buffer, size, start, next);

            if (end < 0)
                end = padded_end(tables, buffer, size, start, next);
        }

        if (end < 0)
        {
            error_text(error, error_size, "GSC export at 0x%llx: no function end matches its CRC or the linker's layout", (long long)start);
            ok = false;
            break;
        }

        functions[k] = { exports[k].position, start, end };
    }

    for (int64_t k = 0; ok && k < export_count; ++k)
        ok = remap(tables, buffer, size, functions[k].start, functions[k].end, error, error_size);

    for (int64_t k = 0; ok && k < export_count; ++k)
    {
        if (functions[k].end > size || functions[k].end < functions[k].start)
        {
            error_text(error, error_size, "GSC function 0x%llx..0x%llx is outside the buffer", (long long)functions[k].start, (long long)functions[k].end);
            ok = false;
            break;
        }

        write32(buffer, functions[k].position, t7_gsc_crc32(buffer + functions[k].start, (size_t)(functions[k].end - functions[k].start)));
    }

    codx_free(exports);
    codx_free(functions);
    return ok;
}

size_t t7_gsc_exports(const uint8_t* buffer, size_t size, gsc_export_t* out, size_t capacity)
{
    if (size < HEADER_SIZE)
        return 0;

    const size_t offset = read32(buffer, EXPORTS_OFFSET);
    const size_t count = read16(buffer, EXPORT_COUNT);
    size_t written = 0;

    for (size_t i = 0; i < count && written < capacity; ++i)
    {
        const size_t entry = offset + EXPORT_SIZE * i;

        if (entry + EXPORT_SIZE > size)
            break;

        out[written++] = { read32(buffer, (int64_t)entry + 8), read32(buffer, (int64_t)entry + 12), buffer[entry + 16], buffer[entry + 17] };
    }

    return written;
}

static bool resolves(const gsc_export_t* exports, size_t count, uint32_t function, uint32_t space, int parameters, int kind, bool own)
{
    for (size_t i = 0; i < count; ++i)
    {
        const gsc_export_t& item = exports[i];

        if (item.name == function && item.space == space && (own || !(item.flags & FLAG_PRIVATE)) &&
            (kind == KIND_POINTER || parameters <= item.parameters || (item.flags & FLAG_VARIADIC)))
            return true;
    }

    return false;
}

static int kind_tables(int kind, int* first, int* second)
{
    if (kind == KIND_POINTER)
    {
        *first = 0;
        *second = 1;
        return 2;
    }

    *first = kind == KIND_CALL ? 0 : 1;
    *second = -1;
    return 1;
}

static const gsc_builtin_t* find_builtin(const gsc_tables_t* tables, int side, int kind, uint32_t function)
{
    int tables_for[2];
    const int count = kind_tables(kind, &tables_for[0], &tables_for[1]);

    for (int t = 0; t < count; ++t)
    {
        const int index = side * 2 + tables_for[t];
        const gsc_builtin_t* const list = tables->builtins[index];
        size_t low = 0;
        size_t high = tables->builtin_counts[index];

        while (low < high)
        {
            const size_t middle = (low + high) / 2;

            if (list[middle].hash == function)
                return &list[middle];

            if (list[middle].hash < function)
                low = middle + 1;
            else
                high = middle;
        }
    }

    return nullptr;
}

static const gsc_range_t* provided_range(const gsc_pc_only_t* entry, int side, int kind)
{
    int tables_for[2];
    const int count = kind_tables(kind, &tables_for[0], &tables_for[1]);

    for (int t = 0; t < count; ++t)
    {
        const gsc_range_t& range = entry->plugin[side * 2 + tables_for[t]];

        if (range.present)
            return &range;
    }

    return nullptr;
}

static void add_unique(text_list_t* list, const char* text)
{
    for (int i = 0; i < list->count; ++i)
        if (!strcmp(list->items[i], text))
            return;

    if (list->count < MAX_LIST)
        snprintf(list->items[list->count++], TEXT_SIZE, "%s", text);
}

static void join(const text_list_t* list, const char* separator, char* out, size_t size)
{
    size_t used = 0;

    if (size)
        out[0] = 0;

    for (int i = 0; i < list->count && used + 1 < size; ++i)
    {
        const int written = snprintf(out + used, size - used, "%s%s", i ? separator : "", list->items[i]);

        if (written < 0)
            break;

        used += (size_t)written;
    }
}

static bool ends_with_csc(const char* name)
{
    const size_t length = strlen(name);

    if (length < 4)
        return false;

    const char* const tail = name + length - 4;
    return tail[0] == '.' && (tail[1] | 0x20) == 'c' && (tail[2] | 0x20) == 's' && (tail[3] | 0x20) == 'c';
}

bool t7_gsc_builtins(const gsc_tables_t* tables, const uint8_t* buffer, size_t size, const char* name, gsc_lookup_t lookup, void* context, char* error,
    size_t error_size)
{
    if (size < HEADER_SIZE)
    {
        error_text(error, error_size, "script '%s' is too small to hold a GSC header", name);
        return false;
    }

    const int side = ends_with_csc(name) ? 1 : 0;
    const char* const side_name = side ? "csc" : "gsc";
    const size_t export_count = read16(buffer, EXPORT_COUNT);
    gsc_export_t* const own = (gsc_export_t*)codx_calloc(export_count + 1, sizeof(gsc_export_t));

    if (!own)
    {
        error_text(error, error_size, "out of memory for the exports of script '%s'", name);
        return false;
    }

    const size_t own_count = t7_gsc_exports(buffer, size, own, export_count);
    const gsc_export_t* included[MAX_LIST];
    size_t included_counts[MAX_LIST];
    int included_count = 0;

    if (lookup)
    {
        const size_t offset = read32(buffer, INCLUDES_OFFSET);
        const int count = buffer[INCLUDE_COUNT];

        for (int i = 0; i < count && included_count < MAX_LIST; ++i)
        {
            const size_t cell = offset + 4 * (size_t)i;

            if (cell + 4 > size)
                break;

            const size_t text = read32(buffer, (int64_t)cell);

            if (text >= size)
                continue;

            const uint8_t* const end = (const uint8_t*)memchr(buffer + text, 0, size - text);

            if (!end || end == buffer + text)
                continue;

            char script[TEXT_SIZE];
            snprintf(script, sizeof(script), "%.*s.%s", (int)(end - (buffer + text)), (const char*)(buffer + text), side_name);

            const gsc_export_t* found = nullptr;
            size_t found_count = 0;

            if (lookup(context, script, &found, &found_count) && found)
            {
                included[included_count] = found;
                included_counts[included_count] = found_count;
                ++included_count;
            }
        }
    }

    text_list_t* const errors = (text_list_t*)codx_calloc(1, sizeof(text_list_t));
    bool ok = errors != nullptr;
    size_t at = read32(buffer, IMPORTS_OFFSET);
    const size_t import_count = read16(buffer, IMPORT_COUNT);

    if (!ok)
        error_text(error, error_size, "out of memory checking script '%s'", name);

    for (size_t i = 0; ok && i < import_count; ++i)
    {
        if (at + IMPORT_SIZE > size)
        {
            error_text(error, error_size, "script '%s' has an import table that runs past its end", name);
            ok = false;
            break;
        }

        const uint32_t function = read32(buffer, (int64_t)at);
        const uint32_t space = read32(buffer, (int64_t)at + 4);
        const size_t references = read16(buffer, (int64_t)at + 8);
        const int parameters = buffer[at + 10];
        const uint8_t flags = buffer[at + 11];
        const int kind = flags & 0xF;

        at += IMPORT_SIZE + 4 * references;

        if ((kind != KIND_POINTER && kind != KIND_CALL && kind != KIND_METHOD) || (space != SPACE_A && space != SPACE_B && !(flags & FLAG_VARIADIC)))
            continue;

        bool found = resolves(own, own_count, function, space, parameters, kind, true);

        for (int s = 0; !found && s < included_count; ++s)
            found = resolves(included[s], included_counts[s], function, space, parameters, kind, false);

        if (found)
            continue;

        const gsc_pc_only_t* pc_only = nullptr;

        for (size_t p = 0; p < tables->pc_only_count && !pc_only; ++p)
            if (tables->pc_only[p].hash == function)
                pc_only = &tables->pc_only[p];

        char text[TEXT_SIZE];

        if (pc_only)
        {
            const gsc_range_t* const range = provided_range(pc_only, side, kind);

            if (!range)
            {
                snprintf(text, sizeof(text), "calls %s, a builtin only the PC build has", pc_only->name);
                add_unique(errors, text);
            }
            else if (kind != KIND_POINTER && (parameters < range->min || parameters > range->max))
            {
                snprintf(text, sizeof(text), "calls %s with %d arguments; it takes %d to %d", pc_only->name, parameters, range->min, range->max);
                add_unique(errors, text);
            }

            continue;
        }

        if (kind != KIND_POINTER)
        {
            const gsc_builtin_t* const builtin = find_builtin(tables, side, kind, function);

            if (builtin && (parameters < builtin->min || parameters > builtin->max))
            {
                snprintf(text, sizeof(text), "calls builtin %08x with %d arguments; PS4's takes %d to %d", function, parameters, builtin->min, builtin->max);
                add_unique(errors, text);
            }
        }
    }

    if (ok && errors->count)
    {
        char joined[GSC_ERROR_SIZE];
        join(errors, "; ", joined, sizeof(joined));
        error_text(error, error_size, "script '%s' %s. The PS4 linker rejects it and the level fails to load (\"**** 1 script error(s)\")", name, joined);
        ok = false;
    }

    codx_free(own);
    codx_free(errors);
    return ok;
}
