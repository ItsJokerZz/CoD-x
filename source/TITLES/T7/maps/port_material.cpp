#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/xpak.hpp"

#include <stdio.h>

static constexpr uint32_t PC_SIZE = 672;
static constexpr uint32_t PS4_SIZE = 664;
static constexpr uint32_t PC_BUFFER = 72;
static constexpr uint32_t PS4_BUFFER = 40;
static constexpr char PC_GLOBALS[] = "$Globals";
static constexpr char PS4_GLOBALS[] = "__GLOBAL_CB__";
static constexpr uint32_t TEXTURE_ENTRY = 32;
static constexpr uint64_t BUFFER_DATA = 40;
static constexpr uint64_t BUFFER_SIZE = 48;
static constexpr uint64_t BUFFER_NAME = 56;
static constexpr uint64_t SET_HEADER = 112;
static constexpr uint64_t SET_TECHNIQUES = 16;
static constexpr int TECHNIQUES = 12;
static constexpr uint64_t PC_TECHNIQUE = 720;
static constexpr uint64_t TECHNIQUE_FIRST_PASS = 8;
static constexpr uint64_t POINTER = 8;
static constexpr uint64_t PC_PASS = 88;
static constexpr int PS4_PASSES = 2;
static constexpr uint64_t PASS_VERTEX = 24;
static constexpr uint64_t PASS_PIXEL = 32;
static constexpr uint64_t SHADER_PROGRAM = 24;
static constexpr uint64_t SHADER_PROGRAM_SIZE = 32;
static constexpr int STAGE_VERTEX = 1;
static constexpr int STAGE_PIXEL = 2;
static constexpr int STAGES = 3;
static constexpr uint64_t CONSTANT_BUFFERS = 0x30;
static constexpr uint64_t TECHNIQUE_STRIDE = 48;
static constexpr uint64_t STAGE_STRIDE = 16;
static constexpr uint64_t PASS_STRIDE = 8;
static constexpr uint64_t TECHSET_FIELD = 0x278;

struct kept_value_t
{
    uint8_t  bytes[PORT_GLOBALS_VALUE_MAX];
    uint32_t size;
};

struct pass_code_t
{
    bool     compiled[TECHNIQUES][PS4_PASSES][STAGES];
    bool     any;
};

static void kept_value(port_t* p, uint64_t root, const char* set, const pass_code_t* code, kept_value_t* out)
{
    out->size = 0;

    for (int i = 0; i < TECHNIQUES; ++i)
        for (int j = 0; j < STAGES; ++j)
            for (int k = 0; k < PS4_PASSES; ++k)
            {
                if (!code->compiled[i][k][j])
                    continue;

                const uint64_t field = root + CONSTANT_BUFFERS + (uint64_t)i * TECHNIQUE_STRIDE + (uint64_t)j * STAGE_STRIDE + (uint64_t)k * PASS_STRIDE;
                uint64_t buffer;

                if (!port_q(p, field) || !port_follow(p, field, &buffer))
                    continue;

                const port_globals_t* const layout = port_globals_find(set, i, k, j);

                if (!layout)
                    continue;

                const uint64_t data_pointer = port_q(p, buffer + BUFFER_DATA);
                const uint32_t size = port_d(p, buffer + BUFFER_SIZE);
                uint64_t data_at = ZB_NO_FILE;

                if (data_pointer == PORT_INLINE)
                    data_at = buffer + PC_BUFFER;
                else if (data_pointer && !port_follow(p, buffer + BUFFER_DATA, &data_at))
                    data_at = ZB_NO_FILE;

                if (data_at == ZB_NO_FILE || !size || data_at + size > p->zone_size)
                    continue;

                uint8_t found[PORT_GLOBALS_VALUE_MAX];
                const uint32_t bytes = port_globals_source(layout, p->zone + data_at, size, found, sizeof(found));

                if (bytes > out->size)
                {
                    memcpy(out->bytes, found, bytes);
                    out->size = bytes;
                }
            }
}

static bool constant_buffer(port_t* p, zb_rewrite_t* rw, zb_struct_t* material, uint32_t ps4_field, uint64_t field, bool inline_struct, const port_globals_t* layout,
    const kept_value_t* kept)
{
    const pcwalk_span_t* struct_read = nullptr;
    uint64_t buffer;

    if (inline_struct)
    {
        struct_read = zb_rw_take_size(rw, PC_BUFFER);

        if (!struct_read)
            return false;

        buffer = struct_read->file;
    }
    else if (!port_follow(p, field, &buffer))
    {
        return zb_rw_fail(rw, "constant buffer pointer at 0x%llx does not resolve", (unsigned long long)field);
    }

    const uint64_t data_pointer = port_q(p, buffer + 40);
    const uint32_t size = port_d(p, buffer + 48);
    const uint64_t name_pointer = port_q(p, buffer + 56);
    const uint8_t* data = nullptr;
    const pcwalk_span_t* data_read = nullptr;

    if (data_pointer && size)
    {
        if (data_pointer == PORT_INLINE)
        {
            if (inline_struct)
            {
                data_read = zb_rw_take_size(rw, size);

                if (!data_read)
                    return false;

                data = p->zone + data_read->file;
            }
            else
            {
                data = p->zone + buffer + PC_BUFFER;
            }
        }
        else
        {
            uint64_t at;

            if (!port_follow(p, buffer + 40, &at))
                return zb_rw_fail(rw, "constant buffer data pointer does not resolve");

            data = p->zone + at;
        }
    }

    const pcwalk_span_t* name_read = nullptr;
    uint64_t name_at = ZB_NO_FILE;

    if (name_pointer == PORT_INLINE)
    {
        if (inline_struct)
        {
            name_read = zb_rw_take_kind(rw, PCWALK_SPAN_STRING);

            if (!name_read)
                return false;

            name_at = name_read->file;
        }
        else
        {
            name_at = buffer + PC_BUFFER + (data_pointer == PORT_INLINE ? size : 0);
        }
    }
    else if (name_pointer && !port_follow(p, buffer + 56, &name_at))
    {
        name_at = ZB_NO_FILE;
    }

    const char* const name = name_at != ZB_NO_FILE ? (const char*)(p->zone + name_at) : nullptr;
    uint8_t* packed = nullptr;

    if (data && layout && layout->size && name && (!strcmp(name, PC_GLOBALS) || (!strcmp(name, PS4_GLOBALS) && size != layout->size)))
    {
        packed = (uint8_t*)codx_malloc(layout->size);

        if (!packed)
            return zb_rw_fail(rw, "out of memory for a repacked constant buffer");

        port_globals_pack(layout, data, size, packed, kept ? kept->bytes : nullptr, kept ? kept->size : 0);
        data = packed;
    }

    const uint32_t data_size = data ? (packed ? layout->size : size) : 0;
    zb_struct_t cb;

    if (struct_read ? !zb_struct_rebuild(&cb, rw, struct_read, PS4_BUFFER, false) : !zb_struct_insert(&cb, rw, PS4_BUFFER, false))
        return false;

    if (struct_read)
        zb_struct_move(&cb, 32, 0, 40);
    else
        zb_struct_copy_file(&cb, buffer + 32, 0, 40);

    zb_struct_u32(&cb, 16, data_size);

    char pool_key[64];
    uint32_t data_pool = ZB_NONE;
    bool data_pooled = false;

    if (data_size)
    {
        snprintf(pool_key, sizeof(pool_key), "cbdata:%016llx:%u", (unsigned long long)t7_xxhash64(data, data_size, 0), data_size);
        data_pool = port_pool(p, pool_key, &data_pooled);

        if (data_pool == ZB_NONE)
        {
            zb_struct_abandon(&cb);
            return zb_rw_fail(rw, "out of memory for pools");
        }
    }

    if (!data_size)
        zb_struct_marker(&cb, 8, 0);
    else if (data_pooled)
        zb_struct_pointer(&cb, 8, zb_pool_target(data_pool));
    else
        zb_struct_marker(&cb, 8, PORT_INLINE);

    zb_struct_marker(material, ps4_field, PORT_INLINE);

    const char* const ps4_name = name && !strcmp(name, PC_GLOBALS) ? PS4_GLOBALS : name;
    char name_key[PORT_TEXT_SIZE];
    uint32_t name_pool = ZB_NONE;
    bool name_pooled = false;

    if (ps4_name)
    {
        snprintf(name_key, sizeof(name_key), "string:%s", ps4_name);
        name_pool = port_pool(p, name_key, &name_pooled);

        if (name_pool == ZB_NONE)
        {
            zb_struct_abandon(&cb);
            return zb_rw_fail(rw, "out of memory for pools");
        }
    }

    if (!ps4_name)
        zb_struct_marker(&cb, 24, 0);
    else if (name_pooled)
        zb_struct_pointer(&cb, 24, zb_pool_target(name_pool));
    else
        zb_struct_marker(&cb, 24, PORT_INLINE);

    if (!zb_struct_commit(&cb))
        return false;

    if (data_size && !data_pooled)
    {
        zb_struct_t bytes;

        if (data_read ? !zb_struct_rebuild(&bytes, rw, data_read, data_size, false) : !zb_struct_insert(&bytes, rw, data_size, false))
            return false;

        zb_struct_write(&bytes, 0, data, data_size);
        zb_struct_pool(&bytes, data_pool, 0);

        if (data_read)
            zb_struct_map_source(&bytes, 0, 0, 1);

        if (!zb_struct_commit(&bytes))
            return false;

        port_pool_define(p, data_pool);
    }

    if (ps4_name && !name_pooled)
    {
        const uint32_t length = (uint32_t)strlen(ps4_name) + 1;
        zb_struct_t text;

        if (name_read ? !zb_struct_rebuild(&text, rw, name_read, length, false) : !zb_struct_insert(&text, rw, length, false))
            return false;

        zb_struct_write(&text, 0, ps4_name, length);
        zb_struct_pool(&text, name_pool, 0);

        if (name_read)
            zb_struct_map_source(&text, 0, 0, (uint32_t)(name_read->size < length ? name_read->size : length));

        if (!zb_struct_commit(&text))
            return false;

        port_pool_define(p, name_pool);
    }

    return true;
}

static bool inline_techset(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const header = zb_rw_peek(rw, 0);

    if (!header)
        return false;

    if (port_techset_is_stub(p, header))
        return port_techset_stub(p, rw);

    if (p->options.shaders)
        return port_techset_build(p, rw);

    return zb_rw_fail(rw, "embedded technique set has shaders and shader translation is off");
}

static bool textures(port_t* p, zb_rewrite_t* rw, zb_struct_t* material, uint64_t root)
{
    const uint64_t table_field = root + 0x280;
    const uint64_t table_pointer = port_q(p, table_field);
    const uint32_t count = port_b(p, root + 0x270);

    if (!table_pointer || !count)
        return true;

    if (table_pointer != PORT_INLINE)
    {
        uint64_t shared;

        if (port_fallout_of(p, table_field, false, true, false) && port_follow(p, table_field, &shared))
        {
            for (uint32_t e = 0; e < count; ++e)
            {
                const uint64_t v = port_q(p, shared + TEXTURE_ENTRY * (uint64_t)e);

                if (v == PORT_INLINE || v == PORT_INLINE_ALIAS)
                    return zb_rw_fail(rw, "shared texture table loads images inline; copying it is not supported");
            }

            zb_struct_marker(material, 0x278, PORT_INLINE);

            zb_struct_t copy;

            if (!zb_struct_insert(&copy, rw, TEXTURE_ENTRY * count, false) || !zb_struct_copy_file(&copy, shared, 0, TEXTURE_ENTRY * count))
                return false;

            return zb_struct_commit(&copy);
        }

        return true;
    }

    const pcwalk_span_t* const table_read = zb_rw_take_size(rw, (uint64_t)TEXTURE_ENTRY * count);
    zb_struct_t table;

    if (!table_read || !zb_struct_rebuild(&table, rw, table_read, TEXTURE_ENTRY * count, false) || !zb_struct_move_all(&table))
        return false;

    struct load_t
    {
        bool            inl;
        port_fallout_t* fallout;
        port_sub_t*     sub;
    };

    load_t loads[256];

    for (uint32_t e = 0; e < count; ++e)
    {
        const uint64_t entry = table_read->file + TEXTURE_ENTRY * (uint64_t)e;
        const uint64_t v = port_q(p, entry);

        loads[e] = { false, nullptr, nullptr };

        if (v == PORT_INLINE || v == PORT_INLINE_ALIAS)
        {
            loads[e].inl = true;
            continue;
        }

        port_fallout_t* const f = port_fallout_of(p, entry, true, false, false);
        port_sub_t* const sub = f ? port_rehome_sub(f, entry) : nullptr;

        if (sub && p->walk->registrations[sub->registration].type == PORT_IMAGE && !sub->claimed)
        {
            sub->claimed = true;

            uint64_t at;

            if (port_follow(p, entry, &at) && port_fallout_contains(p, f, at))
                zb_struct_copy_file(&table, at, TEXTURE_ENTRY * e, 8);

            zb_struct_marker(&table, TEXTURE_ENTRY * e, PORT_INLINE);
            loads[e] = { false, f, sub };
        }
    }

    if (!zb_struct_commit(&table))
        return false;

    for (uint32_t e = 0; e < count; ++e)
    {
        if (loads[e].inl)
        {
            if (!port_image(p, rw))
                return false;
        }
        else if (loads[e].fallout)
        {
            if (!zb_rw_flush(rw))
                return false;

            zb_rewrite_t rehome;

            zb_rewrite_init(&rehome, p->b, rw->asset, loads[e].fallout->asset);
            zb_rewrite_range(&rehome, loads[e].sub->first, rehome.count);

            if (!port_image(p, &rehome) || !zb_rw_finish_at(&rehome, loads[e].sub->end))
                return zb_rw_fail(rw, "%s", p->b->error);
        }
    }

    return true;
}

static bool table(port_t* p, zb_rewrite_t* rw, zb_struct_t* material, uint64_t field, uint32_t ps4_field, uint32_t size)
{
    const uint64_t value = port_q(p, field);

    if (!value || !size)
        return true;

    if (value == PORT_INLINE)
        return zb_rw_copy_checked(rw, size);

    uint64_t shared;

    if (port_fallout_of(p, field, false, true, false) && port_follow(p, field, &shared))
    {
        zb_struct_marker(material, ps4_field, PORT_INLINE);

        zb_struct_t copy;

        if (!zb_struct_insert(&copy, rw, size, false) || !zb_struct_copy_file(&copy, shared, 0, size))
            return false;

        return zb_struct_commit(&copy);
    }

    return true;
}

struct console_set_t
{
    bool active;
    bool compiled;
    char pc[PORT_TEXT_SIZE];
    char ps4[PORT_TEXT_SIZE];
};

static void console_set(port_t* p, uint64_t root, console_set_t* out)
{
    int32_t type = 0;
    const char* const referenced = port_referenced(p, root + 0x278, &type);

    memset(out, 0, sizeof(*out));

    if (!referenced || type != PORT_TECHSET)
        return;

    snprintf(out->pc, sizeof(out->pc), "%s%s", referenced[0] == ',' ? "" : ",", referenced);
    zb_ps4_name(PORT_TECHSET, out->pc, out->ps4, sizeof(out->ps4));
    out->active = !port_set_rebuilt(p, referenced) && strcmp(out->ps4, out->pc) != 0;
    out->compiled = !out->active && (port_pssl_set(p, out->pc) || zb_compiled_set(out->pc));
}

static void record_stage(port_t* p, const char* set, int technique, int pass, int stage, uint64_t field)
{
    uint64_t shader;
    uint64_t program;

    if (!port_q(p, field) || !port_follow(p, field, &shader) || !port_q(p, shader + SHADER_PROGRAM) || !port_follow(p, shader + SHADER_PROGRAM, &program))
        return;

    const uint32_t size = port_d(p, shader + SHADER_PROGRAM_SIZE);

    if (program + size <= p->zone_size)
        port_globals_record(set, technique, pass, stage, p->zone + program, size);
}

static void pass_code(const console_set_t* console, pass_code_t* out)
{
    memset(out, 0, sizeof(*out));

    for (int t = 0; t < TECHNIQUES; ++t)
        for (int k = 0; k < PS4_PASSES; ++k)
            for (int j = 0; j < STAGES; ++j)
            {
                const bool compiled = console->active || port_pssl_stage(console->pc, t, k, j, console->compiled);

                out->compiled[t][k][j] = compiled;
                out->any = out->any || compiled;
            }
}

static bool span_ahead(zb_rewrite_t* rw, uint32_t ahead, const pcwalk_span_t** out)
{
    if (rw->position + ahead >= rw->count)
        return false;

    *out = zb_rw_peek(rw, ahead);
    return *out != nullptr;
}

static void inline_set_layouts(port_t* p, zb_rewrite_t* rw, uint64_t root, const char* set)
{
    uint32_t ahead = 0;

    for (int i = 0; i < TECHNIQUES; ++i)
        for (int j = 0; j < STAGES; ++j)
            for (int k = 0; k < PS4_PASSES; ++k)
            {
                const uint64_t field = root + CONSTANT_BUFFERS + TECHNIQUE_STRIDE * i + STAGE_STRIDE * j + PASS_STRIDE * k;

                if (port_q(p, field) != PORT_INLINE)
                    continue;

                const pcwalk_span_t* buffer;

                if (!span_ahead(rw, ahead++, &buffer) || buffer->size != PC_BUFFER)
                    return;

                if (port_q(p, buffer->file + BUFFER_DATA) == PORT_INLINE && port_d(p, buffer->file + BUFFER_SIZE))
                    ++ahead;

                if (port_q(p, buffer->file + BUFFER_NAME) == PORT_INLINE)
                    ++ahead;
            }

    const pcwalk_span_t* header;

    if (!span_ahead(rw, ahead++, &header) || header->kind != PCWALK_SPAN_READ || header->size != SET_HEADER || port_techset_is_stub(p, header))
        return;

    int pending[TECHNIQUES];
    int pending_count = 0;

    for (int t = 0; t < TECHNIQUES; ++t)
        if (port_q(p, header->file + SET_TECHNIQUES + POINTER * t) == PORT_INLINE)
            pending[pending_count++] = t;

    const pcwalk_span_t* span;
    int next = 0;

    while (next < pending_count && span_ahead(rw, ahead++, &span))
    {
        if (span->kind != PCWALK_SPAN_READ || span->size != PC_TECHNIQUE || !port_technique_like(p, span->file))
            continue;

        const int technique = pending[next++];

        for (int pass = 0; pass < PS4_PASSES; ++pass)
        {
            const uint64_t at = span->file + TECHNIQUE_FIRST_PASS + PC_PASS * pass;

            record_stage(p, set, technique, pass, STAGE_VERTEX, at + PASS_VERTEX);
            record_stage(p, set, technique, pass, STAGE_PIXEL, at + PASS_PIXEL);
        }
    }
}

bool port_material(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const root_read = zb_rw_take_size(rw, PC_SIZE);

    if (!root_read)
        return false;

    const uint64_t root = root_read->file;

    console_set_t console;

    console_set(p, root, &console);

    zb_struct_t material;

    if (!zb_struct_rebuild(&material, rw, root_read, PS4_SIZE, false) || !zb_struct_move(&material, 0, 0, 0x20) || !zb_struct_move(&material, 0x24, 0x20, 8) ||
        !zb_struct_move(&material, 0x30, 0x28, 0x270))
        return false;

    bool ok = true;

    if (port_q(p, root) == PORT_INLINE)
    {
        const pcwalk_span_t* const name_read = zb_rw_peek(rw, 0);
        const char* const text = name_read && name_read->kind == PCWALK_SPAN_STRING ? (const char*)(p->zone + name_read->file) : nullptr;
        char renamed[PORT_TEXT_SIZE];

        if (text)
            zb_ps4_name(PORT_MATERIAL, text, renamed, sizeof(renamed));

        if (text && strcmp(text, renamed))
            ok = zb_rw_take(rw) && port_string_rebuild(rw, name_read, renamed);
        else
            ok = zb_rw_copy(rw, 1);
    }

    const uint64_t set_value = port_q(p, root + TECHSET_FIELD);

    if (ok && console.active && !port_globals_known(console.pc) && (set_value == PORT_INLINE || set_value == PORT_INLINE_ALIAS))
        inline_set_layouts(p, rw, root, console.pc);

    kept_value_t kept;
    pass_code_t code;

    pass_code(&console, &code);
    kept.size = 0;

    if (ok && code.any)
        kept_value(p, root, console.pc, &code, &kept);

    for (int i = 0; ok && i < 12; ++i)
        for (int j = 0; ok && j < 3; ++j)
            for (int k = 0; ok && k < 2; ++k)
            {
                const uint64_t field = root + 0x30 + (uint64_t)(i * 48 + j * 16 + k * 8);
                const uint64_t value = port_q(p, field);

                if (!value)
                    continue;

                if (value == PORT_INLINE_ALIAS)
                {
                    ok = zb_rw_fail(rw, "constant buffer slot (%d,%d,%d) uses an alias marker", i, j, k);
                    break;
                }

                const port_globals_t* const layout = code.compiled[i][k][j] ? port_globals_find(console.pc, i, k, j) : nullptr;

                ok = constant_buffer(p, rw, &material, (uint32_t)(field - root - 8), field, value == PORT_INLINE, layout, &kept);
            }

    const uint64_t techset = port_q(p, root + 0x278);

    if (ok && (techset == PORT_INLINE || techset == PORT_INLINE_ALIAS))
        ok = inline_techset(p, rw);

    ok = ok && textures(p, rw, &material, root);
    ok = ok && table(p, rw, &material, root + 0x288, 0x280, 8u * port_b(p, root + 0x271));
    ok = ok && table(p, rw, &material, root + 0x290, 0x288, 32u * port_b(p, root + 0x272));

    const uint64_t nested = port_q(p, root + 0x298);

    if (ok && (nested == PORT_INLINE || nested == PORT_INLINE_ALIAS))
        ok = port_material(p, rw);

    if (!ok)
    {
        zb_struct_abandon(&material);
        return false;
    }

    return zb_struct_commit(&material);
}
