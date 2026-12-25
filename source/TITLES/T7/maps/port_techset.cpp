#include "SHARED/core/bytes.hpp"
#include "TITLES/T7/maps/port.hpp"

#include "TITLES/T7/maps/xpak.hpp"
#include "SHARED/memory/arena.hpp"
#include "SHARED/shader/dxbc.hpp"
#include "SHARED/shader/gnm_program.hpp"
#include "SHARED/shader/translate.hpp"

#include <stdio.h>

static constexpr uint32_t HEADER = 112;
static constexpr uint32_t PC_TECHNIQUE = 720;
static constexpr uint32_t PS4_TECHNIQUE = 224;
static constexpr uint32_t PC_PASS = 88;
static constexpr uint32_t PS4_PASS = 104;
static constexpr uint32_t PC_SHADER = 40;
static constexpr uint32_t PS4_SHADER = 64;
static constexpr uint32_t PC_DECL = 120;
static constexpr uint32_t PS4_DECL = 2372;
static constexpr uint32_t STATE = 112;
static constexpr int PC_PASSES = 8;
static constexpr int PS4_PASSES = 2;
static constexpr int TECHNIQUES = 12;
static constexpr uint64_t TECHNIQUE_FIRST_PASS = 8;
static constexpr uint64_t PASS_VERTEX = 24;
static constexpr uint64_t PASS_PIXEL = 32;
static constexpr uint64_t SHADER_PROGRAM = 24;
static constexpr uint64_t SHADER_PROGRAM_SIZE = 32;
static constexpr int STAGE_VERTEX = 1;
static constexpr int STAGE_PIXEL = 2;
static constexpr uint8_t DXBC_TAG[4] = { 'D', 'X', 'B', 'C' };
static constexpr int KIND_CONSTANT = 4;
static constexpr int KIND_CODE_TEXTURE = 5;
static constexpr uint32_t VISIBLE_DECALS = 0x53;
static constexpr uint32_t USAGE_MAX = 64;
static constexpr int ARGS_MAX = 255;
static constexpr char PSSL_MAGIC[4] = { 'C', 'X', 'P', 'S' };
static constexpr uint32_t PSSL_VERSION = 1;
static constexpr uint32_t PSSL_NONE = 0xFFFFFFFFu;
static constexpr uint32_t PSSL_PASSES_COVERED = 2;
static constexpr int SHADER_CODES_MARKER = 1000;

enum pssl_piece_kind_t
{
    PSSL_VS_HEADER,
    PSSL_VS_CODE,
    PSSL_FETCH,
    PSSL_PS_HEADER,
    PSSL_PS_CODE,
    PSSL_USAGE,
    PSSL_PIECES
};

struct pssl_header_t
{
    char     magic[4];
    uint32_t version;
    uint32_t entries;
    uint32_t pieces;
    uint32_t entries_at;
    uint32_t pieces_at;
    uint32_t data_at;
    uint32_t data_size;
};

struct pssl_entry_t
{
    uint64_t key;
    uint32_t piece[PSSL_PIECES];
};

struct pssl_piece_t
{
    uint32_t offset;
    uint32_t size;
};

static const pssl_entry_t* g_pssl_entries = nullptr;
static uint32_t g_pssl_count = 0;
static const pssl_piece_t* g_pssl_pieces = nullptr;
static uint32_t g_pssl_piece_count = 0;
static const uint8_t* g_pssl_data = nullptr;
static uint32_t g_pssl_data_size = 0;

bool port_pssl_load(const uint8_t* data, size_t size)
{
    if (!data || size < sizeof(pssl_header_t))
        return false;

    pssl_header_t header;

    memcpy(&header, data, sizeof(header));

    if (memcmp(header.magic, PSSL_MAGIC, sizeof(PSSL_MAGIC)) || header.version != PSSL_VERSION || header.entries_at % 8 || header.pieces_at % 4 ||
        (uint64_t)header.entries_at + (uint64_t)header.entries * sizeof(pssl_entry_t) > size ||
        (uint64_t)header.pieces_at + (uint64_t)header.pieces * sizeof(pssl_piece_t) > size || (uint64_t)header.data_at + header.data_size > size)
        return false;

    const pssl_entry_t* const entries = (const pssl_entry_t*)(data + header.entries_at);
    const pssl_piece_t* const pieces = (const pssl_piece_t*)(data + header.pieces_at);

    for (uint32_t i = 0; i < header.pieces; ++i)
        if ((uint64_t)pieces[i].offset + pieces[i].size > header.data_size || pieces[i].offset % 4)
            return false;

    for (uint32_t i = 0; i < header.entries; ++i)
    {
        if (i && entries[i].key <= entries[i - 1].key)
            return false;

        for (uint32_t k = 0; k < PSSL_PIECES; ++k)
            if (entries[i].piece[k] != PSSL_NONE && entries[i].piece[k] >= header.pieces)
                return false;
    }

    g_pssl_entries = entries;
    g_pssl_count = header.entries;
    g_pssl_pieces = pieces;
    g_pssl_piece_count = header.pieces;
    g_pssl_data = data + header.data_at;
    g_pssl_data_size = header.data_size;

    return true;
}

static uint64_t pssl_key(const char* set, int technique, int pass, const uint8_t* vs, uint32_t vs_size, const uint8_t* ps, uint32_t ps_size)
{
    while (*set == ',')
        ++set;

    const uint64_t seed = zb_name_hash(set) ^ ((uint64_t)technique << 8 | (uint64_t)pass);
    const uint64_t vertex = t7_xxhash64(vs ? vs : (const uint8_t*)"", vs ? vs_size : 0, seed);

    return t7_xxhash64(ps ? ps : (const uint8_t*)"", ps ? ps_size : 0, vertex);
}

static const pssl_entry_t* pssl_find(uint64_t key)
{
    uint32_t low = 0;
    uint32_t high = g_pssl_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (g_pssl_entries[middle].key < key)
            low = middle + 1;
        else
            high = middle;
    }

    return low < g_pssl_count && g_pssl_entries[low].key == key ? &g_pssl_entries[low] : nullptr;
}

static const uint8_t* pssl_piece(const pssl_entry_t* entry, int kind, uint32_t* size)
{
    const uint32_t index = entry->piece[kind];

    if (index == PSSL_NONE)
    {
        *size = 0;
        return nullptr;
    }

    *size = g_pssl_pieces[index].size;

    return g_pssl_data + g_pssl_pieces[index].offset;
}

static bool translated_vertex(const char* set, int technique)
{
    if (technique != 2 && (technique < 8 || technique > 10))
        return false;

    while (*set == ',')
        ++set;

    return strncmp(set, "mc", 2) && !(set[0] == 'e' && set[1] && set[2] == '/');
}

static bool absent_code_texture(uint32_t code)
{
    return code == 0x47 || code == 0x48 || code == 0x49 || code == 0x4A || code == 0x63 || code == 0x64;
}

static bool absent_code_constant(uint32_t code)
{
    return code == 0x010000CE || code == 0x010000CF;
}

static uint32_t ps4_state_bits(uint32_t bits)
{
    if (bits == 0x07104C49)
        return 0x0FB25649;

    if (bits == 0x03104C49)
        return 0x07105649;

    return bits;
}

static bool decal_blend_bits(uint32_t bits)
{
    return ps4_state_bits(bits) != bits;
}

bool port_techset_is_stub(const port_t* p, const pcwalk_span_t* header)
{
    if (header->kind != PCWALK_SPAN_READ || header->size != HEADER)
        return false;

    for (int t = 0; t < TECHNIQUES; ++t)
        if (port_q(p, header->file + 16 + 8ull * t))
            return false;

    return true;
}

bool port_techset_stub(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const header = zb_rw_take_size(rw, HEADER);

    if (!header)
        return false;

    if (!port_techset_is_stub(p, header))
        return zb_rw_fail(rw, "technique set has techniques and shader translation is off");

    if (!zb_rw_copy_span(rw, header))
        return false;

    if (port_q(p, header->file) != PORT_INLINE)
        return true;

    const pcwalk_span_t* const name_read = zb_rw_take_kind(rw, PCWALK_SPAN_STRING);

    if (!name_read)
        return false;

    char renamed[PORT_TEXT_SIZE];

    zb_ps4_name(PORT_TECHSET, (const char*)(p->zone + name_read->file), renamed, sizeof(renamed));

    return port_string_rebuild(rw, name_read, renamed);
}

struct stage_t
{
    bool                present;
    bool                compiled;
    uint8_t*            dxbc;
    uint32_t            size;
    translate_options_t options;
    translate_result_t  result;
    bool                translated;
    uint32_t            absent[TRANSLATE_TEXTURES_MAX / 32];
    uint8_t             textures[TRANSLATE_TEXTURES_MAX];
    uint8_t             samplers[TRANSLATE_SAMPLERS_MAX];
    dxbc_signature_t    inputs;
    bool                has_inputs;
};

struct builder_t
{
    port_t*       p;
    zb_rewrite_t* rw;
    char          set_name[PORT_TEXT_SIZE];
    int           technique;
    bool          decal_blend;
    char          label[PORT_TEXT_SIZE];
};

static void stage_free(stage_t* s)
{
    if (s->translated && !s->compiled)
        translate_free(&s->result);

    codx_free(s->dxbc);
    s->dxbc = nullptr;
    s->translated = false;
}

static bool test_bit(const uint32_t* bits, uint32_t index)
{
    return index < TRANSLATE_TEXTURES_MAX && (bits[index / 32] >> (index % 32)) & 1;
}

static void set_bit(uint32_t* bits, uint32_t index)
{
    if (index < TRANSLATE_TEXTURES_MAX)
        bits[index / 32] |= 1u << (index % 32);
}

static bool stage_of(builder_t* b, uint64_t field, const uint8_t* args, uint32_t arg_bytes, int stage_index, stage_t* out)
{
    port_t* const p = b->p;

    memset(out, 0, sizeof(*out));
    memset(out->textures, TRANSLATE_SLOT_KEEP, sizeof(out->textures));
    memset(out->samplers, TRANSLATE_SLOT_KEEP, sizeof(out->samplers));

    uint64_t shader_at;

    if (!port_q(p, field) || !port_follow(p, field, &shader_at))
        return true;

    uint64_t program_at;

    if (!port_q(p, shader_at + 24) || !port_follow(p, shader_at + 24, &program_at))
        return zb_rw_fail(b->rw, "%s: a shader has no program", b->label);

    out->size = port_d(p, shader_at + 32);

    if (program_at + out->size > p->zone_size)
        return zb_rw_fail(b->rw, "%s: a shader program runs past the zone", b->label);

    out->dxbc = (uint8_t*)codx_malloc(out->size ? out->size : 1);

    if (!out->dxbc)
        return zb_rw_fail(b->rw, "out of memory for a shader program");

    memcpy(out->dxbc, p->zone + program_at, out->size);
    out->present = true;

    dxbc_container_t container;

    if (!dxbc_parse_container(out->dxbc, out->size, &container))
        return zb_rw_fail(b->rw, "%s: a shader program is not a DXBC container", b->label);

    const dxbc_chunk_t* const isgn = dxbc_find_chunk(&container, DXBC_TAG_ISGN);

    out->has_inputs = isgn && dxbc_parse_signature(isgn, &out->inputs);

    uint32_t material_textures[TRANSLATE_TEXTURES_MAX / 32] = {};
    uint32_t material_samplers = 0;
    uint32_t visible[TRANSLATE_TEXTURES_MAX / 32] = {};

    for (uint32_t i = 0; i + 16 <= arg_bytes; i += 16)
    {
        const uint16_t type = zb_read16(args + i);
        const uint16_t slot = zb_read16(args + i + 2);

        if ((type & 0xFF) != stage_index)
            continue;

        const int kind = type >> 8;

        if (kind == 2)
            set_bit(material_textures, slot);
        else if (kind == 3 && slot < 32)
            material_samplers |= 1u << slot;
        else if (kind == KIND_CODE_TEXTURE)
        {
            const uint32_t code = zb_read32(args + i + 8);

            if (absent_code_texture(code))
                set_bit(out->absent, slot);
            else if (code == VISIBLE_DECALS)
                set_bit(visible, slot);
        }
    }

    bool any_absent = false;

    for (uint32_t k = 0; k < TRANSLATE_TEXTURES_MAX / 32; ++k)
        any_absent = any_absent || out->absent[k];

    if (any_absent)
        for (uint32_t k = 0; k < TRANSLATE_TEXTURES_MAX / 32; ++k)
            out->absent[k] |= visible[k];

    uint32_t occupied_textures[TRANSLATE_TEXTURES_MAX / 32] = {};
    uint32_t occupied_samplers = 0;
    const dxbc_chunk_t* const rdef_chunk = dxbc_find_chunk(&container, DXBC_TAG_RDEF);
    dxbc_rdef_t rdef;

    if (rdef_chunk && dxbc_parse_rdef(rdef_chunk, &rdef))
    {
        for (uint32_t i = 0; i < rdef.binding_count; ++i)
        {
            dxbc_binding_t binding;

            if (!dxbc_rdef_binding(&rdef, i, &binding))
                continue;

            const bool texture = binding.type == 1 || binding.type == 2 || binding.type == 5 || binding.type == 7;
            const bool sampler = binding.type == 3;

            for (uint32_t r = binding.bind_point; r < binding.bind_point + binding.bind_count && r < TRANSLATE_TEXTURES_MAX; ++r)
            {
                if (texture && !test_bit(material_textures, r))
                    set_bit(occupied_textures, r);

                if (sampler && r < 32 && !(material_samplers >> r & 1))
                    occupied_samplers |= 1u << r;
            }
        }
    }

    uint32_t slot = 0;

    for (uint32_t r = 0; r < TRANSLATE_TEXTURES_MAX; ++r)
    {
        if (!test_bit(material_textures, r))
            continue;

        while (test_bit(occupied_textures, slot))
            ++slot;

        out->textures[r] = (uint8_t)slot++;
    }

    slot = 0;

    for (uint32_t r = 0; r < TRANSLATE_SAMPLERS_MAX; ++r)
    {
        if (!(material_samplers >> r & 1))
            continue;

        while (slot < 32 && (occupied_samplers >> slot & 1))
            ++slot;

        out->samplers[r] = (uint8_t)slot++;
    }

    return true;
}

static void compiled_stage(const pssl_entry_t* entry, stage_t* s, bool vertex)
{
    if (!s->present)
        return;

    uint32_t header_size;
    uint32_t code_size;
    uint32_t fetch_size = 0;
    const uint8_t* const header = pssl_piece(entry, vertex ? PSSL_VS_HEADER : PSSL_PS_HEADER, &header_size);
    const uint8_t* const code = pssl_piece(entry, vertex ? PSSL_VS_CODE : PSSL_PS_CODE, &code_size);
    const uint8_t* const fetch = vertex ? pssl_piece(entry, PSSL_FETCH, &fetch_size) : nullptr;

    memset(&s->result, 0, sizeof(s->result));
    s->result.status = TRANSLATE_OK;
    s->result.stage = vertex ? 0 : 1;
    s->result.header = (uint8_t*)header;
    s->result.header_size = header_size;
    s->result.code = (uint32_t*)code;
    s->result.code_size = code_size;
    s->result.program_size = code_size;
    s->result.fetch = (uint32_t*)fetch;
    s->result.fetch_size = fetch_size;
    s->translated = true;
    s->compiled = true;
}

static bool translate_stage(builder_t* b, stage_t* s, bool vertex)
{
    translate_default_options(&s->options);
    memcpy(s->options.texture_slot, s->textures, sizeof(s->textures));
    memcpy(s->options.sampler_slot, s->samplers, sizeof(s->samplers));
    memcpy(s->options.absent_textures, s->absent, sizeof(s->absent));

    const char* name = b->set_name;

    while (*name == ',')
        ++name;

    if (vertex)
    {
        if (!strncmp(name, "ei/", 3))
            s->options.instance_inputs = 0xFFFFFFFFu;
    }
    else
    {
        if (b->technique == 3 || b->technique == 4)
        {
            s->options.gbuffer_specular = true;
            s->options.gbuffer_decal = b->decal_blend;
        }

        if (b->technique == 9)
            s->options.target_format[0] = TRANSLATE_TARGET_32_GR;
    }

    if (!translate_dxbc(s->dxbc, s->size, &s->options, &s->result))
    {
        const translate_status_t status = s->result.status;
        char message[sizeof(s->result.message)];

        memcpy(message, s->result.message, sizeof(message));
        translate_free(&s->result);

        return zb_rw_fail(b->rw, "%s: technique %d %s shader does not translate (status %u: %s)", b->label, b->technique, vertex ? "vertex" : "pixel", status,
            message);
    }

    s->translated = true;

    return true;
}

static const char* usage_semantic(uint8_t usage, uint32_t* index)
{
    *index = 0;

    switch (usage)
    {
    case 0:
        return "POSITION";
    case 1:
        return "NORMAL";
    case 2:
        return "TANGENT";
    case 3:
        return "COLOR";
    case 10:
    case 11:
    case 12:
    case 13:
        *index = usage - 10u;
        return "TEXCOORD";
    case 27:
        return "SHARD_INDEX";
    case 28:
        return "BLENDWEIGHT";
    case 29:
        return "BLENDINDICES";
    default:
        return nullptr;
    }
}

static bool same_ci(const char* a, const char* b)
{
    while (*a && *b && (*a | 0x20) == (*b | 0x20))
    {
        ++a;
        ++b;
    }

    return !*a && !*b;
}

static void ps4_decl(builder_t* b, const uint8_t* pc, const stage_t* vs, uint8_t* decl)
{
    memset(decl, 0, PS4_DECL);

    const uint32_t count = pc[0] < PC_DECL - 2 ? pc[0] : PC_DECL - 2;
    uint32_t position[PC_DECL];

    for (uint32_t i = 0; i < count; ++i)
    {
        position[i] = 1000 + i;

        uint32_t index;
        const char* const semantic = usage_semantic(pc[2 + i], &index);

        if (!semantic)
        {
            port_warn(b->p, "%s: vertex stream usage %u has no known semantic (kept in PC order)", b->label, pc[2 + i]);
            continue;
        }

        if (!vs || !vs->has_inputs)
            continue;

        for (uint32_t e = 0; e < vs->inputs.count; ++e)
            if (same_ci(vs->inputs.elements[e].semantic, semantic) && vs->inputs.elements[e].semantic_index == index)
            {
                position[i] = e;
                break;
            }
    }

    uint32_t order[PC_DECL];

    for (uint32_t i = 0; i < count; ++i)
        order[i] = i;

    for (uint32_t i = 1; i < count; ++i)
    {
        const uint32_t v = order[i];
        uint32_t j = i;

        while (j && position[order[j - 1]] > position[v])
        {
            order[j] = order[j - 1];
            --j;
        }

        order[j] = v;
    }

    decl[0] = (uint8_t)count;

    for (uint32_t k = 0; k < count; ++k)
        decl[1 + k] = pc[2 + order[k]];
}

static bool renamed_string(builder_t* b, bool technique_name, char* original, size_t original_size)
{
    const pcwalk_span_t* const read = zb_rw_take_kind(b->rw, PCWALK_SPAN_STRING);

    if (!read)
        return false;

    const char* const text = (const char*)(b->p->zone + read->file);
    char renamed[PORT_TEXT_SIZE];

    if (original)
        snprintf(original, original_size, "%s", text);

    if (!technique_name)
    {
        zb_ps4_name(PORT_TECHSET, text, renamed, sizeof(renamed));
    }
    else
    {
        const char* const hash = strchr(text, '#');
        const char* const dot = hash ? strchr(hash, '.') : nullptr;

        if (!dot)
        {
            snprintf(renamed, sizeof(renamed), "%s", text);
        }
        else
        {
            char stem[PORT_TEXT_SIZE];

            snprintf(stem, sizeof(stem), "%.*s", (int)(dot - text), text);
            zb_ps4_name(PORT_TECHSET, stem, renamed, sizeof(renamed));

            const size_t used = strlen(renamed);

            snprintf(renamed + used, sizeof(renamed) - used, "%s", dot);
        }
    }

    return port_string_rebuild(b->rw, read, renamed);
}

static bool shader(builder_t* b, const translate_result_t* program, bool fetch)
{
    port_t* const p = b->p;
    const pcwalk_span_t* const read = zb_rw_take_size(b->rw, PC_SHADER);

    if (!read)
        return false;

    const uint64_t pc = read->file;

    if (program)
    {
        zb_struct_t s;

        if (!zb_struct_rebuild(&s, b->rw, read, PS4_SHADER, false) || !zb_struct_map_source(&s, 0, 0, 1) || !zb_struct_carry_pointer(&s, 0, 0) ||
            !zb_struct_carry_pointer(&s, 8, 8))
            return false;

        const bool has_fetch = fetch && program->fetch_size;

        zb_struct_marker(&s, 16, has_fetch ? PORT_INLINE : 0);
        zb_struct_u64(&s, 24, has_fetch ? program->fetch_size : 0);
        zb_struct_marker(&s, 32, PORT_INLINE);
        zb_struct_u64(&s, 40, program->code_size);
        zb_struct_marker(&s, 48, PORT_INLINE);
        zb_struct_u64(&s, 56, program->header_size);

        if (!zb_struct_commit(&s))
            return false;
    }

    const uint64_t names[2] = { pc, pc + 8 };

    for (uint64_t field : names)
    {
        if (port_q(p, field) != PORT_INLINE)
            continue;

        if (program ? !zb_rw_copy(b->rw, 1) : !zb_rw_take_kind(b->rw, PCWALK_SPAN_STRING))
            return false;
    }

    if (port_q(p, pc + 24) && !zb_rw_take_size(b->rw, port_d(p, pc + 32)))
        return false;

    if (!program)
        return true;

    if (!zb_rw_insert_bytes(b->rw, program->header, program->header_size, false) || !zb_rw_insert_bytes(b->rw, program->code, program->code_size, false))
        return false;

    return !(fetch && program->fetch_size) || zb_rw_insert_bytes(b->rw, program->fetch, program->fetch_size, false);
}

static uint32_t ps4_args(const uint8_t* args, uint32_t arg_bytes, const stage_t* vs, const stage_t* ps, uint8_t* out, bool* kept)
{
    uint32_t count = 0;

    for (uint32_t i = 0; i + 16 <= arg_bytes; i += 16)
    {
        uint8_t entry[16];

        memcpy(entry, args + i, 16);
        kept[i / 16] = false;

        const uint16_t type = zb_read16(entry);
        const int stage = type & 0xFF;
        const int kind = type >> 8;

        if (stage == 2)
            continue;

        const stage_t* const owner = stage == 0 ? vs : ps;
        const uint16_t slot = zb_read16(entry + 2);
        const uint32_t code = zb_read32(entry + 8);

        if ((kind == KIND_CODE_TEXTURE && owner && owner->present && test_bit(owner->absent, slot)) || (kind == KIND_CONSTANT && absent_code_constant(code)))
            continue;

        if (kind == 2 && owner && owner->present && slot < TRANSLATE_TEXTURES_MAX && owner->textures[slot] != TRANSLATE_SLOT_KEEP)
            zb_write16(entry + 2, owner->textures[slot]);
        else if (kind == 3 && owner && owner->present && slot < TRANSLATE_SAMPLERS_MAX && owner->samplers[slot] != TRANSLATE_SLOT_KEEP)
            zb_write16(entry + 2, owner->samplers[slot]);

        if (kind == 2 || kind == 3 || kind == 5 || kind == 6)
            zb_write32(entry + 4, 0);

        memcpy(out + 16 * count, entry, 16);
        kept[i / 16] = true;
        ++count;
    }

    return count;
}

static bool pass_has_shaders(const port_t* p, uint64_t pc)
{
    return port_q(p, pc + 24) || port_q(p, pc + 32) || port_q(p, pc + 48) || port_q(p, pc + 56) || port_q(p, pc + 64);
}

static bool arguments(builder_t* b, uint64_t pc, const uint8_t* ps4, uint32_t ps4_count, const bool* kept, bool emit)
{
    port_t* const p = b->p;
    const uint32_t count = port_b(p, pc + 72);
    const pcwalk_span_t* const read = zb_rw_take_size(b->rw, 16ull * count);

    if (!read)
        return false;

    const uint8_t* const entries = p->zone + read->file;

    if (emit && ps4_count)
    {
        zb_struct_t s;

        if (!zb_struct_rebuild(&s, b->rw, read, 16 * ps4_count, false))
            return false;

        zb_struct_write(&s, 0, ps4, 16 * ps4_count);
        zb_struct_map_source(&s, 0, 0, 1);

        uint32_t index = 0;

        for (uint32_t i = 0; i < count; ++i)
        {
            if (!kept[i])
                continue;

            if (!zb_read16(entries + 16 * i) && !zb_struct_carry_pointer(&s, 16 * i + 8, 16 * index + 8))
                return false;

            ++index;
        }

        if (!zb_struct_commit(&s))
            return false;
    }

    for (uint32_t i = 0; i < count; ++i)
    {
        if (zb_read16(entries + 16 * i) || zb_read64(entries + 16 * i + 8) != PORT_INLINE)
            continue;

        const pcwalk_span_t* const literal = zb_rw_take_size(b->rw, 16);

        if (!literal)
            return false;

        if (emit && kept[i] && !zb_rw_copy_span(b->rw, literal))
            return false;
    }

    return true;
}

static bool pass(builder_t* b, uint64_t technique_at, uint32_t pc_relative, zb_struct_t* technique, uint32_t ps4)
{
    port_t* const p = b->p;
    const uint64_t pc = technique_at + pc_relative;
    const uint64_t args_pointer = port_q(p, pc + 80);
    uint32_t arg_count = port_b(p, pc + 72);
    const uint8_t* args = nullptr;
    uint32_t arg_bytes = 0;
    uint64_t args_at;

    if (arg_count && args_pointer && port_follow(p, pc + 80, &args_at) && args_at + 16ull * arg_count <= p->zone_size)
    {
        args = p->zone + args_at;
        arg_bytes = 16 * arg_count;
    }

    stage_t vs;
    stage_t ps;
    uint32_t usage[USAGE_MAX];
    uint32_t usage_count = 0;
    uint8_t ps4_arg_bytes[16 * ARGS_MAX];
    bool kept[ARGS_MAX] = {};
    uint8_t decl[PS4_DECL];
    bool have_decl = false;
    bool ok = true;

    memset(&vs, 0, sizeof(vs));
    memset(&ps, 0, sizeof(ps));

    if (technique)
    {
        if (pass_has_shaders(p, pc))
        {
            if (port_q(p, pc + 48) || port_q(p, pc + 56) || port_q(p, pc + 64))
                return zb_rw_fail(b->rw, "%s: technique %d is tessellated; tessellation is not translated yet", b->label, b->technique);

            ok = stage_of(b, pc + 24, args, arg_bytes, 0, &vs) && stage_of(b, pc + 32, args, arg_bytes, 1, &ps);
            const int pass_index = (int)((pc_relative - 8) / PC_PASS);

            if (ok && vs.present)
                port_globals_record(b->set_name, b->technique, pass_index, 1, vs.dxbc, vs.size);

            if (ok && ps.present)
                port_globals_record(b->set_name, b->technique, pass_index, 2, ps.dxbc, ps.size);

            const pssl_entry_t* const compiled = ok && port_pssl_set(p, b->set_name) && pass_index < (int)PSSL_PASSES_COVERED
                ? pssl_find(pssl_key(b->set_name, b->technique, pass_index, vs.present ? vs.dxbc : nullptr, vs.size, ps.present ? ps.dxbc : nullptr, ps.size))
                : nullptr;

            if (compiled)
            {
                if (!translated_vertex(b->set_name, b->technique))
                    compiled_stage(compiled, &vs, true);

                compiled_stage(compiled, &ps, false);

                uint32_t usage_bytes;
                const uint8_t* const table = pssl_piece(compiled, PSSL_USAGE, &usage_bytes);

                usage_count = usage_bytes / 4 < USAGE_MAX ? usage_bytes / 4 : USAGE_MAX;

                if (table)
                    memcpy(usage, table, 4ull * usage_count);
            }

            ok = ok && (vs.compiled || !vs.present || translate_stage(b, &vs, true));
            ok = ok && (compiled || !ps.present || translate_stage(b, &ps, false));

            uint64_t decl_at;

            if (ok && vs.present && port_q(p, pc + 8) && port_follow(p, pc + 8, &decl_at))
            {
                ps4_decl(b, p->zone + decl_at, &vs, decl);
                have_decl = true;
            }

            if (ok && !compiled && vs.translated && ps.translated)
                usage_count = gnm_ps_usage_table(vs.result.header, vs.result.header_size, ps.result.header, ps.result.header_size, usage, USAGE_MAX);
        }

        if (ok)
            arg_count = ps4_args(args ? args : (const uint8_t*)"", arg_bytes, &vs, &ps, ps4_arg_bytes, kept);
    }

    if (ok && technique)
    {
        const uint64_t gs = port_q(p, pc + 40);

        if (gs)
            port_warn(p, "%s: technique %d uses a geometry shader, which the PS4 game has no stage for; the pass draws without it", b->label, b->technique);

        zb_struct_move(technique, pc_relative, ps4, 72);
        zb_struct_marker(technique, ps4 + 40, 0);
        zb_struct_u32(technique, ps4 + 72, usage_count);
        zb_struct_u32(technique, ps4 + 76, 0);
        zb_struct_marker(technique, ps4 + 80, usage_count ? PORT_INLINE : 0);
        zb_struct_move(technique, pc_relative + 72, ps4 + 88, 8);
        zb_struct_u8(technique, ps4 + 88, (uint8_t)arg_count);

        if (!arg_count)
            zb_struct_marker(technique, ps4 + 96, 0);
        else
            ok = zb_struct_carry_pointer(technique, pc_relative + 80, ps4 + 96);
    }

    static const struct
    {
        uint32_t field;
        int      stage;
    } order[] = { { 24, 0 }, { 48, 4 }, { 8, 5 }, { 32, 1 }, { 40, 2 }, { 56, 3 }, { 64, 3 } };

    const bool emit = technique != nullptr;

    for (const auto& o : order)
    {
        if (!ok)
            break;

        if (port_q(p, pc + o.field) != PORT_INLINE)
            continue;

        if (o.stage == 5)
        {
            const pcwalk_span_t* const read = zb_rw_take_size(b->rw, PC_DECL);

            if (!read)
            {
                ok = false;
                break;
            }

            if (emit)
            {
                if (!have_decl)
                    ps4_decl(b, p->zone + read->file, nullptr, decl);

                zb_struct_t s;

                ok = zb_struct_rebuild(&s, b->rw, read, PS4_DECL, false);

                if (ok)
                {
                    zb_struct_write(&s, 0, decl, PS4_DECL);
                    zb_struct_map_source(&s, 0, 0, 1);
                    ok = zb_struct_commit(&s);
                }
            }

            continue;
        }

        const translate_result_t* program = nullptr;

        if (emit && o.stage == 0 && vs.translated)
            program = &vs.result;
        else if (emit && o.stage == 1 && ps.translated)
            program = &ps.result;

        ok = shader(b, program, o.stage == 0);
    }

    if (ok && technique && usage_count)
    {
        uint8_t table[4 * USAGE_MAX];

        for (uint32_t i = 0; i < usage_count; ++i)
            zb_write32(table + 4 * i, usage[i]);

        ok = zb_rw_insert_bytes(b->rw, table, 4ull * usage_count, false);
    }

    if (ok && args_pointer == PORT_INLINE && port_b(p, pc + 72))
        ok = arguments(b, pc, ps4_arg_bytes, technique ? arg_count : 0, kept, technique != nullptr);

    stage_free(&vs);
    stage_free(&ps);

    return ok;
}

static bool technique(builder_t* b, int index)
{
    port_t* const p = b->p;

    b->technique = index;

    const pcwalk_span_t* const read = zb_rw_take_size(b->rw, PC_TECHNIQUE);
    zb_struct_t t;

    if (!read || !zb_struct_rebuild(&t, b->rw, read, PS4_TECHNIQUE, false) || !zb_struct_map_source(&t, 0, 0, 1) || !zb_struct_carry_pointer(&t, 0, 0) ||
        !zb_struct_carry_pointer(&t, 712, 216))
        return false;

    const uint64_t pc = read->file;
    uint64_t state = 0;
    bool ok = true;

    b->decal_blend = port_follow(p, pc + 712, &state) && decal_blend_bits(port_d(p, state + 8));

    for (int pi = 0; ok && pi < PC_PASSES; ++pi)
        ok = pass(b, pc, 8 + PC_PASS * (uint32_t)pi, pi < PS4_PASSES ? &t : nullptr, 8 + PS4_PASS * (uint32_t)pi);

    if (ok && port_q(p, pc) == PORT_INLINE)
        ok = renamed_string(b, true, nullptr, 0);

    if (ok && port_q(p, pc + 712) == PORT_INLINE)
    {
        const pcwalk_span_t* const state_read = zb_rw_take_size(b->rw, STATE);
        zb_struct_t s;

        ok = state_read && zb_struct_rebuild(&s, b->rw, state_read, STATE, false) && zb_struct_move_all(&s);

        if (ok)
        {
            zb_struct_u32(&s, 8, ps4_state_bits(port_d(p, state_read->file + 8)));
            ok = zb_struct_commit(&s);
        }
    }

    if (!ok)
    {
        zb_struct_abandon(&t);
        return false;
    }

    return zb_struct_commit(&t);
}

struct console_set_t
{
    uint64_t start;
    uint64_t end;
    uint32_t asset;
    uint32_t header;
    uint32_t name;
    bool     chosen;
};

static void record_console_stage(port_t* p, const char* set, int technique, int pass, int stage, uint64_t field)
{
    uint64_t shader;
    uint64_t program;

    if (!port_q(p, field) || !port_follow(p, field, &shader) || !port_q(p, shader + SHADER_PROGRAM) || !port_follow(p, shader + SHADER_PROGRAM, &program))
        return;

    const uint32_t size = port_d(p, shader + SHADER_PROGRAM_SIZE);

    if (program + size <= p->zone_size)
        port_globals_record(set, technique, pass, stage, p->zone + program, size);
}

static void record_console_technique(port_t* p, const char* set, int technique, uint64_t at)
{
    for (int pass = 0; pass < PS4_PASSES; ++pass)
    {
        const uint64_t pass_at = at + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)pass;

        record_console_stage(p, set, technique, pass, STAGE_VERTEX, pass_at + PASS_VERTEX);
        record_console_stage(p, set, technique, pass, STAGE_PIXEL, pass_at + PASS_PIXEL);
    }
}

static constexpr uint64_t PASS_POINTERS[] = { 8, 24, 32, 40, 48, 56, 64, 80 };
static constexpr uint64_t TECHNIQUE_STATE = 712;

static bool pointer_like(const port_t* p, uint64_t field)
{
    const uint64_t value = port_q(p, field);
    uint64_t target;

    return !value || value == PORT_INLINE || value == PORT_INLINE_ALIAS || port_follow(p, field, &target);
}

bool port_technique_like(const port_t* p, uint64_t at)
{
    if (at + PC_TECHNIQUE > p->zone_size || !memcmp(p->zone + at, DXBC_TAG, sizeof(DXBC_TAG)) || !pointer_like(p, at) || !pointer_like(p, at + TECHNIQUE_STATE))
        return false;

    if (!port_q(p, at + TECHNIQUE_FIRST_PASS + PASS_VERTEX))
        return false;

    for (int pass = 0; pass < PC_PASSES; ++pass)
        for (const uint64_t field : PASS_POINTERS)
            if (!pointer_like(p, at + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)pass + field))
                return false;

    return true;
}

static void record_console_layouts(port_t* p, const console_set_t& set)
{
    const char* const name = t7_pcwalk_text(p->walk, set.name);
    uint32_t read_count;
    const pcwalk_span_t* const reads = port_reads(p, set.asset, &read_count);
    int pending[TECHNIQUES];
    int pending_count = 0;

    if (!name)
        return;

    for (int t = 0; t < TECHNIQUES; ++t)
    {
        const uint64_t field = set.start + 16 + 8ull * (uint64_t)t;
        const uint64_t value = port_q(p, field);
        uint64_t technique;

        if (value == PORT_INLINE)
            pending[pending_count++] = t;
        else if (value && port_follow(p, field, &technique))
            record_console_technique(p, name, t, technique);
    }

    int next = 0;

    for (uint32_t i = set.header + 1; i < read_count && reads[i].file < set.end && next < pending_count; ++i)
        if (reads[i].kind == PCWALK_SPAN_READ && reads[i].size == PC_TECHNIQUE && port_technique_like(p, reads[i].file))
            record_console_technique(p, name, pending[next++], reads[i].file);
}

static int compare_console_sets(const void* left, const void* right)
{
    const console_set_t* const a = (const console_set_t*)left;
    const console_set_t* const b = (const console_set_t*)right;

    return a->start < b->start ? -1 : a->start > b->start ? 1 : 0;
}

static int console_set_at(const zb_vec_t<console_set_t>* sets, uint64_t file)
{
    uint32_t low = 0;
    uint32_t high = sets->count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (sets->items[middle].start <= file)
            low = middle + 1;
        else
            high = middle;
    }

    if (!low)
        return -1;

    const console_set_t& set = sets->items[low - 1];

    return file < set.end ? (int)(low - 1) : -1;
}

static constexpr uint64_t WORLD_SURFACE_COUNT = 24;
static constexpr uint64_t WORLD_SURFACE = 96;
static constexpr uint64_t WORLD_SURFACE_MATERIAL = 72;
static constexpr uint64_t PC_MATERIAL = 672;
static constexpr uint64_t MATERIAL_TECHSET = 0x278;

static const char* bare_name(const char* name)
{
    return name && name[0] == ',' ? name + 1 : name;
}

static bool material_set(const port_t* p, const char* material, char* out, size_t size)
{
    for (uint32_t a = 0; a < p->walk->asset_count; ++a)
    {
        uint32_t reg_count;
        uint32_t read_count;
        const pcwalk_registration_t* const regs = port_registrations(p, a, &reg_count);
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        for (uint32_t r = 0; r < reg_count; ++r)
        {
            if (regs[r].type != PORT_MATERIAL || strcmp(bare_name(port_registration_name(p, &regs[r])), material))
                continue;

            for (uint32_t i = read_count; i--;)
            {
                if (reads[i].file >= regs[r].file || !port_same_at(&reads[i], &regs[r]) || reads[i].size != PC_MATERIAL)
                    continue;

                int32_t type = -1;
                const char* const set = port_referenced(p, reads[i].file + MATERIAL_TECHSET, &type);

                if (!set || type != PORT_TECHSET)
                    return false;

                snprintf(out, size, "%s", bare_name(set));
                return true;
            }
        }
    }

    return false;
}

static bool world_sets(port_t* p, zb_vec_t<uint64_t>* out)
{
    for (uint32_t a = 0; a < p->walk->asset_count; ++a)
    {
        if (p->walk->assets[a].type != PORT_GFX_WORLD)
            continue;

        uint32_t read_count;
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        if (!read_count)
            continue;

        const uint32_t count = port_d(p, reads[0].file + WORLD_SURFACE_COUNT);

        for (uint32_t i = 1; i < read_count; ++i)
        {
            if (!count || reads[i].kind != PCWALK_SPAN_READ || reads[i].size != WORLD_SURFACE * count)
                continue;

            char last[PORT_TEXT_SIZE] = "";

            for (uint32_t k = 0; k < count; ++k)
            {
                int32_t type = -1;
                const char* const material = port_referenced(p, reads[i].file + WORLD_SURFACE * k + WORLD_SURFACE_MATERIAL, &type);
                char set[PORT_TEXT_SIZE];

                if (!material || type != PORT_MATERIAL || !strcmp(last, material))
                    continue;

                snprintf(last, sizeof(last), "%s", material);

                if (material_set(p, bare_name(material), set, sizeof(set)) && !zb_push(out, zb_name_hash(set)))
                    return false;
            }

            break;
        }
    }

    return true;
}

static bool hash_listed(const zb_vec_t<uint64_t>* list, uint64_t hash)
{
    for (uint32_t i = 0; i < list->count; ++i)
        if (list->items[i] == hash)
            return true;

    return false;
}

bool port_console_sets(port_t* p)
{
    p->console_sets.count = 0;
    p->console_ends.count = 0;
    p->console_later.count = 0;

    zb_vec_t<console_set_t> sets = {};
    zb_vec_t<uint64_t> world = {};
    bool ok = world_sets(p, &world);

    for (uint32_t a = 0; a < p->walk->asset_count && ok; ++a)
    {
        uint32_t reg_count;
        uint32_t read_count;
        const pcwalk_registration_t* const regs = port_registrations(p, a, &reg_count);
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        for (uint32_t r = 0; r < reg_count && ok; ++r)
        {
            if (regs[r].type != PORT_TECHSET)
                continue;

            const char* const name = port_registration_name(p, &regs[r]);

            if (!name[0] || name[0] == ',' || !zb_pc_name_skipped(name) || hash_listed(&world, zb_name_hash(name)) ||
                port_pssl_set(p, name))
                continue;

            const pcwalk_span_t* header = nullptr;
            uint32_t header_index = 0;

            for (uint32_t i = 0; i < read_count && reads[i].file < regs[r].file; ++i)
                if (port_same_at(&reads[i], &regs[r]) && reads[i].size == HEADER)
                {
                    header = &reads[i];
                    header_index = i;
                }

            if (!header || port_techset_is_stub(p, header) || port_q(p, header->file) != PORT_INLINE)
                continue;

            char console[PORT_TEXT_SIZE];

            if (!zb_techset_console_name(name, console, sizeof(console)))
                continue;

            if (!zb_game_techset_known(console))
            {
                if (strncmp(name, "wc/", 3))
                {
                    ok = zb_push(&p->console_later, regs[r].name);
                    record_console_layouts(p, console_set_t { header->file, regs[r].file, a, header_index, regs[r].name, false });
                }

                continue;
            }

            ok = zb_push(&sets, console_set_t { header->file, regs[r].file, a, header_index, regs[r].name, true });
        }
    }

    if (ok && sets.count)
    {
        qsort(sets.items, sets.count, sizeof(console_set_t), compare_console_sets);

        for (bool changed = true; changed;)
        {
            changed = false;

            for (uint32_t i = 0; i < p->index->pointer_count; ++i)
            {
                const pcwalk_pointer_t& pointer = p->index->pointers[i];
                uint64_t file;

                if (pointer.kind != PCWALK_POINTER_PACKED || !t7_pcwalk_file_offset(p->index, pointer.block, pointer.target, pointer.field, &file))
                    continue;

                const int into = console_set_at(&sets, file);

                if (into < 0 || file == sets.items[into].start || !sets.items[into].chosen)
                    continue;

                const int from = console_set_at(&sets, pointer.field);

                if (from == into || (from >= 0 && sets.items[from].chosen))
                    continue;

                sets.items[into].chosen = false;
                changed = true;
            }
        }

        for (uint32_t i = 0; i < sets.count && ok; ++i)
        {
            if (!sets.items[i].chosen)
            {
                const char* const shared_name = t7_pcwalk_text(p->walk, sets.items[i].name);

                if (shared_name && strncmp(shared_name, "wc/", 3))
                {
                    ok = zb_push(&p->console_later, sets.items[i].name);
                    record_console_layouts(p, sets.items[i]);
                }

                continue;
            }

            ok = zb_push(&p->console_sets, sets.items[i].start) && zb_push(&p->console_ends, sets.items[i].end);
            zb_techset_to_console(t7_pcwalk_text(p->walk, sets.items[i].name));
            record_console_layouts(p, sets.items[i]);
        }
    }

    zb_vec_free(&sets);
    zb_vec_free(&world);

    return ok;
}

bool port_pssl_set(const port_t* p, const char* set)
{
    if (!set || !p->pssl_sets.count)
        return false;

    while (*set == ',')
        ++set;

    const uint64_t key = zb_name_hash(set);
    uint32_t low = 0;
    uint32_t high = p->pssl_sets.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (p->pssl_sets.items[middle] < key)
            low = middle + 1;
        else
            high = middle;
    }

    return low < p->pssl_sets.count && p->pssl_sets.items[low] == key;
}

static int shader_code(const port_t* p, uint64_t shader)
{
    uint32_t low = 0;
    uint32_t high = p->pssl_shaders.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if ((p->pssl_shaders.items[middle] >> 1) < shader)
            low = middle + 1;
        else
            high = middle;
    }

    if (low >= p->pssl_shaders.count || (p->pssl_shaders.items[low] >> 1) != shader)
        return -1;

    return (int)(p->pssl_shaders.items[low] & 1);
}

static int stage_slot(int technique, int pass, int stage)
{
    return (technique * PS4_PASSES + pass) * 4 + stage;
}

bool port_pssl_stage(const char* set, int technique, int pass, int stage, bool fallback)
{
    if ((stage != STAGE_VERTEX && stage != STAGE_PIXEL) || !zb_compiled_technique(set, SHADER_CODES_MARKER))
        return fallback && !(stage == STAGE_VERTEX && translated_vertex(set, technique));

    return zb_compiled_technique(set, stage_slot(technique, pass, stage));
}

static bool pssl_program(const port_t* p, uint64_t field, const uint8_t** data, uint32_t* size)
{
    uint64_t shader;
    uint64_t program;

    *data = nullptr;
    *size = 0;

    if (!port_q(p, field) || !port_follow(p, field, &shader))
        return true;

    if (!port_q(p, shader + SHADER_PROGRAM) || !port_follow(p, shader + SHADER_PROGRAM, &program))
        return false;

    *size = port_d(p, shader + SHADER_PROGRAM_SIZE);
    *data = p->zone + program;

    return program + *size <= p->zone_size;
}

static bool pssl_set_covered(port_t* p, const char* name, uint64_t header)
{
    bool any = false;

    for (int t = 0; t < TECHNIQUES; ++t)
    {
        if (!port_q(p, header + 16 + 8ull * t))
            continue;

        uint64_t technique;

        if (!port_follow(p, header + 16 + 8ull * t, &technique))
            return false;

        for (int pass = 0; pass < (int)PSSL_PASSES_COVERED; ++pass)
        {
            const uint64_t at = technique + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)pass;

            if (!port_q(p, at + PASS_VERTEX) && !port_q(p, at + PASS_PIXEL))
                continue;

            const uint8_t* vs;
            const uint8_t* ps;
            uint32_t vs_size;
            uint32_t ps_size;

            if (!pssl_program(p, at + PASS_VERTEX, &vs, &vs_size) || !pssl_program(p, at + PASS_PIXEL, &ps, &ps_size) ||
                !pssl_find(pssl_key(name, t, pass, vs, vs_size, ps, ps_size)))
                return false;

            any = true;
        }
    }

    return any;
}

static void pssl_record_layouts(port_t* p, const char* name, uint64_t header)
{
    for (int t = 0; t < TECHNIQUES; ++t)
    {
        uint64_t technique;

        if (!port_q(p, header + 16 + 8ull * t) || !port_follow(p, header + 16 + 8ull * t, &technique))
            continue;

        for (int pass = 0; pass < PS4_PASSES; ++pass)
        {
            const uint64_t at = technique + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)pass;
            const uint8_t* program;
            uint32_t size;

            if (pssl_program(p, at + PASS_VERTEX, &program, &size) && program)
                port_globals_record(name, t, pass, STAGE_VERTEX, program, size);

            if (pssl_program(p, at + PASS_PIXEL, &program, &size) && program)
                port_globals_record(name, t, pass, STAGE_PIXEL, program, size);
        }
    }
}

template <typename visit_t>
static bool defined_sets(port_t* p, visit_t visit)
{
    for (uint32_t a = 0; a < p->walk->asset_count; ++a)
    {
        uint32_t reg_count;
        uint32_t read_count;
        const pcwalk_registration_t* const regs = port_registrations(p, a, &reg_count);
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        for (uint32_t r = 0; r < reg_count; ++r)
        {
            if (regs[r].type != PORT_TECHSET)
                continue;

            const char* const name = port_registration_name(p, &regs[r]);

            if (!name[0] || name[0] == ',')
                continue;

            const pcwalk_span_t* header = nullptr;

            for (uint32_t i = 0; i < read_count && reads[i].file < regs[r].file; ++i)
                if (port_same_at(&reads[i], &regs[r]) && reads[i].size == HEADER)
                    header = &reads[i];

            if (!header || port_techset_is_stub(p, header) || port_q(p, header->file) != PORT_INLINE)
                continue;

            if (!visit(name, header->file))
                return false;
        }
    }

    return true;
}

bool port_rebuilt_sets(port_t* p)
{
    p->rebuilt_sets.count = 0;

    return defined_sets(p, [&](const char* name, uint64_t header) {
        for (uint32_t i = 0; i < p->console_sets.count; ++i)
            if (p->console_sets.items[i] == header)
                return true;

        return zb_push(&p->rebuilt_sets, zb_name_hash(name));
    });
}

bool port_set_rebuilt(const port_t* p, const char* set)
{
    return set && set[0] != ',' && hash_listed(&p->rebuilt_sets, zb_name_hash(set));
}

static bool shader_codes(port_t* p)
{
    static const uint64_t fields[2] = { PASS_VERTEX, PASS_PIXEL };
    static const int stages[2] = { STAGE_VERTEX, STAGE_PIXEL };

    p->pssl_shaders.count = 0;

    bool ok = defined_sets(p, [&](const char* name, uint64_t header) {
        const bool covered = port_pssl_set(p, name);

        for (int t = 0; t < TECHNIQUES; ++t)
        {
            uint64_t technique;

            if (port_q(p, header + 16 + 8ull * t) != PORT_INLINE || !port_follow(p, header + 16 + 8ull * t, &technique))
                continue;

            for (int k = 0; k < PS4_PASSES; ++k)
                for (int s = 0; s < 2; ++s)
                {
                    const uint64_t field = technique + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)k + fields[s];
                    uint64_t shader;

                    if (port_q(p, field) != PORT_INLINE || !port_follow(p, field, &shader))
                        continue;

                    const bool compiled = covered && k < (int)PSSL_PASSES_COVERED && !(stages[s] == STAGE_VERTEX && translated_vertex(name, t));

                    if (!zb_push(&p->pssl_shaders, (shader << 1) | (compiled ? 1u : 0u)))
                        return false;
                }
        }

        return true;
    });

    if (!ok || !p->pssl_shaders.count)
        return ok;

    qsort(p->pssl_shaders.items, p->pssl_shaders.count, sizeof(uint64_t), compare_u64);

    return defined_sets(p, [&](const char* name, uint64_t header) {
        const bool covered = port_pssl_set(p, name);
        bool code[TECHNIQUES][PS4_PASSES][2] = {};
        bool differs = false;

        for (int t = 0; t < TECHNIQUES; ++t)
        {
            uint64_t technique;

            if (!port_q(p, header + 16 + 8ull * t) || !port_follow(p, header + 16 + 8ull * t, &technique))
                continue;

            for (int k = 0; k < PS4_PASSES; ++k)
                for (int s = 0; s < 2; ++s)
                {
                    const uint64_t field = technique + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)k + fields[s];
                    uint64_t shader;
                    const bool expected = covered && !(stages[s] == STAGE_VERTEX && translated_vertex(name, t));
                    int found = -1;

                    if (port_q(p, field) && port_follow(p, field, &shader))
                        found = shader_code(p, shader);

                    code[t][k][s] = found < 0 ? expected : found == 1;
                    differs = differs || code[t][k][s] != expected;
                }
        }

        if (!differs)
            return true;

        zb_compiled_technique_add(name, SHADER_CODES_MARKER);

        for (int t = 0; t < TECHNIQUES; ++t)
        {
            uint64_t technique;

            if (!port_q(p, header + 16 + 8ull * t) || !port_follow(p, header + 16 + 8ull * t, &technique))
                continue;

            for (int k = 0; k < PS4_PASSES; ++k)
                for (int s = 0; s < 2; ++s)
                {
                    if (!code[t][k][s])
                        continue;

                    zb_compiled_technique_add(name, stage_slot(t, k, stages[s]));

                    const uint8_t* program;
                    uint32_t size;
                    const uint64_t field = technique + TECHNIQUE_FIRST_PASS + (uint64_t)PC_PASS * (uint64_t)k + fields[s];

                    if (pssl_program(p, field, &program, &size) && program)
                        port_globals_record(name, t, k, stages[s], program, size);
                }
        }

        return true;
    });
}

bool port_pssl_sets(port_t* p)
{
    p->pssl_sets.count = 0;
    p->pssl_shaders.count = 0;

    if (!g_pssl_count)
        return true;

    bool ok = true;

    for (uint32_t a = 0; a < p->walk->asset_count && ok; ++a)
    {
        uint32_t reg_count;
        uint32_t read_count;
        const pcwalk_registration_t* const regs = port_registrations(p, a, &reg_count);
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        for (uint32_t r = 0; r < reg_count && ok; ++r)
        {
            if (regs[r].type != PORT_TECHSET)
                continue;

            const char* const name = port_registration_name(p, &regs[r]);

            if (!name[0] || name[0] == ',')
                continue;

            const pcwalk_span_t* header = nullptr;

            for (uint32_t i = 0; i < read_count && reads[i].file < regs[r].file; ++i)
                if (port_same_at(&reads[i], &regs[r]) && reads[i].size == HEADER)
                    header = &reads[i];

            if (!header || port_techset_is_stub(p, header) || port_q(p, header->file) != PORT_INLINE)
                continue;

            if (!pssl_set_covered(p, name, header->file))
                continue;

            ok = zb_push(&p->pssl_sets, zb_name_hash(name));

            zb_compiled_set_add(name);
            pssl_record_layouts(p, name, header->file);
        }
    }

    if (ok && p->pssl_sets.count)
        qsort(p->pssl_sets.items, p->pssl_sets.count, sizeof(uint64_t), compare_u64);

    return ok && shader_codes(p);
}

void port_console_commit(const port_t* p)
{
    for (uint32_t i = 0; i < p->console_later.count; ++i)
        zb_techset_to_console(t7_pcwalk_text(p->walk, p->console_later.items[i]));
}

static bool console_reference(port_t* p, zb_rewrite_t* rw, const pcwalk_span_t* header, bool* done)
{
    *done = false;

    uint64_t end = 0;
    bool found = false;

    for (uint32_t i = 0; i < p->console_sets.count && !found; ++i)
        if (p->console_sets.items[i] == header->file)
        {
            end = p->console_ends.items[i];
            found = true;
        }

    if (!found)
        return true;

    if (!zb_rw_take_size(rw, HEADER))
        return false;

    zb_struct_t set;

    if (!zb_struct_rebuild(&set, rw, header, HEADER, false) || !zb_struct_move_all(&set))
        return false;

    for (int t = 0; t < TECHNIQUES; ++t)
        zb_struct_marker(&set, 16 + 8u * (uint32_t)t, 0);

    if (!zb_struct_commit(&set))
        return false;

    const pcwalk_span_t* const name_read = zb_rw_take_kind(rw, PCWALK_SPAN_STRING);

    if (!name_read)
        return false;

    const char* const name = (const char*)(p->zone + name_read->file);
    char console[PORT_TEXT_SIZE];
    char reference[PORT_TEXT_SIZE];

    if (!zb_techset_console_name(name, console, sizeof(console)))
        return zb_rw_fail(rw, "technique set '%s' has no console name", name);

    snprintf(reference, sizeof(reference), ",%s", console);

    if (!port_string_rebuild(rw, name_read, reference))
        return false;

    while (zb_rw_has(rw, 0) && zb_rw_peek(rw, 0)->file < end)
        if (!zb_rw_take(rw))
            return false;

    *done = true;

    return true;
}

bool port_techset_build(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const first = zb_rw_peek(rw, 0);
    bool referenced = false;

    if (first && !console_reference(p, rw, first, &referenced))
        return false;

    if (referenced)
        return true;

    builder_t b;

    memset(&b, 0, sizeof(b));
    b.p = p;
    b.rw = rw;

    const pcwalk_span_t* const header = zb_rw_take_size(rw, HEADER);
    zb_struct_t set;

    if (!header || !zb_struct_rebuild(&set, rw, header, HEADER, false) || !zb_struct_move_all(&set) || !zb_struct_commit(&set))
        return false;

    const char* const asset_name = p->walk->assets[rw->pc].type == PORT_TECHSET ? zb_pc_name(p->b, rw->pc) : nullptr;

    snprintf(b.set_name, sizeof(b.set_name), "%s", asset_name ? asset_name : "");

    if (port_q(p, header->file) == PORT_INLINE && !renamed_string(&b, false, b.set_name, sizeof(b.set_name)))
        return false;

    snprintf(b.label, sizeof(b.label), "techset '%s'", b.set_name);

    for (int t = 0; t < TECHNIQUES; ++t)
    {
        const uint64_t value = port_q(p, header->file + 16 + 8ull * t);

        if (value == PORT_INLINE_ALIAS)
            return zb_rw_fail(rw, "%s: technique %d uses an alias marker", b.label, t);

        if (value == PORT_INLINE && !technique(&b, t))
            return false;
    }

    return true;
}

bool port_techset(port_t* p, zb_rewrite_t* rw)
{
    if (!rw->count)
        return zb_rw_fail(rw, "technique set has no reads");

    const pcwalk_span_t* const header = zb_rw_peek(rw, 0);

    if (port_techset_is_stub(p, header))
        return port_techset_stub(p, rw);

    if (!p->options.shaders)
        return zb_rw_fail(rw, "technique set has shaders and shader translation is off");

    return port_techset_build(p, rw);
}
