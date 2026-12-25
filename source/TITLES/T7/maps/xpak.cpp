#include "TITLES/T7/maps/xpak.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/core/bytes.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint64_t P1 = 11400714785074694791ull;
static constexpr uint64_t P2 = 14029467366897019727ull;
static constexpr uint64_t P3 = 1609587929392839161ull;
static constexpr uint64_t P4 = 9650029242287828579ull;
static constexpr uint64_t P5 = 2870177450012600261ull;
static constexpr uint64_t KEY_MASK = 0x1FFFFFFFFFFFFFFFull;
static constexpr int KEY_TAG_SHIFT = 61;
static constexpr size_t HASH_ENTRY_SIZE = 24;
static constexpr size_t INDEX_HEADER_SIZE = 16;
static constexpr size_t LZ4_MIN_OUTPUT = 64;
static constexpr uint64_t ENTRY_MAX = 1ull << 30;
static constexpr size_t ENTRY_SLACK = 0x10000;
static constexpr int LZ4_MIN_MATCH = 4;
static constexpr int LZ4_RUN_MASK = 15;
static const uint8_t MAGIC[] = { 'K', 'A', 'P', 'I' };

static uint64_t rotl(uint64_t value, int shift)
{
    return (value << shift) | (value >> (64 - shift));
}

static uint64_t xx_round(uint64_t accumulator, uint64_t input)
{
    return rotl(accumulator + input * P2, 31) * P1;
}

static uint64_t xx_merge(uint64_t accumulator, uint64_t value)
{
    return (accumulator ^ xx_round(0, value)) * P1 + P4;
}

uint64_t t7_xxhash64(const uint8_t* data, size_t size, uint64_t seed)
{
    size_t i = 0;
    uint64_t h = 0;

    if (size >= 32)
    {
        uint64_t v1 = seed + P1 + P2;
        uint64_t v2 = seed + P2;
        uint64_t v3 = seed;
        uint64_t v4 = seed - P1;

        for (; i + 32 <= size; i += 32)
        {
            v1 = xx_round(v1, read_u64(data + i));
            v2 = xx_round(v2, read_u64(data + i + 8));
            v3 = xx_round(v3, read_u64(data + i + 16));
            v4 = xx_round(v4, read_u64(data + i + 24));
        }

        h = rotl(v1, 1) + rotl(v2, 7) + rotl(v3, 12) + rotl(v4, 18);
        h = xx_merge(xx_merge(xx_merge(xx_merge(h, v1), v2), v3), v4);
    }
    else
    {
        h = seed + P5;
    }

    h += (uint64_t)size;

    for (; i + 8 <= size; i += 8)
        h = rotl(h ^ xx_round(0, read_u64(data + i)), 27) * P1 + P4;

    if (i + 4 <= size)
    {
        h = rotl(h ^ ((uint64_t)read_u32(data + i) * P1), 23) * P2 + P3;
        i += 4;
    }

    for (; i < size; ++i)
        h = rotl(h ^ ((uint64_t)data[i] * P5), 11) * P1;

    h ^= h >> 33;
    h *= P2;
    h ^= h >> 29;
    h *= P3;
    h ^= h >> 32;
    return h;
}

uint64_t t7_xpak_key(const uint8_t* payload, size_t size, int tag)
{
    return (t7_xxhash64(payload, size, 0) & KEY_MASK) | ((uint64_t)tag << KEY_TAG_SHIFT);
}

static bool reserve(uint8_t** buffer, size_t* capacity, size_t used, size_t needed)
{
    if (used + needed <= *capacity)
        return true;

    size_t grown = *capacity + *capacity / 2;

    if (grown < used + needed)
        grown = used + needed;

    uint8_t* const next = (uint8_t*)codx_heap_realloc(*buffer, grown);

    if (!next)
        return false;

    *buffer = next;
    *capacity = grown;
    return true;
}

static bool lz4_length(const uint8_t* input, size_t size, int start, size_t* position, size_t* length)
{
    *length = (size_t)start;

    if (start != LZ4_RUN_MASK)
        return true;

    uint8_t more = 0;

    do
    {
        if (*position >= size)
            return false;

        more = input[(*position)++];
        *length += more;
    } while (more == 255);

    return true;
}

bool t7_lz4_unsized(const uint8_t* input, size_t size, uint8_t** output, size_t* output_size, size_t* output_capacity, char* error, size_t error_size)
{
    size_t capacity = size * 4 > LZ4_MIN_OUTPUT ? size * 4 : LZ4_MIN_OUTPUT;
    uint8_t* out = (uint8_t*)codx_heap_alloc(capacity);
    size_t ip = 0;
    size_t op = 0;

    if (!out)
    {
        error_text(error, error_size, "out of memory for an LZ4 block");
        return false;
    }

    while (ip < size)
    {
        const uint8_t token = input[ip++];
        size_t literals = 0;

        if (!lz4_length(input, size, token >> 4, &ip, &literals))
        {
            codx_free(out);
            error_text(error, error_size, "truncated LZ4 length");
            return false;
        }

        if (ip + literals > size)
        {
            codx_free(out);
            error_text(error, error_size, "LZ4 literals run past the block");
            return false;
        }

        if (!reserve(&out, &capacity, op, literals))
        {
            codx_free(out);
            error_text(error, error_size, "out of memory for an LZ4 block");
            return false;
        }

        memcpy(out + op, input + ip, literals);
        ip += literals;
        op += literals;

        if (ip >= size)
            break;

        if (ip + 2 > size)
        {
            codx_free(out);
            error_text(error, error_size, "truncated LZ4 match");
            return false;
        }

        const size_t offset = (size_t)input[ip] | ((size_t)input[ip + 1] << 8);
        ip += 2;

        size_t match = 0;

        if (!lz4_length(input, size, token & 15, &ip, &match))
        {
            codx_free(out);
            error_text(error, error_size, "truncated LZ4 length");
            return false;
        }

        match += LZ4_MIN_MATCH;

        if (offset == 0 || offset > op)
        {
            codx_free(out);
            error_text(error, error_size, "bad LZ4 match offset");
            return false;
        }

        if (!reserve(&out, &capacity, op, match))
        {
            codx_free(out);
            error_text(error, error_size, "out of memory for an LZ4 block");
            return false;
        }

        for (size_t i = 0; i < match; ++i)
            out[op + i] = out[op - offset + i];

        op += match;
    }

    *output = out;
    *output_size = op;
    *output_capacity = capacity;
    return true;
}

static void read_section(const uint8_t* header, size_t at, xpak_section_t* out)
{
    out->count = read_u64(header + at);
    out->offset = read_u64(header + at + 8);
    out->size = read_u64(header + at + 16);
}

static void* table_alloc(const xpak_t* xpak, size_t size)
{
    return xpak->scratch ? codx_malloc(size) : codx_heap_alloc(size);
}

static void* table_calloc(const xpak_t* xpak, size_t count, size_t size)
{
    return xpak->scratch ? codx_calloc(count, size) : codx_heap_calloc(count, size);
}

static bool open_xpak(xpak_t* xpak, xpak_read_t read, void* context, bool scratch, char* error, size_t error_size)
{
    memset(xpak, 0, sizeof(*xpak));
    xpak->scratch = scratch;
    xpak->read = read;
    xpak->context = context;

    uint8_t header[XPAK_HEADER_SIZE];

    if (!read(context, 0, header, sizeof(header)))
    {
        error_text(error, error_size, "the xpak header could not be read");
        return false;
    }

    if (memcmp(header, MAGIC, sizeof(MAGIC)))
    {
        error_text(error, error_size, "not an xpak (KAPI)");
        return false;
    }

    xpak->file_size = read_u64(header + 0x10);
    read_section(header, 0x18, &xpak->data);
    read_section(header, 0x30, &xpak->hash_table);
    read_section(header, 0x48, &xpak->index_keys);
    read_section(header, 0x60, &xpak->index_data);

    if (xpak->hash_table.count * HASH_ENTRY_SIZE != xpak->hash_table.size || xpak->hash_table.count > (1ull << 26))
    {
        error_text(error, error_size, "hash table size mismatch");
        return false;
    }

    const size_t count = (size_t)xpak->hash_table.count;
    uint8_t* const raw = (uint8_t*)table_alloc(xpak, count * HASH_ENTRY_SIZE + 1);
    xpak->entries = (xpak_entry_t*)table_calloc(xpak, count + 1, sizeof(xpak_entry_t));

    if (!raw || !xpak->entries)
    {
        codx_free(raw);
        t7_xpak_close(xpak);
        error_text(error, error_size, "out of memory for %zu xpak entries", count);
        return false;
    }

    if (count && !read(context, xpak->hash_table.offset, raw, count * HASH_ENTRY_SIZE))
    {
        codx_free(raw);
        t7_xpak_close(xpak);
        error_text(error, error_size, "the xpak hash table could not be read");
        return false;
    }

    for (size_t i = 0; i < count; ++i)
        xpak->entries[i] = { read_u64(raw + i * HASH_ENTRY_SIZE), read_u64(raw + i * HASH_ENTRY_SIZE + 8), read_u64(raw + i * HASH_ENTRY_SIZE + 16) };

    xpak->entry_count = count;
    codx_free(raw);
    return true;
}

bool t7_xpak_open(xpak_t* xpak, xpak_read_t read, void* context, char* error, size_t error_size)
{
    return open_xpak(xpak, read, context, false, error, error_size);
}

bool t7_xpak_open_scratch(xpak_t* xpak, xpak_read_t read, void* context, char* error, size_t error_size)
{
    return open_xpak(xpak, read, context, true, error, error_size);
}

void t7_xpak_close(xpak_t* xpak)
{
    codx_free(xpak->entries);
    codx_free(xpak->index_raw);
    codx_free(xpak->index);
    xpak->entries = nullptr;
    xpak->index_raw = nullptr;
    xpak->index = nullptr;
    xpak->entry_count = 0;
    xpak->index_count = 0;
}

bool t7_xpak_find(const xpak_t* xpak, uint64_t key, xpak_entry_t* entry)
{
    size_t low = 0;
    size_t high = xpak->entry_count;

    while (low < high)
    {
        const size_t middle = (low + high) / 2;
        const uint64_t at = xpak->entries[middle].key;

        if (at == key)
        {
            *entry = xpak->entries[middle];
            return true;
        }

        if (at < key)
            low = middle + 1;
        else
            high = middle;
    }

    memset(entry, 0, sizeof(*entry));
    return false;
}

static int compare_index(const void* left, const void* right)
{
    const xpak_index_entry_t* const a = (const xpak_index_entry_t*)left;
    const xpak_index_entry_t* const b = (const xpak_index_entry_t*)right;

    if (a->key != b->key)
        return a->key < b->key ? -1 : 1;

    return a->order < b->order ? -1 : (a->order > b->order ? 1 : 0);
}

bool t7_xpak_load_index(xpak_t* xpak, char* error, size_t error_size)
{
    if (xpak->index)
        return true;

    if (xpak->index_data.size > (1ull << 30))
    {
        error_text(error, error_size, "the xpak index is too large");
        return false;
    }

    const size_t size = (size_t)xpak->index_data.size;
    char* const raw = (char*)table_alloc(xpak, size + 1);

    if (!raw)
    {
        error_text(error, error_size, "out of memory for the xpak index");
        return false;
    }

    if (size && !xpak->read(xpak->context, xpak->index_data.offset, raw, size))
    {
        codx_free(raw);
        error_text(error, error_size, "the xpak index could not be read");
        return false;
    }

    raw[size] = 0;

    size_t count = 0;

    for (size_t at = 0; at + INDEX_HEADER_SIZE <= size;)
    {
        const uint64_t length = read_u64((const uint8_t*)raw + at + 8);

        if (length > size - at - INDEX_HEADER_SIZE)
            break;

        ++count;
        at += INDEX_HEADER_SIZE + (size_t)length;
    }

    xpak_index_entry_t* const index = (xpak_index_entry_t*)table_calloc(xpak, count + 1, sizeof(xpak_index_entry_t));

    if (!index)
    {
        codx_free(raw);
        error_text(error, error_size, "out of memory for the xpak index");
        return false;
    }

    size_t used = 0;

    for (size_t at = 0; at + INDEX_HEADER_SIZE <= size;)
    {
        const uint64_t key = read_u64((const uint8_t*)raw + at);
        const uint64_t length = read_u64((const uint8_t*)raw + at + 8);

        if (length > size - at - INDEX_HEADER_SIZE)
            break;

        if (key)
        {
            index[used] = { key, raw + at + INDEX_HEADER_SIZE, (size_t)length, used };
            ++used;
        }

        at += INDEX_HEADER_SIZE + (size_t)length;
    }

    qsort(index, used, sizeof(xpak_index_entry_t), compare_index);

    size_t unique = 0;

    for (size_t i = 0; i < used; ++i)
    {
        if (unique && index[unique - 1].key == index[i].key)
        {
            const size_t first = index[unique - 1].order;
            index[unique - 1] = index[i];
            index[unique - 1].order = first;
        }
        else
            index[unique++] = index[i];
    }

    xpak->index_raw = raw;
    xpak->index = index;
    xpak->index_count = unique;
    return true;
}

const xpak_index_entry_t* t7_xpak_index_find(const xpak_t* xpak, uint64_t key)
{
    size_t low = 0;
    size_t high = xpak->index_count;

    while (low < high)
    {
        const size_t middle = (low + high) / 2;
        const uint64_t at = xpak->index[middle].key;

        if (at == key)
            return &xpak->index[middle];

        if (at < key)
            low = middle + 1;
        else
            high = middle;
    }

    return nullptr;
}

struct line_t
{
    const char* field;
    size_t      field_length;
    const char* value;
    size_t      value_length;
    bool        has_colon;
};

static bool add_run(xpak_parts_t* out, uint32_t logical)
{
    if (out->run_count == out->run_capacity)
    {
        const size_t grown = out->run_capacity ? out->run_capacity * 2 : 8;
        xpak_run_t* const runs = (xpak_run_t*)codx_heap_realloc(out->runs, grown * sizeof(xpak_run_t));

        if (!runs)
            return false;

        out->runs = runs;
        out->run_capacity = grown;
    }

    out->runs[out->run_count++] = { logical, out->size, 0 };
    return true;
}

static bool append(xpak_parts_t* out, uint32_t logical, const uint8_t* bytes, size_t size)
{
    const xpak_run_t* const last = out->run_count ? &out->runs[out->run_count - 1] : nullptr;

    if (!last || (uint64_t)last->logical + last->size != (uint64_t)logical)
        if (!add_run(out, logical))
            return false;

    if (!reserve(&out->data, &out->capacity, out->size, size))
        return false;

    memcpy(out->data + out->size, bytes, size);
    out->size += size;
    out->runs[out->run_count - 1].size += size;
    return true;
}

bool t7_xpak_read_parts(const xpak_t* xpak, const xpak_entry_t* entry, xpak_parts_t* out, char* error, size_t error_size)
{
    memset(out, 0, sizeof(*out));

    const uint64_t base = xpak->data.offset + entry->offset;
    const uint64_t end = base + entry->size;

    if (entry->size > ENTRY_MAX)
    {
        error_text(error, error_size, "xpak entry %016llx is %llu bytes, too large", (unsigned long long)entry->key, (unsigned long long)entry->size);
        return false;
    }

    const size_t size = (size_t)entry->size;
    uint8_t* const raw = (uint8_t*)codx_heap_alloc(size + 1);

    if (!raw || (size && !xpak->read(xpak->context, base, raw, size)))
    {
        error_text(error, error_size, raw ? "xpak entry %016llx could not be read" : "out of memory for xpak entry %016llx", (unsigned long long)entry->key);
        codx_free(raw);
        return false;
    }

    if (!reserve(&out->data, &out->capacity, 0, size + ENTRY_SLACK))
    {
        error_text(error, error_size, "out of memory for xpak entry %016llx", (unsigned long long)entry->key);
        codx_free(raw);
        return false;
    }

    uint64_t position = base;

    while (position < end)
    {
        const size_t at = (size_t)(position - base);

        if (at + XPAK_BLOCK_HEADER_SIZE > size)
        {
            error_text(error, error_size, "xpak block header at 0x%llx could not be read", (unsigned long long)position);
            codx_free(raw);
            t7_xpak_free_parts(out);
            return false;
        }

        const uint8_t* const header = raw + at;
        const uint32_t count = read_u32(header);
        uint32_t logical = read_u32(header + 4);

        if (count == 0 || count > XPAK_MAX_COMMANDS)
        {
            error_text(error, error_size, "bad block header at 0x%llx", (unsigned long long)position);
            codx_free(raw);
            t7_xpak_free_parts(out);
            return false;
        }

        position += XPAK_BLOCK_HEADER_SIZE;

        for (uint32_t c = 0; c < count; ++c)
        {
            const uint32_t command = read_u32(header + 8 + 4 * c);
            const uint8_t type = (uint8_t)(command >> 24);
            const size_t length = command & 0xFFFFFF;

            if (type == XPAK_COMMAND_SKIP)
            {
                position += length;
                continue;
            }

            if (type != XPAK_COMMAND_RAW && type != XPAK_COMMAND_LZ4)
            {
                error_text(error, error_size, "unsupported xpak command 0x%02x at 0x%llx", type, (unsigned long long)position);
                codx_free(raw);
                t7_xpak_free_parts(out);
                return false;
            }

            const uint64_t from = position - base;

            if (from + length > size)
            {
                error_text(error, error_size, "xpak data at 0x%llx could not be read", (unsigned long long)position);
                codx_free(raw);
                t7_xpak_free_parts(out);
                return false;
            }

            position += length;

            bool ok = false;

            if (type == XPAK_COMMAND_LZ4)
            {
                uint8_t* unpacked = nullptr;
                size_t unpacked_size = 0;
                size_t unpacked_capacity = 0;
                char reason[XPAK_ERROR_SIZE] = "";

                if (!t7_lz4_unsized(raw + from, length, &unpacked, &unpacked_size, &unpacked_capacity, reason, sizeof(reason)))
                {
                    error_text(error, error_size, "%s at 0x%llx", reason, (unsigned long long)(position - length));
                    codx_free(raw);
                    t7_xpak_free_parts(out);
                    return false;
                }

                ok = append(out, logical, unpacked, unpacked_size);
                logical += (uint32_t)unpacked_size;
                codx_free(unpacked);
            }
            else
            {
                ok = append(out, logical, raw + from, length);
                logical += (uint32_t)length;
            }

            if (!ok)
            {
                error_text(error, error_size, "out of memory for xpak entry %016llx", (unsigned long long)entry->key);
                codx_free(raw);
                t7_xpak_free_parts(out);
                return false;
            }
        }

        if (position < end)
            position = (position + XPAK_BLOCK_HEADER_SIZE - 1) & ~(uint64_t)(XPAK_BLOCK_HEADER_SIZE - 1);
    }

    codx_free(raw);

    if (position != end)
    {
        error_text(error, error_size, "block chain overruns entry %016llx", (unsigned long long)entry->key);
        t7_xpak_free_parts(out);
        return false;
    }

    return true;
}

void t7_xpak_free_parts(xpak_parts_t* parts)
{
    codx_free(parts->data);
    codx_free(parts->runs);
    memset(parts, 0, sizeof(*parts));
}
