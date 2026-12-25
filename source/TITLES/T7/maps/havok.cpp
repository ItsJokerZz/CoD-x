#include "TITLES/T7/maps/havok.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/core/bytes.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint32_t MAGIC_0 = 0x57E0E057u;
static constexpr uint32_t MAGIC_1 = 0x10C0C010u;
static constexpr uint8_t FILL = 0x7F;
static constexpr uint32_t NONE = 0xFFFFFFFFu;
static constexpr size_t SECTIONS_AT = 64;
static constexpr size_t SECTION_SIZE = 64;
static constexpr size_t TAG_SIZE = 20;
static constexpr size_t LAYOUT_AT = 16;
static constexpr size_t SECTION_COUNT_AT = 20;
static constexpr size_t PS4_LAYOUT_BYTE = 0x12;
static constexpr int MAX_SECTIONS = 64;
static constexpr int MAX_MOVES = 3;
static constexpr int OFFSET_FIELDS = 7;

static const uint8_t PS4_LAYOUT[] = { 8, 1, 1, 1 };
static const uint8_t PC_LAYOUT[] = { 8, 1, 0, 1 };

struct move_t
{
    int start;
    int end;
    int to;
};

struct class_rule_t
{
    const char* name;
    int         pc_size;
    int         ps4_size;
    move_t      moves[MAX_MOVES];
};

static const class_rule_t CLASS_RULES[] = {
    { "hkaiNavMeshGenerationSettings", 544, 528, { { 0, 12, 0 }, { 16, 20, 12 }, { 32, 544, 16 } } },
    { "hkcdStaticAabbTree", 32, 24, { { 0, 12, 0 }, { 16, 17, 12 }, { 24, 32, 16 } } },
    { "hkaiNavMeshClearanceCache", 112, 104, { { 0, 12, 0 }, { 16, 28, 12 }, { 32, 112, 24 } } },
};

static const char* const IDENTICAL_CLASSES[] = {
    "hkaiUserEdgePairArray", "hkaiDirectedGraphExplicitCost", "hkaiStaticTreeNavMeshQueryMediator", "hkcdStaticTreeDefaultTreeStorage6",
    "hkaiNavMesh", "hkStringObject", "hkaiNavMeshClearanceCacheSeeder", "hkaiNavVolumeGenerationSettings", "hkaiCarver",
    "hkaiPlaneVolume", "hkaiAabbTreeNavVolumeMediator", "hkaiNavVolume",
};

struct section_t
{
    const uint8_t* tag;
    int64_t        header_at;
    int64_t        absolute;
    int64_t        local;
    int64_t        global;
    int64_t        virt;
    int64_t        exports;
    int64_t        imports;
    int64_t        end;
};

struct class_name_t
{
    int         offset;
    const char* name;
    size_t      length;
};

struct pair_t
{
    uint32_t source;
    uint32_t target;
};

struct triple_t
{
    uint32_t source;
    uint32_t section;
    uint32_t target;
};

struct object_t
{
    int                 start;
    const class_rule_t* rule;
    bool                known;
};

struct chunk_t
{
    int                 start;
    int                 end;
    int                 to;
    const class_rule_t* rule;
};

struct buffer_t
{
    uint8_t* data;
    size_t   size;
    size_t   capacity;
    bool     failed;
};

static void put32(uint8_t* at, uint32_t value)
{
    at[0] = (uint8_t)value;
    at[1] = (uint8_t)(value >> 8);
    at[2] = (uint8_t)(value >> 16);
    at[3] = (uint8_t)(value >> 24);
}

static void write(buffer_t* buffer, const void* data, size_t size)
{
    if (buffer->failed)
        return;

    if (buffer->size + size > buffer->capacity)
    {
        size_t grown = buffer->capacity ? buffer->capacity * 2 : 4096;

        while (grown < buffer->size + size)
            grown *= 2;

        uint8_t* const next = (uint8_t*)codx_realloc(buffer->data, grown);

        if (!next)
        {
            buffer->failed = true;
            return;
        }

        buffer->data = next;
        buffer->capacity = grown;
    }

    memcpy(buffer->data + buffer->size, data, size);
    buffer->size += size;
}

static void write_byte(buffer_t* buffer, uint8_t value)
{
    write(buffer, &value, 1);
}

static void write32(buffer_t* buffer, uint32_t value)
{
    uint8_t bytes[4];
    put32(bytes, value);
    write(buffer, bytes, 4);
}

static bool tag_starts(const section_t& section, const char* prefix)
{
    const size_t length = strlen(prefix);
    return length <= TAG_SIZE && !memcmp(section.tag, prefix, length);
}

static const class_rule_t* find_rule(const char* name, size_t length)
{
    for (const class_rule_t& rule : CLASS_RULES)
        if (strlen(rule.name) == length && !memcmp(rule.name, name, length))
            return &rule;

    return nullptr;
}

static bool identical_class(const char* name, size_t length)
{
    for (const char* const known : IDENTICAL_CLASSES)
        if (strlen(known) == length && !memcmp(known, name, length))
            return true;

    return false;
}

static int compare_int(const void* left, const void* right)
{
    const int a = *(const int*)left;
    const int b = *(const int*)right;
    return a < b ? -1 : (a > b ? 1 : 0);
}

static int compare_object(const void* left, const void* right)
{
    const object_t* const a = (const object_t*)left;
    const object_t* const b = (const object_t*)right;
    return a->start < b->start ? -1 : (a->start > b->start ? 1 : 0);
}

static const object_t* find_object(const object_t* objects, size_t count, int start)
{
    size_t low = 0;
    size_t high = count;

    while (low < high)
    {
        const size_t middle = (low + high) / 2;

        if (objects[middle].start == start)
            return &objects[middle];

        if (objects[middle].start < start)
            low = middle + 1;
        else
            high = middle;
    }

    return nullptr;
}

static bool map_offset(const chunk_t* chunks, size_t count, int body_length, uint32_t pc_offset, uint32_t* out, char* error, size_t error_size)
{
    const int x = (int)pc_offset;
    size_t low = 0;
    size_t high = count;
    const chunk_t* found = nullptr;

    while (low < high)
    {
        const size_t middle = (low + high) / 2;

        if (chunks[middle].end <= x)
            low = middle + 1;
        else
            high = middle;
    }

    if (low < count && chunks[low].start <= x && x < chunks[low].end)
        found = &chunks[low];
    else if (count && x == chunks[count - 1].end && chunks[count - 1].end == body_length)
        found = &chunks[count - 1];

    if (!found)
    {
        error_text(error, error_size, "Havok offset %d is outside the data section", x);
        return false;
    }

    if (!found->rule)
    {
        *out = (uint32_t)(found->to + (x - found->start));
        return true;
    }

    const int r = x - found->start;

    for (const move_t& move : found->rule->moves)
    {
        if (move.start <= r && r < move.end)
        {
            *out = (uint32_t)(found->to + move.to + (r - move.start));
            return true;
        }
    }

    error_text(error, error_size, "Havok offset %d falls into dropped padding", x);
    return false;
}

static void pad_table(buffer_t* table)
{
    while (table->size % 16 != 0)
        write_byte(table, 0xFF);
}

void t7_havok_free(uint8_t* buffer)
{
    codx_free(buffer);
}

bool t7_havok_nav_convert(const uint8_t* raw, size_t raw_size, uint8_t** out, size_t* out_size, char* error, size_t error_size)
{
    *out = nullptr;
    *out_size = 0;

    if (raw_size < SECTIONS_AT || read_u32(raw) != MAGIC_0 || read_u32(raw + 4) != MAGIC_1)
    {
        error_text(error, error_size, "not a Havok packfile");
        return false;
    }

    if (!memcmp(raw + LAYOUT_AT, PS4_LAYOUT, sizeof(PS4_LAYOUT)))
    {
        uint8_t* const copy = (uint8_t*)codx_malloc(raw_size);

        if (!copy)
        {
            error_text(error, error_size, "out of memory for a Havok packfile");
            return false;
        }

        memcpy(copy, raw, raw_size);
        *out = copy;
        *out_size = raw_size;
        return true;
    }

    if (memcmp(raw + LAYOUT_AT, PC_LAYOUT, sizeof(PC_LAYOUT)))
    {
        error_text(error, error_size, "Havok packfile layout rules %02X%02X%02X%02X are not the PC ones", raw[16], raw[17], raw[18], raw[19]);
        return false;
    }

    const int32_t section_count = (int32_t)read_u32(raw + SECTION_COUNT_AT);

    if (section_count < 0 || section_count > MAX_SECTIONS || SECTIONS_AT + SECTION_SIZE * (size_t)section_count > raw_size)
    {
        error_text(error, error_size, "Havok packfile has %d sections", section_count);
        return false;
    }

    section_t sections[MAX_SECTIONS];

    for (int i = 0; i < section_count; ++i)
    {
        const size_t at = SECTIONS_AT + SECTION_SIZE * (size_t)i;
        const uint8_t* const fields = raw + at + TAG_SIZE;
        sections[i] = { raw + at, (int64_t)at, read_u32(fields), read_u32(fields + 4), read_u32(fields + 8), read_u32(fields + 12), read_u32(fields + 16), read_u32(fields + 20),
            read_u32(fields + 24) };
    }

    int names_index = -1;
    int data_index = -1;

    for (int i = 0; i < section_count; ++i)
    {
        if (names_index < 0 && tag_starts(sections[i], "__classnames__"))
            names_index = i;

        if (data_index < 0 && tag_starts(sections[i], "__data__"))
            data_index = i;
    }

    if (names_index < 0)
    {
        error_text(error, error_size, "Havok packfile has no __classnames__ section");
        return false;
    }

    if (data_index < 0)
    {
        error_text(error, error_size, "Havok packfile has no __data__ section");
        return false;
    }

    const section_t& names_section = sections[names_index];
    const section_t& data = sections[data_index];

    if (names_section.absolute + names_section.local > (int64_t)raw_size || data.absolute + data.end > (int64_t)raw_size || data.local > data.global ||
        data.global > data.virt || data.virt > data.exports || data.local > INT32_MAX)
    {
        error_text(error, error_size, "Havok packfile sections point outside the %zu-byte file", raw_size);
        return false;
    }

    size_t name_capacity = 64;
    size_t name_count = 0;
    class_name_t* names = (class_name_t*)codx_malloc(name_capacity * sizeof(class_name_t));
    pair_t* local = nullptr;
    triple_t* global = nullptr;
    triple_t* objects = nullptr;
    object_t* known = nullptr;
    int* edges = nullptr;
    chunk_t* chunks = nullptr;
    buffer_t body = {};
    buffer_t tables = {};
    bool ok = names != nullptr;

    if (!ok)
        error_text(error, error_size, "out of memory for a Havok packfile");

    for (int64_t q = 0; ok && q + 5 <= names_section.local;)
    {
        if (read_u32(raw + names_section.absolute + q) == NONE)
            break;

        const int64_t name_start = names_section.absolute + q + 5;
        const uint8_t* const zero = (const uint8_t*)memchr(raw + name_start, 0, raw_size - (size_t)name_start);

        if (!zero)
        {
            error_text(error, error_size, "Havok class name at %lld has no terminator", (long long)(q + 5));
            ok = false;
            break;
        }

        if (name_count == name_capacity)
        {
            name_capacity *= 2;
            class_name_t* const grown = (class_name_t*)codx_realloc(names, name_capacity * sizeof(class_name_t));

            if (!grown)
            {
                error_text(error, error_size, "out of memory for Havok class names");
                ok = false;
                break;
            }

            names = grown;
        }

        const int64_t end = zero - raw;
        bool replaced = false;

        for (size_t n = 0; n < name_count; ++n)
        {
            if (names[n].offset == (int)(q + 5))
            {
                names[n] = { (int)(q + 5), (const char*)raw + name_start, (size_t)(end - name_start) };
                replaced = true;
            }
        }

        if (!replaced)
            names[name_count++] = { (int)(q + 5), (const char*)raw + name_start, (size_t)(end - name_start) };

        q = end + 1 - names_section.absolute;
    }

    const int body_length = (int)data.local;
    const uint8_t* const body_source = raw + data.absolute;
    const size_t local_capacity = ok ? (size_t)((data.global - data.local) / 8) + 1 : 0;
    const size_t global_capacity = ok ? (size_t)((data.virt - data.global) / 12) + 1 : 0;
    const size_t object_capacity = ok ? (size_t)((data.exports - data.virt) / 12) + 1 : 0;
    size_t local_count = 0;
    size_t global_count = 0;
    size_t object_count = 0;

    if (ok)
    {
        local = (pair_t*)codx_malloc(local_capacity * sizeof(pair_t));
        global = (triple_t*)codx_malloc(global_capacity * sizeof(triple_t));
        objects = (triple_t*)codx_malloc(object_capacity * sizeof(triple_t));
        ok = local && global && objects;

        if (!ok)
            error_text(error, error_size, "out of memory for Havok fixups");
    }

    for (int64_t o = data.local; ok && o + 8 <= data.global; o += 8)
    {
        const uint32_t a = read_u32(body_source + o);

        if (a != NONE)
            local[local_count++] = { a, read_u32(body_source + o + 4) };
    }

    for (int64_t o = data.global; ok && o + 12 <= data.virt; o += 12)
    {
        const uint32_t a = read_u32(body_source + o);

        if (a != NONE)
            global[global_count++] = { a, read_u32(body_source + o + 4), read_u32(body_source + o + 8) };
    }

    for (int64_t o = data.virt; ok && o + 12 <= data.exports; o += 12)
    {
        const uint32_t a = read_u32(body_source + o);

        if (a != NONE)
            objects[object_count++] = { a, read_u32(body_source + o + 4), read_u32(body_source + o + 8) };
    }

    if (ok && (data.exports != data.imports || data.imports != data.end))
    {
        error_text(error, error_size, "Havok packfile with exports or imports is not supported");
        ok = false;
    }

    size_t known_count = 0;

    if (ok)
    {
        known = (object_t*)codx_malloc((object_count + 1) * sizeof(object_t));
        ok = known != nullptr;

        if (!ok)
            error_text(error, error_size, "out of memory for Havok objects");
    }

    for (size_t i = 0; ok && i < object_count; ++i)
    {
        const class_name_t* name = nullptr;

        for (size_t n = 0; n < name_count && !name; ++n)
            if (names[n].offset == (int)objects[i].target)
                name = &names[n];

        if (!name)
        {
            error_text(error, error_size, "Havok object class name at %u not found", objects[i].target);
            ok = false;
            break;
        }

        const class_rule_t* const rule = find_rule(name->name, name->length);

        if (!rule && !identical_class(name->name, name->length))
        {
            error_text(error, error_size, "Havok class %.*s has no PS4 layout rule", (int)name->length, name->name);
            ok = false;
            break;
        }

        const int start = (int)objects[i].source;
        bool updated = false;

        for (size_t k = 0; k < known_count; ++k)
        {
            if (known[k].start == start)
            {
                known[k] = { start, rule, true };
                updated = true;
            }
        }

        if (!updated)
            known[known_count++] = { start, rule, true };
    }

    if (ok)
        qsort(known, known_count, sizeof(object_t), compare_object);

    size_t edge_count = 0;

    if (ok)
    {
        edges = (int*)codx_malloc((known_count + local_count + global_count + 2) * sizeof(int));
        ok = edges != nullptr;

        if (!ok)
            error_text(error, error_size, "out of memory for Havok chunks");
    }

    if (ok)
    {
        edges[edge_count++] = 0;
        edges[edge_count++] = body_length;

        for (size_t k = 0; k < known_count; ++k)
            edges[edge_count++] = known[k].start;

        for (size_t k = 0; k < local_count; ++k)
            edges[edge_count++] = (int)local[k].target;

        for (size_t k = 0; k < global_count; ++k)
            if (global[k].section == (uint32_t)data_index)
                edges[edge_count++] = (int)global[k].target;

        qsort(edges, edge_count, sizeof(int), compare_int);

        size_t kept = 0;

        for (size_t k = 0; k < edge_count; ++k)
        {
            if (edges[k] < 0 || edges[k] > body_length)
                continue;

            if (kept && edges[kept - 1] == edges[k])
                continue;

            edges[kept++] = edges[k];
        }

        edge_count = kept;
        chunks = (chunk_t*)codx_malloc((edge_count + 1) * sizeof(chunk_t));
        ok = chunks != nullptr;

        if (!ok)
            error_text(error, error_size, "out of memory for Havok chunks");
    }

    size_t chunk_count = 0;

    for (size_t c = 0; ok && c + 1 < edge_count; ++c)
    {
        const int start = edges[c];
        const int end = edges[c + 1];

        if (start % 16 != 0)
        {
            error_text(error, error_size, "Havok data chunk at %d is not 16-aligned", start);
            ok = false;
            break;
        }

        const int to = (int)body.size;
        const object_t* const object = find_object(known, known_count, start);

        if (object && object->rule)
        {
            const class_rule_t* const rule = object->rule;
            bool filled = end - start >= rule->pc_size;

            for (int k = start + rule->pc_size; filled && k < end; ++k)
                if (body_source[k] != FILL)
                    filled = false;

            if (!filled)
            {
                error_text(error, error_size, "Havok %s object size %d does not match its rule", rule->name, end - start);
                ok = false;
                break;
            }

            uint8_t object_bytes[1024];
            memset(object_bytes, 0, (size_t)rule->ps4_size);

            for (const move_t& move : rule->moves)
                memcpy(object_bytes + move.to, body_source + start + move.start, (size_t)(move.end - move.start));

            write(&body, object_bytes, (size_t)rule->ps4_size);

            while (body.size % 16 != 0 && !body.failed)
                write_byte(&body, FILL);

            chunks[chunk_count++] = { start, end, to, rule };
        }
        else
        {
            write(&body, body_source + start, (size_t)(end - start));
            chunks[chunk_count++] = { start, end, to, nullptr };
        }
    }

    size_t local_offset = 0;
    size_t global_offset = 0;
    size_t virtual_offset = 0;

    if (ok)
    {
        local_offset = body.size;

        for (size_t k = 0; ok && k < local_count; ++k)
        {
            uint32_t source = 0;
            uint32_t target = 0;
            ok = map_offset(chunks, chunk_count, body_length, local[k].source, &source, error, error_size) &&
                 map_offset(chunks, chunk_count, body_length, local[k].target, &target, error, error_size);
            write32(&tables, source);
            write32(&tables, target);
        }

        pad_table(&tables);
        global_offset = local_offset + tables.size;
    }

    for (size_t k = 0; ok && k < global_count; ++k)
    {
        uint32_t source = 0;
        uint32_t target = global[k].target;
        ok = map_offset(chunks, chunk_count, body_length, global[k].source, &source, error, error_size);

        if (ok && global[k].section == (uint32_t)data_index)
            ok = map_offset(chunks, chunk_count, body_length, global[k].target, &target, error, error_size);

        write32(&tables, source);
        write32(&tables, global[k].section);
        write32(&tables, target);
    }

    if (ok)
    {
        pad_table(&tables);
        virtual_offset = local_offset + tables.size;
    }

    for (size_t k = 0; ok && k < object_count; ++k)
    {
        uint32_t source = 0;
        ok = map_offset(chunks, chunk_count, body_length, objects[k].source, &source, error, error_size);
        write32(&tables, source);
        write32(&tables, objects[k].section);
        write32(&tables, objects[k].target);
    }

    if (ok)
        pad_table(&tables);

    if (ok && (body.failed || tables.failed))
    {
        error_text(error, error_size, "out of memory building a Havok packfile");
        ok = false;
    }

    if (ok)
    {
        const size_t end_offset = local_offset + tables.size;
        const size_t total = (size_t)data.absolute + body.size + tables.size;
        uint8_t* const result = (uint8_t*)codx_malloc(total);

        if (!result)
        {
            error_text(error, error_size, "out of memory for a Havok packfile");
            ok = false;
        }
        else
        {
            memcpy(result, raw, (size_t)data.absolute);
            result[PS4_LAYOUT_BYTE] = 1;

            const uint32_t offsets[OFFSET_FIELDS] = { (uint32_t)data.absolute, (uint32_t)local_offset, (uint32_t)global_offset, (uint32_t)virtual_offset,
                (uint32_t)end_offset, (uint32_t)end_offset, (uint32_t)end_offset };

            for (int k = 0; k < OFFSET_FIELDS; ++k)
                put32(result + data.header_at + TAG_SIZE + 4 * k, offsets[k]);

            memcpy(result + data.absolute, body.data, body.size);
            memcpy(result + data.absolute + body.size, tables.data, tables.size);
            *out = result;
            *out_size = total;
        }
    }

    codx_free(names);
    codx_free(local);
    codx_free(global);
    codx_free(objects);
    codx_free(known);
    codx_free(edges);
    codx_free(chunks);
    codx_free(body.data);
    codx_free(tables.data);
    return ok;
}
