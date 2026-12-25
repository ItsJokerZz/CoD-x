#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/xpak.hpp"
#include "SHARED/shader/dxbc.hpp"
#include "SHARED/core/log.hpp"

#include <stdio.h>

static constexpr int LAYOUTS_MAX = 32768;
static constexpr uint32_t INDEX_SLOTS = 65536;
static constexpr uint64_t INDEX_MIX = 0x9E3779B97F4A7C15ull;
static constexpr int INDEX_SHIFT = 29;
static constexpr int FIELDS_MAX = 131072;
static constexpr uint32_t GLOBALS_ROW = 16;
static constexpr uint32_t GLOBALS_ALIGN = 4;
static constexpr uint32_t VARIABLE_USED = 2;
static constexpr uint16_t CLASS_MATRIX_ROWS = 2;
static constexpr uint16_t CLASS_MATRIX_COLUMNS = 3;
static constexpr uint16_t CLASS_STRUCT = 5;
static constexpr char GLOBALS_NAME[] = "$Globals";
static constexpr int STAGE_VERTEX = 1;
static constexpr char FOAM_FLAG[] = "useFoam";
static constexpr char FOAM_MASK[] = "foamMask";
static constexpr char FOAM_SET[] = "mc/water_shore_flow_nonflat";
static constexpr int FOAM_TECHNIQUES[] = { 5, 6 };
static constexpr char TABLE_MAGIC[4] = { 'C', 'X', 'G', 'L' };
static constexpr uint32_t TABLE_VERSION = 1;

struct layout_key_t
{
    uint64_t set;
    uint8_t  technique;
    uint8_t  pass;
    uint8_t  stage;
};

struct table_header_t
{
    char     magic[4];
    uint32_t version;
    uint32_t layouts;
    uint32_t fields;
};

struct table_layout_t
{
    uint64_t       set;
    uint8_t        technique;
    uint8_t        pass;
    uint8_t        stage;
    uint8_t        pad[5];
    port_globals_t globals;
};

static_assert(sizeof(table_header_t) == 16, "table header");
static_assert(sizeof(table_layout_t) == 32, "table layout");
static_assert(sizeof(port_globals_field_t) == 12, "table field");

static layout_key_t g_keys[LAYOUTS_MAX];
static int32_t g_index[INDEX_SLOTS];
static port_globals_t g_layouts[LAYOUTS_MAX];
static port_globals_field_t g_fields[FIELDS_MAX];
static int g_layout_count = 0;
static int g_field_count = 0;
static bool g_full_noted = false;
static table_layout_t* g_table = nullptr;
static uint32_t g_table_count = 0;

static uint64_t set_hash(const char* set)
{
    const char* const bare = set && set[0] == ',' ? set + 1 : set;

    return bare ? t7_xxhash64((const uint8_t*)bare, strlen(bare), 0) : 0;
}

static uint32_t index_slot(uint64_t set, int technique, int pass, int stage)
{
    uint64_t h = (set ^ ((uint64_t)technique << 16 | (uint64_t)pass << 8 | (uint64_t)stage)) * INDEX_MIX;

    h ^= h >> INDEX_SHIFT;
    return (uint32_t)h & (INDEX_SLOTS - 1);
}

static int find(uint64_t set, int technique, int pass, int stage)
{
    for (uint32_t slot = index_slot(set, technique, pass, stage);; slot = (slot + 1) & (INDEX_SLOTS - 1))
    {
        const int32_t entry = g_index[slot];

        if (!entry)
            return -1;

        const layout_key_t& key = g_keys[entry - 1];

        if (key.set == set && key.technique == technique && key.pass == pass && key.stage == stage)
            return entry - 1;
    }
}

static void index_add(int layout)
{
    const layout_key_t& key = g_keys[layout];
    uint32_t slot = index_slot(key.set, key.technique, key.pass, key.stage);

    while (g_index[slot])
        slot = (slot + 1) & (INDEX_SLOTS - 1);

    g_index[slot] = layout + 1;
}

static const port_globals_t* table_find(uint64_t set, int technique, int pass, int stage);

static bool same_layout(const port_globals_t* a, const port_globals_t* b)
{
    if (a->count != b->count || a->size != b->size)
        return false;

    for (uint32_t i = 0; i < a->count; ++i)
        if (a->fields[i].pc_offset != b->fields[i].pc_offset || a->fields[i].size != b->fields[i].size || a->fields[i].ps4_offset != b->fields[i].ps4_offset)
            return false;

    return true;
}

void port_globals_reset()
{
    memset(g_index, 0, sizeof(g_index));
    g_layout_count = 0;
    g_field_count = 0;
    g_full_noted = false;
}

struct saved_layout_t
{
    uint64_t set;
    uint32_t first_field;
    uint32_t count;
    uint32_t size;
    uint8_t  technique;
    uint8_t  pass;
    uint8_t  stage;
    uint8_t  full_noted;
};

static_assert(sizeof(saved_layout_t) == 24, "saved layout");

size_t port_globals_state_size()
{
    return sizeof(uint32_t) * 2 + sizeof(saved_layout_t) * (size_t)g_layout_count + sizeof(port_globals_field_t) * (size_t)g_field_count;
}

void port_globals_state_save(uint8_t* out)
{
    const uint32_t layouts = (uint32_t)g_layout_count;
    const uint32_t fields = (uint32_t)g_field_count;

    memcpy(out, &layouts, sizeof(layouts));
    memcpy(out + sizeof(layouts), &fields, sizeof(fields));
    out += sizeof(uint32_t) * 2;

    for (int i = 0; i < g_layout_count; ++i)
    {
        saved_layout_t saved;

        memset(&saved, 0, sizeof(saved));
        saved.set = g_keys[i].set;
        saved.first_field = g_layouts[i].fields ? (uint32_t)(g_layouts[i].fields - g_fields) : 0;
        saved.count = g_layouts[i].count;
        saved.size = g_layouts[i].size;
        saved.technique = g_keys[i].technique;
        saved.pass = g_keys[i].pass;
        saved.stage = g_keys[i].stage;
        saved.full_noted = g_full_noted ? 1 : 0;
        memcpy(out, &saved, sizeof(saved));
        out += sizeof(saved);
    }

    memcpy(out, g_fields, sizeof(port_globals_field_t) * (size_t)g_field_count);
}

bool port_globals_state_load(const uint8_t* in, size_t size)
{
    uint32_t layouts = 0;
    uint32_t fields = 0;

    if (size < sizeof(uint32_t) * 2)
        return false;

    memcpy(&layouts, in, sizeof(layouts));
    memcpy(&fields, in + sizeof(layouts), sizeof(fields));

    if (layouts > (uint32_t)LAYOUTS_MAX || fields > (uint32_t)FIELDS_MAX ||
        size != sizeof(uint32_t) * 2 + sizeof(saved_layout_t) * (size_t)layouts + sizeof(port_globals_field_t) * (size_t)fields)
        return false;

    port_globals_reset();
    in += sizeof(uint32_t) * 2;

    const uint8_t* const field_data = in + sizeof(saved_layout_t) * (size_t)layouts;

    memcpy(g_fields, field_data, sizeof(port_globals_field_t) * (size_t)fields);
    g_field_count = (int)fields;

    for (uint32_t i = 0; i < layouts; ++i)
    {
        saved_layout_t saved;

        memcpy(&saved, in + sizeof(saved_layout_t) * (size_t)i, sizeof(saved));

        if (saved.first_field > fields || saved.count > fields - saved.first_field)
        {
            port_globals_reset();
            return false;
        }

        g_keys[i] = { saved.set, saved.technique, saved.pass, saved.stage };
        g_layouts[i].fields = g_fields + saved.first_field;
        g_layouts[i].count = saved.count;
        g_layouts[i].size = saved.size;
        g_full_noted = g_full_noted || saved.full_noted;
        index_add((int)i);
        g_layout_count = (int)i + 1;
    }

    return true;
}

static uint32_t round_up(uint32_t value, uint32_t step)
{
    return (value + step - 1) / step * step;
}

static bool globals_buffer(const dxbc_rdef_t* rdef, dxbc_cbuffer_t* out)
{
    for (uint32_t i = 0; i < rdef->buffer_count; ++i)
        if (dxbc_rdef_cbuffer(rdef, i, out) && out->name && !strcmp(out->name, GLOBALS_NAME))
            return true;

    return false;
}

static bool foam_set(const char* set, int technique)
{
    const char* const bare = set && set[0] == ',' ? set + 1 : set;
    const size_t length = sizeof(FOAM_SET) - 1;

    if (!bare || strncmp(bare, FOAM_SET, length) || (bare[length] && bare[length] != '#'))
        return false;

    for (const int t : FOAM_TECHNIQUES)
        if (t == technique)
            return true;

    return false;
}

static bool keeps_foam_flag(const dxbc_rdef_t* rdef, const dxbc_cbuffer_t* buffer, const char* set, int technique, int stage)
{
    if (stage != STAGE_VERTEX)
        return false;

    if (foam_set(set, technique))
        return true;

    for (uint32_t v = 0; v < buffer->variable_count; ++v)
    {
        dxbc_variable_t variable;

        if (dxbc_rdef_variable(rdef, buffer, v, &variable) && (variable.flags & VARIABLE_USED) && variable.name &&
            !strncmp(variable.name, FOAM_MASK, sizeof(FOAM_MASK) - 1))
            return true;
    }

    return false;
}

bool port_globals_layout(const char* set, int technique, int stage, const uint8_t* dxbc, uint32_t size, port_globals_field_t* fields, uint32_t capacity,
    port_globals_t* out)
{
    dxbc_container_t container;
    dxbc_rdef_t rdef;
    dxbc_cbuffer_t buffer;

    out->fields = fields;
    out->count = 0;
    out->size = 0;

    if (!dxbc || !dxbc_parse_container(dxbc, size, &container))
        return false;

    const dxbc_chunk_t* const chunk = dxbc_find_chunk(&container, DXBC_TAG_RDEF);

    if (!chunk || !dxbc_parse_rdef(chunk, &rdef) || !globals_buffer(&rdef, &buffer))
        return true;

    uint32_t at = 0;
    bool row_after = false;
    const bool foam = keeps_foam_flag(&rdef, &buffer, set, technique, stage);

    for (uint32_t v = 0; v < buffer.variable_count; ++v)
    {
        dxbc_variable_t variable;
        dxbc_type_t type = {};

        if (!dxbc_rdef_variable(&rdef, &buffer, v, &variable))
            continue;

        const bool used = (variable.flags & VARIABLE_USED) != 0;
        const bool foam_flag = variable.name && !strcmp(variable.name, FOAM_FLAG);

        if (!used && !(foam && foam_flag))
            continue;

        dxbc_rdef_type(&rdef, variable.type_offset, &type);

        const bool whole_rows = type.elements > 0 || type.type_class == CLASS_STRUCT;
        const bool matrix = type.type_class == CLASS_MATRIX_ROWS || type.type_class == CLASS_MATRIX_COLUMNS;

        at = round_up(at, GLOBALS_ALIGN);

        if (whole_rows || matrix || row_after || at % GLOBALS_ROW + variable.size > GLOBALS_ROW)
            at = round_up(at, GLOBALS_ROW);

        if (out->count >= capacity)
            return false;

        port_globals_field_t& field = fields[out->count++];

        field.pc_offset = variable.offset;
        field.size = (variable.size & PORT_GLOBALS_SIZE) | (foam_flag ? (used ? PORT_GLOBALS_SOURCE : PORT_GLOBALS_KEPT) : 0);
        field.ps4_offset = at;
        at += variable.size;
        row_after = whole_rows;
    }

    out->size = at;
    return true;
}

void port_globals_record(const char* set, int technique, int pass, int stage, const uint8_t* dxbc, uint32_t size)
{
    const uint64_t key = set_hash(set);

    if (!key || !dxbc || find(key, technique, pass, stage) >= 0)
        return;

    if (g_layout_count >= LAYOUTS_MAX)
    {
        if (!g_full_noted)
            log_strict("maps", "Too many shader constant layouts (%d)", LAYOUTS_MAX);

        g_full_noted = true;
        return;
    }

    port_globals_t layout;

    if (!port_globals_layout(set, technique, stage, dxbc, size, g_fields + g_field_count, (uint32_t)(FIELDS_MAX - g_field_count), &layout))
    {
        const bool full = layout.count > 0 || g_field_count >= FIELDS_MAX;

        if (full && !g_full_noted)
            log_strict("maps", "Too many shader constant fields (%d)", FIELDS_MAX);

        g_full_noted = g_full_noted || full;
        return;
    }

    const port_globals_t* const built_in = g_table_count ? table_find(key, technique, pass, stage) : nullptr;

    if (built_in && same_layout(&layout, built_in))
        return;

    g_field_count += (int)layout.count;
    g_keys[g_layout_count] = { key, (uint8_t)technique, (uint8_t)pass, (uint8_t)stage };
    g_layouts[g_layout_count] = layout;
    index_add(g_layout_count++);
}

static bool table_less(const table_layout_t& entry, uint64_t set, int technique, int pass, int stage)
{
    if (entry.set != set)
        return entry.set < set;

    if (entry.technique != technique)
        return entry.technique < technique;

    if (entry.pass != pass)
        return entry.pass < pass;

    return entry.stage < stage;
}

static const port_globals_t* table_find(uint64_t set, int technique, int pass, int stage)
{
    uint32_t low = 0;
    uint32_t high = g_table_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (table_less(g_table[middle], set, technique, pass, stage))
            low = middle + 1;
        else
            high = middle;
    }

    if (low < g_table_count)
    {
        const table_layout_t& entry = g_table[low];

        if (entry.set == set && entry.technique == technique && entry.pass == pass && entry.stage == stage)
            return &entry.globals;
    }

    return nullptr;
}

bool port_globals_load_table(uint8_t* data, size_t size)
{
    if (!data || size < sizeof(table_header_t))
        return false;

    const table_header_t* const header = (const table_header_t*)data;
    const size_t layouts_size = (size_t)header->layouts * sizeof(table_layout_t);
    const size_t fields_size = (size_t)header->fields * sizeof(port_globals_field_t);

    if (memcmp(header->magic, TABLE_MAGIC, sizeof(TABLE_MAGIC)) || header->version != TABLE_VERSION ||
        sizeof(table_header_t) + layouts_size + fields_size != size)
        return false;

    table_layout_t* const layouts = (table_layout_t*)(data + sizeof(table_header_t));
    port_globals_field_t* const fields = (port_globals_field_t*)(data + sizeof(table_header_t) + layouts_size);

    for (uint32_t i = 0; i < header->layouts; ++i)
    {
        const uint64_t first = (uint64_t)(uintptr_t)layouts[i].globals.fields;

        if (first + layouts[i].globals.count > header->fields || (i && table_less(layouts[i], layouts[i - 1].set, layouts[i - 1].technique, layouts[i - 1].pass,
                                                                         layouts[i - 1].stage)))
            return false;

        layouts[i].globals.fields = fields + first;
    }

    g_table = layouts;
    g_table_count = header->layouts;
    return true;
}

const port_globals_t* port_globals_find(const char* set, int technique, int pass, int stage)
{
    const uint64_t key = set_hash(set);
    const int index = find(key, technique, pass, stage);

    if (index >= 0)
        return &g_layouts[index];

    return g_table_count ? table_find(key, technique, pass, stage) : nullptr;
}

static bool table_has_set(uint64_t set)
{
    uint32_t low = 0;
    uint32_t high = g_table_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (g_table[middle].set < set)
            low = middle + 1;
        else
            high = middle;
    }

    return low < g_table_count && g_table[low].set == set;
}

bool port_globals_known(const char* set)
{
    const uint64_t key = set_hash(set);

    if (g_table_count && table_has_set(key))
        return true;

    for (int i = 0; i < g_layout_count; ++i)
        if (g_keys[i].set == key)
            return true;

    return false;
}

uint32_t port_globals_pack(const port_globals_t* layout, const uint8_t* pc, uint32_t pc_size, uint8_t* out, const uint8_t* kept, uint32_t kept_size)
{
    memset(out, 0, layout->size);

    for (uint32_t i = 0; i < layout->count; ++i)
    {
        const port_globals_field_t& field = layout->fields[i];
        const uint32_t size = field.size & PORT_GLOBALS_SIZE;

        if (field.ps4_offset >= layout->size)
            continue;

        const uint32_t room = layout->size - field.ps4_offset;

        if ((field.size & PORT_GLOBALS_KEPT) && kept && kept_size)
        {
            const uint32_t bytes = kept_size < size ? kept_size : size;

            memcpy(out + field.ps4_offset, kept, bytes < room ? bytes : room);
            continue;
        }

        if ((field.size & PORT_GLOBALS_KEPT) || field.pc_offset >= pc_size)
            continue;

        uint32_t bytes = field.pc_offset + size <= pc_size ? size : pc_size - field.pc_offset;

        if (bytes > room)
            bytes = room;

        memcpy(out + field.ps4_offset, pc + field.pc_offset, bytes);
    }

    return layout->size;
}

uint32_t port_globals_source(const port_globals_t* layout, const uint8_t* pc, uint32_t pc_size, uint8_t* value, uint32_t capacity)
{
    for (uint32_t i = 0; i < layout->count; ++i)
    {
        const port_globals_field_t& field = layout->fields[i];

        if (!(field.size & PORT_GLOBALS_SOURCE) || field.pc_offset >= pc_size)
            continue;

        uint32_t bytes = field.size & PORT_GLOBALS_SIZE;

        if (field.pc_offset + bytes > pc_size)
            bytes = pc_size - field.pc_offset;

        if (bytes > capacity)
            bytes = capacity;

        memcpy(value, pc + field.pc_offset, bytes);
        return bytes;
    }

    return 0;
}
