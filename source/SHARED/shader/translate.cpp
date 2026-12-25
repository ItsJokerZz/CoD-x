#include "SHARED/shader/translate_context.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdlib.h>
#include <string.h>

static constexpr uint32_t UNIT_SCALE = 0x40002010u;
static constexpr uint32_t UNIT_BIAS = 0xBF804020u;
static constexpr uint32_t UNIT_FIX_SCALE = 0x3EFFBFF0u;
static constexpr uint32_t UNIT_FIX_BIAS = 0x3F002008u;
static constexpr uint32_t FLOAT_ONE = 0x3F800000u;
static constexpr uint32_t GLOBAL_FLAG_EARLY_DEPTH = 4;

static constexpr uint32_t ENA_PERSP_CENTER = 1u << 1;
static constexpr uint32_t ENA_PERSP_CENTROID = 1u << 2;
static constexpr uint32_t ENA_LINEAR_CENTER = 1u << 5;
static constexpr uint32_t ENA_LINEAR_CENTROID = 1u << 6;
static constexpr uint32_t ENA_POS_X = 1u << 8;
static constexpr uint32_t ENA_FRONT_FACE = 1u << 12;

void translate_default_options(translate_options_t* options)
{
    memset(options, 0, sizeof(*options));
    memset(options->texture_slot, TRANSLATE_SLOT_KEEP, sizeof(options->texture_slot));
    memset(options->sampler_slot, TRANSLATE_SLOT_KEEP, sizeof(options->sampler_slot));
    options->packed_unit_vectors = true;
}

void translate_free(translate_result_t* result)
{
    if (!result)
        return;

    codx_free(result->header);
    codx_free(result->code);
    codx_free(result->fetch);
    result->header = nullptr;
    result->code = nullptr;
    result->fetch = nullptr;
}

static bool equal_text(const char* a, const char* b)
{
    if (!a || !b)
        return false;

    while (*a && *b)
    {
        char x = *a++;
        char y = *b++;

        if (x >= 'a' && x <= 'z')
            x = (char)(x - 32);

        if (y >= 'a' && y <= 'z')
            y = (char)(y - 32);

        if (x != y)
            return false;
    }

    return *a == *b;
}

static uint32_t highest_bit(uint32_t mask)
{
    uint32_t n = 0;

    while (mask >> n)
        n++;

    return n;
}

static tx_resource_t* add_resource(tx_context_t* ctx, uint8_t kind, uint32_t reg)
{
    for (uint32_t i = 0; i < ctx->resource_count; ++i)
        if (ctx->resources[i].kind == kind && ctx->resources[i].reg == reg)
            return &ctx->resources[i];

    if (ctx->resource_count >= TX_RESOURCES_MAX)
    {
        tx_fail(ctx, TRANSLATE_LIMIT, "too many resources");
        return nullptr;
    }

    tx_resource_t* r = &ctx->resources[ctx->resource_count++];

    memset(r, 0, sizeof(*r));
    r->kind = kind;
    r->reg = (uint8_t)reg;
    r->sgpr = TX_NO_SGPR;
    return r;
}

static const dxbc_operand_t* op_at(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t i)
{
    static const dxbc_operand_t NONE = { DXBC_OPERAND_NULL, 0, 0, 0, { 0, 1, 2, 3 }, 0, 0, 0, 0, { 0, 0, 0 }, 0, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0, 0 } };
    const dxbc_operand_t* o = i < ins->operand_count ? dxbc_instruction_operand(&ctx->program, ins, i) : nullptr;

    return o ? o : &NONE;
}

static bool register_index(const dxbc_operand_t* o, uint32_t limit, uint32_t* out)
{
    if (!o || o->dimension < 1 || o->index_repr[0] != 0 || o->index[0] >= limit)
        return false;

    *out = (uint32_t)o->index[0];
    return true;
}

static bool scan_signatures(tx_context_t* ctx)
{
    for (uint32_t i = 0; i < TX_REGS_MAX; ++i)
    {
        for (uint32_t c = 0; c < 4; ++c)
            ctx->input_regs[i].vgpr[c] = TX_NONE;

        ctx->output_regs[i].target = 0xFF;
    }

    for (uint32_t i = 0; i < ctx->inputs.count; ++i)
    {
        const dxbc_signature_element_t* e = &ctx->inputs.elements[i];

        if (e->register_index >= TX_REGS_MAX)
            return tx_fail(ctx, TRANSLATE_LIMIT, "input register out of range");

        tx_input_reg_t* in = &ctx->input_regs[e->register_index];

        if (!ctx->vs)
            continue;

        if (e->system_value != DXBC_SV_UNDEFINED)
        {
            if (e->system_value == DXBC_SV_INSTANCE_ID)
                in->kind = TX_IN_INSTANCE_ID;
            else if (e->system_value == DXBC_SV_VERTEX_ID)
                in->kind = TX_IN_VERTEX;
            else
                return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "vertex input system value", e->semantic);

            in->mask = e->mask;
            continue;
        }

        if (equal_text(e->semantic, "TEXCOORD") && e->semantic_index == 15 && e->component_type == DXBC_COMPONENT_UINT32 && e->mask == 1)
        {
            in->kind = TX_IN_INSTANCE_ID;
            in->mask = 1;
            continue;
        }

        if (in->kind != TX_IN_NONE)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "two vertex inputs share a register");

        if (ctx->vs_input_count >= GNM_VS_INPUTS_MAX)
            return tx_fail(ctx, TRANSLATE_LIMIT, "too many vertex inputs");

        in->kind = TX_IN_VARYING;
        in->mask = e->mask;
        in->vs_index = (uint8_t)ctx->vs_input_count;
        in->size = (uint8_t)highest_bit(e->mask & 0xF);
        ctx->vs_input_reg[ctx->vs_input_count++] = (uint8_t)e->register_index;
    }

    for (uint32_t i = 0; i < ctx->outputs.count; ++i)
    {
        const dxbc_signature_element_t* e = &ctx->outputs.elements[i];

        if (e->register_index >= TX_REGS_MAX)
            return tx_fail(ctx, TRANSLATE_LIMIT, "output register out of range");

        tx_output_reg_t* out = &ctx->output_regs[e->register_index];

        if (ctx->vs)
        {
            if (e->system_value == DXBC_SV_POSITION)
            {
                out->system_value = DXBC_SV_POSITION;
                ctx->position_output = (int32_t)e->register_index;
            }
            else if (e->system_value != DXBC_SV_UNDEFINED)
            {
                return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "vertex output system value", e->semantic);
            }
        }
        else
        {
            if (e->system_value != DXBC_SV_TARGET && !(e->system_value == DXBC_SV_UNDEFINED && equal_text(e->semantic, "SV_TARGET")))
                return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "pixel output", e->semantic);

            if (e->register_index >= TRANSLATE_TARGETS_MAX)
                return tx_fail(ctx, TRANSLATE_LIMIT, "render target index");

            out->system_value = DXBC_SV_TARGET;
            out->target = (uint8_t)e->register_index;
        }
    }

    if (!ctx->vs && ctx->options->gbuffer_specular)
    {
        bool target0 = false;
        bool target2 = false;
        bool target3 = false;

        for (uint32_t i = 0; i < ctx->outputs.count; ++i)
        {
            const dxbc_signature_element_t* e = &ctx->outputs.elements[i];

            target0 |= e->register_index == 0;
            target2 |= e->register_index == 2 && e->component_type == DXBC_COMPONENT_FLOAT32 && (e->mask & 0xF) == 0xF;
            target3 |= e->register_index == 3;
        }

        ctx->gb_active = target0 && target2;
        ctx->gb_target3 = ctx->gb_active && ctx->options->gbuffer_decal && !target3;

        if (ctx->gb_target3)
        {
            tx_output_reg_t* out = &ctx->output_regs[3];

            out->system_value = DXBC_SV_TARGET;
            out->target = 3;
            out->declared = true;
            out->mask = 0xF;
        }
    }

    return true;
}

static bool declare_ps_input(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* o = op_at(ctx, ins, 0);
    uint32_t reg = 0;

    if (!o || o->type != DXBC_OPERAND_INPUT || !register_index(o, TX_REGS_MAX, &reg))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "pixel input declaration");

    tx_input_reg_t* in = &ctx->input_regs[reg];
    const uint32_t mode = ins->controls & 0xF;
    const uint8_t mask = o->components == 1 ? 1 : o->mask;

    if (ins->opcode == DXBC_OP_DCL_INPUT_PS_SIV || ins->opcode == DXBC_OP_DCL_INPUT_PS_SGV)
    {
        const uint32_t sv = ins->extra_count ? ins->extra[0] : 0;
        const uint8_t kind = sv == DXBC_SV_POSITION ? TX_IN_POSITION : (sv == DXBC_SV_IS_FRONT_FACE ? TX_IN_FRONT_FACE : TX_IN_NONE);

        if (kind == TX_IN_NONE)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "pixel input system value");

        if (in->kind != TX_IN_NONE && in->kind != kind)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "pixel input register mixes kinds");

        in->kind = kind;
        in->mask |= mask;
        return true;
    }

    if (in->kind != TX_IN_NONE && in->kind != TX_IN_VARYING)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "pixel input register mixes kinds");

    const bool flat = mode == DXBC_INTERP_CONSTANT;
    const bool noperspective = mode == DXBC_INTERP_LINEAR_NOPERSPECTIVE || mode == DXBC_INTERP_LINEAR_NOPERSPECTIVE_CENTROID;
    const bool centroid = mode == DXBC_INTERP_LINEAR_CENTROID || mode == DXBC_INTERP_LINEAR_NOPERSPECTIVE_CENTROID;

    if (mode == DXBC_INTERP_LINEAR_SAMPLE || mode == DXBC_INTERP_LINEAR_NOPERSPECTIVE_SAMPLE)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "sample-rate interpolation");

    if (in->kind == TX_IN_VARYING)
    {
        if (in->flat != flat || in->noperspective != noperspective || in->centroid != centroid)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "one input register with two interpolation modes");
    }
    else
    {
        if (ctx->ps_input_count >= GNM_PS_INPUTS_MAX)
            return tx_fail(ctx, TRANSLATE_LIMIT, "too many pixel inputs");

        in->kind = TX_IN_VARYING;
        in->flat = flat;
        in->noperspective = noperspective;
        in->centroid = centroid;
        in->attribute = (uint8_t)ctx->ps_input_count;
        ctx->ps_input_reg[ctx->ps_input_count++] = (uint8_t)reg;
    }

    in->mask |= mask;
    return true;
}

static constexpr uint32_t CUSTOMDATA_IMMEDIATE_CONSTANT_BUFFER = 3;

static bool scan_declaration(tx_context_t* ctx, const dxbc_instruction_t* ins, bool* early_depth)
{
    const dxbc_operand_t* o = ins->operand_count ? op_at(ctx, ins, 0) : nullptr;
    uint32_t reg = 0;

    switch (ins->opcode)
    {
    case DXBC_OP_CUSTOMDATA:
        if (ins->controls == CUSTOMDATA_IMMEDIATE_CONSTANT_BUFFER)
        {
            ctx->icb = ins->data;
            ctx->icb_dwords = ins->data_count;
        }

        return true;
    case DXBC_OP_DCL_GLOBAL_FLAGS:
        *early_depth = (ins->controls & GLOBAL_FLAG_EARLY_DEPTH) != 0;
        return true;
    case DXBC_OP_DCL_TEMPS:
        ctx->temp_count = ins->extra_count ? ins->extra[0] : 0;

        if (ctx->temp_count > TX_TEMPS_MAX)
            return tx_fail(ctx, TRANSLATE_LIMIT, "too many temps");

        return true;
    case DXBC_OP_DCL_RESOURCE:
    {
        if (!register_index(o, TRANSLATE_TEXTURES_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "resource declaration");

        const uint8_t dimension = (uint8_t)(ins->controls & 0x1F);

        if (dimension == DXBC_RESOURCE_TEXTURE2DMS || dimension == DXBC_RESOURCE_TEXTURE2DMSARRAY)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "resource dimension");

        tx_resource_t* r = add_resource(ctx, dimension == DXBC_RESOURCE_BUFFER ? TX_RES_BUFFER : TX_RES_TEXTURE, reg);

        if (!r)
            return false;

        r->declared = true;
        r->dimension = dimension;
        return true;
    }
    case DXBC_OP_DCL_RESOURCE_RAW:
    {
        if (!register_index(o, TRANSLATE_TEXTURES_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "raw resource declaration");

        tx_resource_t* r = add_resource(ctx, TX_RES_BUFFER, reg);

        if (!r)
            return false;

        r->declared = true;
        r->dimension = DXBC_RESOURCE_RAW_BUFFER;
        return true;
    }
    case DXBC_OP_DCL_UAV_TYPED:
    {
        if (ctx->vs)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "unordered access view in a vertex shader");

        if (!register_index(o, TRANSLATE_TEXTURES_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "unordered access view declaration");

        tx_resource_t* r = add_resource(ctx, TX_RES_UAV, reg);

        if (!r)
            return false;

        r->declared = true;
        r->dimension = (uint8_t)(ins->controls & 0x1F);

        if (r->dimension != DXBC_RESOURCE_TEXTURE2D && r->dimension != DXBC_RESOURCE_TEXTURE2DARRAY)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "unordered access view dimension");

        return true;
    }
    case DXBC_OP_DCL_RESOURCE_STRUCTURED:
    {
        if (!register_index(o, TRANSLATE_TEXTURES_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "structured resource declaration");

        tx_resource_t* r = add_resource(ctx, TX_RES_BUFFER, reg);

        if (!r)
            return false;

        r->declared = true;
        r->dimension = DXBC_RESOURCE_STRUCTURED_BUFFER;
        r->stride = (uint16_t)(ins->extra_count ? ins->extra[0] : 0);
        return true;
    }
    case DXBC_OP_DCL_SAMPLER:
    {
        if (!register_index(o, TRANSLATE_SAMPLERS_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "sampler declaration");

        tx_resource_t* r = add_resource(ctx, TX_RES_SAMPLER, reg);

        if (!r)
            return false;

        r->declared = true;
        return true;
    }
    case DXBC_OP_DCL_CONSTANT_BUFFER:
    {
        if (!o || o->dimension < 2 || !register_index(o, TRANSLATE_CBUFFERS_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "constant buffer declaration");

        tx_resource_t* r = add_resource(ctx, TX_RES_CBUFFER, reg);

        if (!r)
            return false;

        r->declared = true;
        r->rows = (uint32_t)o->index[1];
        return true;
    }
    case DXBC_OP_DCL_INPUT:
    case DXBC_OP_DCL_INPUT_SGV:
    case DXBC_OP_DCL_INPUT_SIV:
        if (!ctx->vs)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "input declaration");

        if (!o || o->type != DXBC_OPERAND_INPUT || !register_index(o, TX_REGS_MAX, &reg) || ctx->input_regs[reg].kind == TX_IN_NONE)
            return tx_fail(ctx, TRANSLATE_BAD_INPUT, "vertex input not in the signature");

        return true;
    case DXBC_OP_DCL_INPUT_PS:
    case DXBC_OP_DCL_INPUT_PS_SGV:
    case DXBC_OP_DCL_INPUT_PS_SIV:
        if (ctx->vs)
            return tx_fail(ctx, TRANSLATE_BAD_INPUT, "pixel input in a vertex shader");

        return declare_ps_input(ctx, ins);
    case DXBC_OP_DCL_OUTPUT:
    case DXBC_OP_DCL_OUTPUT_SIV:
    {
        if (!o || o->type != DXBC_OPERAND_OUTPUT || !register_index(o, TX_REGS_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "output declaration");

        tx_output_reg_t* out = &ctx->output_regs[reg];

        if (ins->opcode == DXBC_OP_DCL_OUTPUT_SIV && (!ctx->vs || ins->extra[0] != DXBC_SV_POSITION))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "output system value");

        if (!ctx->vs && out->system_value != DXBC_SV_TARGET)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "pixel output register");

        out->declared = true;
        out->mask |= o->components == 1 ? 1 : o->mask;
        return true;
    }
    case DXBC_OP_DCL_INDEXABLE_TEMP:
    {
        const uint32_t x = ins->extra_count > 0 ? ins->extra[0] : TX_REGS_MAX;
        const uint32_t entries = ins->extra_count > 1 ? ins->extra[1] : 0;

        if (x >= TX_REGS_MAX || ctx->indexable_size[x] || !entries || ctx->indexable_entries + entries > TX_INDEXABLE_MAX)
            return tx_fail(ctx, TRANSLATE_LIMIT, "indexable register declaration");

        ctx->indexable_base[x] = (uint16_t)ctx->indexable_entries;
        ctx->indexable_size[x] = (uint16_t)entries;
        ctx->indexable_entries += entries;
        return true;
    }
    case DXBC_OP_DCL_INDEX_RANGE:
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "indexable registers");
    default:
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "declaration", dxbc_opcode_name(ins->opcode));
    }
}

static bool cb_dword(const translate_options_t* options, uint32_t cb, uint32_t dword, uint32_t* out)
{
    if (cb < TRANSLATE_CBUFFERS_MAX && options->cb_remap[cb])
    {
        if (dword >= options->cb_remap_count[cb] || options->cb_remap[cb][dword] == TRANSLATE_CB_ZERO)
            return false;

        *out = options->cb_remap[cb][dword];
        return true;
    }

    *out = dword;
    return true;
}

static bool note_cb_row(tx_context_t* ctx, uint32_t cb, uint32_t row)
{
    for (uint32_t i = 0; i < ctx->cb_row_count; ++i)
        if (ctx->cb_rows[i].cb == cb && ctx->cb_rows[i].row == row)
        {
            ctx->cb_rows[i].uses++;
            return true;
        }

    if (ctx->cb_row_count >= TX_CB_ROWS_MAX || row > 0xFFFF)
        return tx_fail(ctx, TRANSLATE_LIMIT, "too many constant buffer rows");

    tx_cb_row_t* r = &ctx->cb_rows[ctx->cb_row_count++];

    r->cb = (uint8_t)cb;
    r->row = (uint16_t)row;
    r->uses = 1;
    r->sgpr = TX_NO_SGPR;
    return true;
}

static bool texture_absent(const translate_options_t* options, uint32_t reg)
{
    return reg < TRANSLATE_TEXTURES_MAX && (options->absent_textures[reg / 32] >> (reg % 32)) & 1;
}

static bool relative_allowed(const dxbc_operand_t* o, uint32_t d)
{
    if (o->relative[d] == DXBC_INDEX_NONE)
        return false;

    return (o->type == DXBC_OPERAND_CONSTANT_BUFFER && d == 1) || (o->type == DXBC_OPERAND_IMMEDIATE_CONSTANT_BUFFER && d == 0) ||
           (o->type == DXBC_OPERAND_INDEXABLE_TEMP && d == 1);
}

static bool scan_operand(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t nesting)
{
    uint32_t reg = 0;

    for (uint32_t d = 0; d < o->dimension; ++d)
    {
        if (o->index_repr[d] == 0)
            continue;

        if (!relative_allowed(o, d) || nesting > 0 || o->relative[d] >= ctx->program.relative_count)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "relative operand indexing");

        if (o->type == DXBC_OPERAND_CONSTANT_BUFFER && o->index[0] < TRANSLATE_CBUFFERS_MAX && ctx->options->cb_remap[o->index[0]])
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "dynamically indexed constant buffer with a remap");

        if (!scan_operand(ctx, &ctx->program.relatives[o->relative[d]], nesting + 1))
            return false;
    }

    switch (o->type)
    {
    case DXBC_OPERAND_CONSTANT_BUFFER:
    {
        if (o->dimension != 2 || o->index_repr[0] != 0 || o->index[0] >= TRANSLATE_CBUFFERS_MAX)
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "constant buffer operand");

        reg = (uint32_t)o->index[0];

        tx_resource_t* r = add_resource(ctx, TX_RES_CBUFFER, reg);

        if (!r)
            return false;

        r->used = true;

        if (o->index_repr[1] != 0)
            return true;

        for (uint32_t c = 0; c < 4; ++c)
        {
            uint32_t dword = 0;

            if (cb_dword(ctx->options, reg, 4 * (uint32_t)o->index[1] + (o->swizzle[c] & 3), &dword) && !note_cb_row(ctx, reg, dword / 4))
                return false;
        }

        return true;
    }
    case DXBC_OPERAND_RESOURCE:
    {
        if (!register_index(o, TRANSLATE_TEXTURES_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "resource operand");

        for (uint32_t i = 0; i < ctx->resource_count; ++i)
            if ((ctx->resources[i].kind == TX_RES_TEXTURE || ctx->resources[i].kind == TX_RES_BUFFER) && ctx->resources[i].reg == reg)
            {
                ctx->resources[i].used = true;
                return true;
            }

        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared resource");
    }
    case DXBC_OPERAND_UAV:
    {
        if (!register_index(o, TRANSLATE_TEXTURES_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "unordered access view operand");

        for (uint32_t i = 0; i < ctx->resource_count; ++i)
            if (ctx->resources[i].kind == TX_RES_UAV && ctx->resources[i].reg == reg)
            {
                ctx->resources[i].used = true;
                return true;
            }

        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared unordered access view");
    }
    case DXBC_OPERAND_SAMPLER:
    {
        if (!register_index(o, TRANSLATE_SAMPLERS_MAX, &reg))
            return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "sampler operand");

        tx_resource_t* r = add_resource(ctx, TX_RES_SAMPLER, reg);

        if (r)
            r->used = true;

        return r != nullptr;
    }
    case DXBC_OPERAND_INDEXABLE_TEMP:
        if (tx_indexable_dynamic(o))
        {
            const uint32_t x = (uint32_t)o->index[0];

            if (!ctx->indexable_size[x])
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "indexable register out of range");

            if (ctx->indexable_size[x] > TX_DYNAMIC_ENTRIES_MAX)
                return tx_fail(ctx, TRANSLATE_LIMIT, "dynamically indexed register array too large for a select chain");

            return true;
        }

        if (tx_temp_var(ctx, o, 0) < 0)
            return tx_fail(ctx, TRANSLATE_BAD_INPUT, "indexable register out of range");

        return true;
    case DXBC_OPERAND_TEMP:
    case DXBC_OPERAND_INPUT:
    case DXBC_OPERAND_OUTPUT:
    case DXBC_OPERAND_IMMEDIATE32:
    case DXBC_OPERAND_IMMEDIATE_CONSTANT_BUFFER:
    case DXBC_OPERAND_NULL:
    case DXBC_OPERAND_LABEL:
        return true;
    default:
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "operand type", dxbc_operand_prefix(o->type));
    }
}

static void scan_unit_vectors(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    if (ins->opcode != DXBC_OP_MAD || ins->operand_count != 4)
        return;

    const dxbc_operand_t* d = op_at(ctx, ins, 0);
    const dxbc_operand_t* s = op_at(ctx, ins, 1);
    const dxbc_operand_t* scale = op_at(ctx, ins, 2);
    const dxbc_operand_t* bias = op_at(ctx, ins, 3);
    uint32_t reg = 0;

    if (s->type != DXBC_OPERAND_INPUT || s->modifier || !register_index(s, TX_REGS_MAX, &reg) || scale->type != DXBC_OPERAND_IMMEDIATE32 ||
        bias->type != DXBC_OPERAND_IMMEDIATE32)
        return;

    const uint8_t mask = d->components == 1 ? 1 : d->mask;

    for (uint32_t c = 0; c < 4; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        const uint32_t sv = scale->values[scale->components == 1 ? 0 : c];
        const uint32_t bv = bias->values[bias->components == 1 ? 0 : c];
        const uint32_t component = s->swizzle[c] & 3;

        if (sv == UNIT_SCALE && bv == UNIT_BIAS && component < 3)
            ctx->unit_xyz[reg] = (uint8_t)(ctx->unit_xyz[reg] | (1u << component));
        else if (sv == 0x40000000u && bv == 0xBF800000u && component == 3)
            ctx->unit_w[reg] = true;
    }
}

bool tx_indexable_dynamic(const dxbc_operand_t* o)
{
    return o->type == DXBC_OPERAND_INDEXABLE_TEMP && o->dimension == 2 && o->index_repr[0] == 0 && o->index_repr[1] != 0 && o->index[0] < TX_REGS_MAX;
}

int32_t tx_indexable_var(const tx_context_t* ctx, uint32_t x, uint32_t entry, uint32_t c)
{
    if (x >= TX_REGS_MAX || entry >= ctx->indexable_size[x])
        return -1;

    return (int32_t)(4 * (ctx->temp_count + ctx->indexable_base[x] + entry) + (c & 3));
}

int32_t tx_temp_var(const tx_context_t* ctx, const dxbc_operand_t* o, uint32_t c)
{
    if (o->type == DXBC_OPERAND_TEMP && o->dimension == 1 && o->index_repr[0] == 0 && o->index[0] < ctx->temp_count)
        return (int32_t)(4 * o->index[0] + (c & 3));

    if (o->type != DXBC_OPERAND_INDEXABLE_TEMP || o->dimension != 2 || o->index_repr[0] != 0 || o->index_repr[1] != 0 || o->index[0] >= TX_REGS_MAX)
        return -1;

    const uint32_t x = (uint32_t)o->index[0];

    if (!ctx->indexable_size[x] || o->index[1] >= ctx->indexable_size[x])
        return -1;

    return (int32_t)(4 * (ctx->temp_count + ctx->indexable_base[x] + (uint32_t)o->index[1]) + (c & 3));
}

static uint32_t destination_count(uint32_t opcode)
{
    switch (opcode)
    {
    case DXBC_OP_IF:
    case DXBC_OP_BREAKC:
    case DXBC_OP_CONTINUEC:
    case DXBC_OP_DISCARD:
    case DXBC_OP_SWITCH:
    case DXBC_OP_CASE:
    case DXBC_OP_RETC:
    case DXBC_OP_STORE_UAV_TYPED:
        return 0;
    case DXBC_OP_SINCOS:
    case DXBC_OP_IMUL:
    case DXBC_OP_UMUL:
    case DXBC_OP_UDIV:
        return 2;
    default:
        return 1;
    }
}

struct tx_touch_t
{
    uint32_t count;
    uint16_t var[64];
    uint8_t  flags[64];
};

static void touch(tx_touch_t* t, int32_t var, uint8_t flag)
{
    if (var < 0)
        return;

    for (uint32_t i = 0; i < t->count; ++i)
        if (t->var[i] == (uint16_t)var)
        {
            t->flags[i] |= flag;
            return;
        }

    if (t->count < 64)
    {
        t->var[t->count] = (uint16_t)var;
        t->flags[t->count++] = flag;
    }
}

static void touch_operand(tx_context_t* ctx, tx_touch_t* t, const dxbc_operand_t* o, bool write)
{
    for (uint32_t d = 0; d < o->dimension && d < 3; ++d)
        if (o->relative[d] != DXBC_INDEX_NONE && o->relative[d] < ctx->program.relative_count)
            touch_operand(ctx, t, &ctx->program.relatives[o->relative[d]], false);

    if (o->type != DXBC_OPERAND_TEMP && o->type != DXBC_OPERAND_INDEXABLE_TEMP)
        return;

    if (tx_indexable_dynamic(o))
    {
        const uint32_t x = (uint32_t)o->index[0];
        const uint8_t mask = o->components == 1 ? 1 : o->mask;
        const uint32_t n = o->components == 1 ? 1 : 4;

        for (uint32_t e = 0; e < ctx->indexable_size[x]; ++e)
        {
            if (write)
            {
                for (uint32_t c = 0; c < 4; ++c)
                    if (mask & (1u << c))
                        touch(t, tx_indexable_var(ctx, x, e, c), 3);
            }
            else
            {
                for (uint32_t c = 0; c < n; ++c)
                    touch(t, tx_indexable_var(ctx, x, e, o->swizzle[c] & 3), 1);
            }
        }

        return;
    }

    if (write)
    {
        const uint8_t mask = o->components == 1 ? 1 : o->mask;

        for (uint32_t c = 0; c < 4; ++c)
            if (mask & (1u << c))
                touch(t, tx_temp_var(ctx, o, c), 2);

        return;
    }

    const uint32_t n = o->components == 1 ? 1 : 4;

    for (uint32_t c = 0; c < n; ++c)
        touch(t, tx_temp_var(ctx, o, o->swizzle[c] & 3), 1);
}

static void instruction_vars(tx_context_t* ctx, const dxbc_instruction_t* ins, tx_touch_t* t)
{
    const uint32_t dests = destination_count(ins->opcode);

    t->count = 0;

    for (uint32_t k = 0; k < ins->operand_count; ++k)
        touch_operand(ctx, t, op_at(ctx, ins, k), k < dests);
}

static void record_vars(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t index)
{
    tx_touch_t t = {};

    instruction_vars(ctx, ins, &t);

    for (uint32_t i = 0; i < t.count; ++i)
        if (ctx->var_first[t.var[i]] == TX_NO_INSTRUCTION)
            ctx->var_first[t.var[i]] = index;
}

struct tx_cfg_t
{
    uint32_t* match;
    uint32_t* target;
    uint32_t* next_label;
    uint64_t* live;
    uint64_t* interfere;
    uint32_t  words;
};

static bool build_structure(tx_context_t* ctx, tx_cfg_t* g)
{
    const uint32_t n = ctx->program.instruction_count;
    uint32_t stack[TX_DEPTH_MAX + 1];
    uint32_t breakable[TX_DEPTH_MAX + 1];
    uint32_t loops[TX_DEPTH_MAX + 1];
    uint32_t last_label[TX_DEPTH_MAX + 1];
    uint32_t depth = 0;
    uint32_t breaks = 0;
    uint32_t loop_depth = 0;

    for (uint32_t i = 0; i < n; ++i)
    {
        g->match[i] = TX_NO_INSTRUCTION;
        g->target[i] = TX_NO_INSTRUCTION;
        g->next_label[i] = TX_NO_INSTRUCTION;
    }

    for (uint32_t i = 0; i < n; ++i)
    {
        const dxbc_instruction_t* ins = &ctx->program.instructions[i];

        switch (ins->opcode)
        {
        case DXBC_OP_IF:
        case DXBC_OP_LOOP:
        case DXBC_OP_SWITCH:
            if (depth > TX_DEPTH_MAX)
                return tx_fail(ctx, TRANSLATE_LIMIT, "control flow nesting too deep");

            last_label[depth] = i;
            stack[depth++] = i;

            if (ins->opcode != DXBC_OP_IF)
                breakable[breaks++] = i;

            if (ins->opcode == DXBC_OP_LOOP)
                loops[loop_depth++] = i;

            break;
        case DXBC_OP_ELSE:
            if (!depth || ctx->program.instructions[stack[depth - 1]].opcode != DXBC_OP_IF)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "else without if");

            g->match[stack[depth - 1]] = i;
            stack[depth - 1] = i;
            break;
        case DXBC_OP_CASE:
        case DXBC_OP_DEFAULT:
            if (!depth || ctx->program.instructions[stack[depth - 1]].opcode != DXBC_OP_SWITCH)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "case outside a switch");

            g->next_label[last_label[depth - 1]] = i;
            last_label[depth - 1] = i;
            break;
        case DXBC_OP_ENDIF:
        case DXBC_OP_ENDLOOP:
        case DXBC_OP_ENDSWITCH:
        {
            if (!depth)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "unbalanced control flow");

            const uint32_t opener = ctx->program.instructions[stack[depth - 1]].opcode;
            const bool fits = ins->opcode == DXBC_OP_ENDIF ? (opener == DXBC_OP_IF || opener == DXBC_OP_ELSE)
                                                           : opener == (ins->opcode == DXBC_OP_ENDLOOP ? DXBC_OP_LOOP : DXBC_OP_SWITCH);

            if (!fits)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "unbalanced control flow");

            depth--;
            g->match[stack[depth]] = i;
            g->match[i] = stack[depth];

            if (ins->opcode != DXBC_OP_ENDIF)
                breaks--;

            if (ins->opcode == DXBC_OP_ENDLOOP)
                loop_depth--;

            break;
        }
        case DXBC_OP_CONTINUE:
        case DXBC_OP_CONTINUEC:
            if (!loop_depth)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "continue outside a loop");

            g->target[i] = loops[loop_depth - 1];
            break;
        case DXBC_OP_BREAK:
        case DXBC_OP_BREAKC:
            if (!breaks)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "break outside a loop or switch");

            g->target[i] = breakable[breaks - 1];
            break;
        default:
            break;
        }
    }

    for (uint32_t i = 0; i < n; ++i)
    {
        const uint32_t op = ctx->program.instructions[i].opcode;

        if (g->target[i] != TX_NO_INSTRUCTION && op != DXBC_OP_CONTINUE && op != DXBC_OP_CONTINUEC)
            g->target[i] = g->match[g->target[i]];
    }

    return depth == 0 || tx_fail(ctx, TRANSLATE_BAD_INPUT, "unterminated control flow");
}

static uint32_t successors(const tx_context_t* ctx, const tx_cfg_t* g, uint32_t i, uint32_t* out)
{
    const uint32_t n = ctx->program.instruction_count;
    const uint32_t op = ctx->program.instructions[i].opcode;
    uint32_t count = 0;

    switch (op)
    {
    case DXBC_OP_IF:
        out[count++] = i + 1;
        out[count++] = g->match[i] + 1;
        break;
    case DXBC_OP_ELSE:
        out[count++] = g->match[g->match[i]] != TX_NO_INSTRUCTION ? g->match[i] : i + 1;
        break;
    case DXBC_OP_ENDLOOP:
        out[count++] = g->match[i] + 1;
        break;
    case DXBC_OP_BREAK:
        out[count++] = g->target[i] + 1;
        break;
    case DXBC_OP_BREAKC:
        out[count++] = i + 1;
        out[count++] = g->target[i] + 1;
        break;
    case DXBC_OP_CONTINUE:
        out[count++] = g->target[i] + 1;
        break;
    case DXBC_OP_CONTINUEC:
        out[count++] = i + 1;
        out[count++] = g->target[i] + 1;
        break;
    case DXBC_OP_SWITCH:
    {
        bool fallback = true;

        for (uint32_t l = g->next_label[i]; l != TX_NO_INSTRUCTION && count < 62; l = g->next_label[l])
        {
            out[count++] = l;
            fallback = fallback && ctx->program.instructions[l].opcode != DXBC_OP_DEFAULT;
        }

        if (fallback)
            out[count++] = g->match[i];

        break;
    }
    case DXBC_OP_RET:
    case DXBC_OP_RETC:
        if (op == DXBC_OP_RETC)
            out[count++] = i + 1;

        break;
    default:
        out[count++] = i + 1;
        break;
    }

    uint32_t kept = 0;

    for (uint32_t k = 0; k < count; ++k)
        if (out[k] < n)
            out[kept++] = out[k];

    return kept;
}

static bool allocate_temps(tx_context_t* ctx)
{
    const uint32_t n = ctx->program.instruction_count;
    const uint32_t vars = 4 * (ctx->temp_count + ctx->indexable_entries);
    tx_cfg_t g = {};

    ctx->temp_regs = 0;

    if (!vars)
        return true;

    g.words = (vars + 63) / 64;
    g.match = (uint32_t*)codx_calloc(n + 1, sizeof(uint32_t));
    g.target = (uint32_t*)codx_calloc(n + 1, sizeof(uint32_t));
    g.next_label = (uint32_t*)codx_calloc(n + 1, sizeof(uint32_t));
    g.live = (uint64_t*)codx_calloc((size_t)(n + 1) * g.words, sizeof(uint64_t));
    g.interfere = (uint64_t*)codx_calloc((size_t)vars * g.words, sizeof(uint64_t));

    bool ok = g.match && g.target && g.next_label && g.live && g.interfere;

    if (!ok)
        tx_fail(ctx, TRANSLATE_NO_MEMORY, "out of memory");

    ok = ok && build_structure(ctx, &g);

    uint64_t* out = ok ? (uint64_t*)codx_calloc(g.words * 2, sizeof(uint64_t)) : nullptr;

    if (ok && !out)
        ok = tx_fail(ctx, TRANSLATE_NO_MEMORY, "out of memory");

    uint64_t* uses = out ? out + g.words : nullptr;
    tx_touch_t t = {};
    uint32_t succ[64];
    bool changed = ok;

    while (changed)
    {
        changed = false;

        for (uint32_t i = n; i-- > 0;)
        {
            const uint32_t count = successors(ctx, &g, i, succ);

            memset(out, 0, g.words * sizeof(uint64_t));

            for (uint32_t k = 0; k < count; ++k)
                for (uint32_t w = 0; w < g.words; ++w)
                    out[w] |= g.live[(size_t)succ[k] * g.words + w];

            instruction_vars(ctx, &ctx->program.instructions[i], &t);
            memset(uses, 0, g.words * sizeof(uint64_t));

            for (uint32_t k = 0; k < t.count; ++k)
            {
                if (t.flags[k] & 1)
                    uses[t.var[k] / 64] |= 1ull << (t.var[k] % 64);
                else
                    out[t.var[k] / 64] &= ~(1ull << (t.var[k] % 64));
            }

            uint64_t* in = &g.live[(size_t)i * g.words];

            for (uint32_t w = 0; w < g.words; ++w)
            {
                const uint64_t value = out[w] | uses[w];

                if (value != in[w])
                {
                    in[w] = value;
                    changed = true;
                }
            }
        }
    }

    for (uint32_t i = 0; ok && i < n; ++i)
    {
        const uint32_t count = successors(ctx, &g, i, succ);

        memset(out, 0, g.words * sizeof(uint64_t));

        for (uint32_t k = 0; k < count; ++k)
            for (uint32_t w = 0; w < g.words; ++w)
                out[w] |= g.live[(size_t)succ[k] * g.words + w];

        instruction_vars(ctx, &ctx->program.instructions[i], &t);

        for (uint32_t k = 0; k < t.count; ++k)
            out[t.var[k] / 64] |= 1ull << (t.var[k] % 64);

        for (uint32_t k = 0; k < t.count; ++k)
        {
            if (!(t.flags[k] & 2))
                continue;

            uint64_t* row = &g.interfere[(size_t)t.var[k] * g.words];

            for (uint32_t w = 0; w < g.words; ++w)
                row[w] |= out[w];
        }
    }

    for (uint32_t v = 0; ok && v < vars; ++v)
        for (uint32_t u = 0; u < vars; ++u)
            if ((g.interfere[(size_t)v * g.words + u / 64] >> (u % 64)) & 1)
                g.interfere[(size_t)u * g.words + v / 64] |= 1ull << (v % 64);

    for (uint32_t v = 0; v < vars; ++v)
        ctx->var_vgpr[v] = TX_NONE;

    while (ok)
    {
        uint32_t best = TX_VARS_MAX;

        for (uint32_t v = 0; v < vars; ++v)
            if (ctx->var_first[v] != TX_NO_INSTRUCTION && ctx->var_vgpr[v] == TX_NONE && (best == TX_VARS_MAX || ctx->var_first[v] < ctx->var_first[best]))
                best = v;

        if (best == TX_VARS_MAX)
            break;

        uint64_t taken[4] = {};

        for (uint32_t u = 0; u < vars; ++u)
            if (u != best && ctx->var_vgpr[u] != TX_NONE && ((g.interfere[(size_t)best * g.words + u / 64] >> (u % 64)) & 1))
                taken[ctx->var_vgpr[u] / 64] |= 1ull << (ctx->var_vgpr[u] % 64);

        uint32_t r = 0;

        while (r < 256 && ((taken[r / 64] >> (r % 64)) & 1))
            r++;

        if (r >= 256)
        {
            ok = tx_fail(ctx, TRANSLATE_LIMIT, "out of VGPRs for temporaries");
            break;
        }

        ctx->var_vgpr[best] = (uint16_t)r;

        if (r + 1 > ctx->temp_regs)
            ctx->temp_regs = r + 1;
    }

    codx_free(out);
    codx_free(g.match);
    codx_free(g.target);
    codx_free(g.next_label);
    codx_free(g.live);
    codx_free(g.interfere);
    return ok && !ctx->failed;
}

static bool open_flow(tx_context_t* ctx, uint32_t* depth, uint8_t size, bool is_switch)
{
    if (*depth >= TX_DEPTH_MAX)
        return tx_fail(ctx, TRANSLATE_LIMIT, "control flow nesting too deep");

    if (ctx->flow_size[*depth] < size)
        ctx->flow_size[*depth] = size;

    ctx->flow_switch[*depth] = ctx->flow_switch[*depth] || is_switch;
    (*depth)++;

    if (*depth > ctx->max_depth)
        ctx->max_depth = *depth;

    return true;
}

static constexpr uint8_t LOOP_CONTINUE_SGPRS = 6;

static bool scan_program(tx_context_t* ctx, bool* early_depth)
{
    uint32_t depth = 0;
    uint32_t opened[TX_DEPTH_MAX + 1] = {};

    for (uint32_t v = 0; v < TX_VARS_MAX; ++v)
        ctx->var_first[v] = TX_NO_INSTRUCTION;

    for (uint32_t i = 0; i < ctx->program.instruction_count; ++i)
    {
        const dxbc_instruction_t* ins = &ctx->program.instructions[i];
        const dxbc_opcode_info_t* info = dxbc_opcode_info(ins->opcode);

        ctx->current_instruction = i;

        if (!info)
            return tx_fail(ctx, TRANSLATE_BAD_INPUT, "unknown opcode");

        if (info->declaration)
        {
            if (!scan_declaration(ctx, ins, early_depth))
                return false;

            continue;
        }

        for (uint32_t k = 0; k < ins->operand_count; ++k)
            if (!scan_operand(ctx, op_at(ctx, ins, k), 0))
                return false;

        record_vars(ctx, ins, i);

        if ((ins->opcode == DXBC_OP_IF || ins->opcode == DXBC_OP_LOOP || ins->opcode == DXBC_OP_SWITCH) && depth <= TX_DEPTH_MAX)
            opened[depth] = ins->opcode;

        switch (ins->opcode)
        {
        case DXBC_OP_CONTINUE:
        case DXBC_OP_CONTINUEC:
            for (int32_t at = (int32_t)depth - 1; at >= 0; --at)
                if (opened[at] == DXBC_OP_LOOP)
                {
                    if (ctx->flow_size[at] < LOOP_CONTINUE_SGPRS)
                        ctx->flow_size[at] = LOOP_CONTINUE_SGPRS;

                    break;
                }

            break;
        case DXBC_OP_IF:
            if (!open_flow(ctx, &depth, 2, false))
                return false;

            break;
        case DXBC_OP_LOOP:
            if (!open_flow(ctx, &depth, 4, false))
                return false;

            break;
        case DXBC_OP_SWITCH:
            if (!open_flow(ctx, &depth, 6, true))
                return false;

            break;
        case DXBC_OP_ENDIF:
        case DXBC_OP_ENDLOOP:
        case DXBC_OP_ENDSWITCH:
            if (depth)
                depth--;

            break;
        case DXBC_OP_RET:
            ctx->inner_return = ctx->inner_return || depth > 0;
            break;
        case DXBC_OP_DERIV_RTX:
        case DXBC_OP_DERIV_RTY:
        case DXBC_OP_DERIV_RTX_COARSE:
        case DXBC_OP_DERIV_RTY_COARSE:
        case DXBC_OP_DERIV_RTX_FINE:
        case DXBC_OP_DERIV_RTY_FINE:
            if (ctx->vs)
                return tx_fail(ctx, TRANSLATE_BAD_INPUT, "derivative in a vertex shader");

            ctx->uses_wqm = true;
            break;
        case DXBC_OP_DISCARD:
            ctx->uses_discard = true;
            break;
        case DXBC_OP_SAMPLE:
        case DXBC_OP_SAMPLE_B:
        case DXBC_OP_SAMPLE_C:
        case DXBC_OP_LOD:
            if (!ctx->vs)
                ctx->uses_wqm = true;
            else if (ins->opcode != DXBC_OP_LOD)
                return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "implicit-lod sample in a vertex shader");

            break;
        default:
            break;
        }

        if (ctx->vs && ctx->options->packed_unit_vectors)
            scan_unit_vectors(ctx, ins);
    }

    for (uint32_t i = 0; i < ctx->resource_count; ++i)
    {
        tx_resource_t* r = &ctx->resources[i];

        if (r->used && !r->declared)
            return tx_fail(ctx, TRANSLATE_BAD_INPUT, "used resource is not declared");

        if ((r->kind == TX_RES_TEXTURE || r->kind == TX_RES_BUFFER) && texture_absent(ctx->options, r->reg))
            r->absent = true;

        if (r->kind == TX_RES_TEXTURE || r->kind == TX_RES_BUFFER)
            r->api_slot = ctx->options->texture_slot[r->reg] != TRANSLATE_SLOT_KEEP ? ctx->options->texture_slot[r->reg] : r->reg;
        else if (r->kind == TX_RES_SAMPLER)
            r->api_slot = ctx->options->sampler_slot[r->reg] != TRANSLATE_SLOT_KEEP ? ctx->options->sampler_slot[r->reg] : r->reg;
        else
            r->api_slot = r->reg;
    }

    ctx->uses_live = (!ctx->vs && (ctx->uses_wqm || ctx->uses_discard)) || ctx->inner_return;
    return !ctx->failed && allocate_temps(ctx);
}

static uint32_t resource_size(const tx_resource_t* r)
{
    return r->kind == TX_RES_TEXTURE || r->kind == TX_RES_UAV ? 8 : 4;
}

static uint32_t align_up(uint32_t value, uint32_t align)
{
    return (value + align - 1) / align * align;
}

static void add_slot(tx_context_t* ctx, uint8_t type, uint8_t api_slot, uint8_t start, uint8_t flags)
{
    if (ctx->slot_count >= GNM_USAGE_SLOTS_MAX)
    {
        tx_fail(ctx, TRANSLATE_LIMIT, "too many usage slots");
        return;
    }

    gnm_usage_slot_t* s = &ctx->slots[ctx->slot_count++];

    s->type = type;
    s->api_slot = api_slot;
    s->start_register = start;
    s->flags = flags;
}

static void resource_slot(tx_context_t* ctx, const tx_resource_t* r)
{
    switch (r->kind)
    {
    case TX_RES_TEXTURE:
        add_slot(ctx, GNM_USAGE_IMM_RESOURCE, r->api_slot, r->start, GNM_SLOT_8_DWORDS | GNM_SLOT_TEXTURE);
        break;
    case TX_RES_BUFFER:
        add_slot(ctx, GNM_USAGE_IMM_RESOURCE, r->api_slot, r->start, 0);
        break;
    case TX_RES_SAMPLER:
        add_slot(ctx, GNM_USAGE_IMM_SAMPLER, r->api_slot, r->start, 0);
        break;
    case TX_RES_UAV:
        add_slot(ctx, GNM_USAGE_IMM_RW_RESOURCE, r->api_slot, r->start, GNM_SLOT_8_DWORDS | GNM_SLOT_TEXTURE);
        break;
    default:
        add_slot(ctx, GNM_USAGE_IMM_CONST_BUFFER, r->api_slot, r->start, 0);
        break;
    }
}

static uint32_t order_resources(tx_context_t* ctx, tx_resource_t** list)
{
    uint32_t count = 0;
    static const uint8_t VS_ORDER[5] = { TX_RES_BUFFER, TX_RES_TEXTURE, TX_RES_SAMPLER, TX_RES_UAV, TX_RES_CBUFFER };
    static const uint8_t PS_ORDER[5] = { TX_RES_TEXTURE, TX_RES_SAMPLER, TX_RES_UAV, TX_RES_BUFFER, TX_RES_CBUFFER };
    const uint8_t* order = ctx->vs ? VS_ORDER : PS_ORDER;
    tx_resource_t* first_texture = nullptr;
    tx_resource_t* first_sampler = nullptr;

    for (uint32_t k = 0; k < 5; ++k)
        for (uint32_t reg = 0; reg < 256; ++reg)
            for (uint32_t i = 0; i < ctx->resource_count; ++i)
            {
                tx_resource_t* r = &ctx->resources[i];

                if (r->kind != order[k] || r->reg != reg || !r->used || r->absent)
                    continue;

                if (!ctx->vs && r->kind == TX_RES_TEXTURE && !first_texture)
                    first_texture = r;

                if (!ctx->vs && r->kind == TX_RES_SAMPLER && !first_sampler)
                    first_sampler = r;

                list[count++] = r;
            }

    if (!ctx->vs && first_texture && first_sampler)
    {
        uint32_t at = 0;

        for (uint32_t i = 0; i < count; ++i)
            if (list[i] == first_sampler)
                at = i;

        for (uint32_t i = at; i > 1; --i)
            list[i] = list[i - 1];

        list[1] = first_sampler;
    }

    return count;
}

static uint32_t sgpr_alloc(tx_context_t* ctx, uint32_t* next, uint32_t count, uint32_t align)
{
    const uint32_t at = align_up(*next, align);

    *next = at + count;

    if (*next > TX_SGPR_LIMIT)
        tx_fail(ctx, TRANSLATE_LIMIT, "out of SGPRs");

    return at;
}

static int32_t table_of(uint8_t kind)
{
    switch (kind)
    {
    case TX_RES_TEXTURE:
    case TX_RES_BUFFER:
        return 0;
    case TX_RES_SAMPLER:
        return 1;
    case TX_RES_UAV:
        return 2;
    default:
        return -1;
    }
}

static uint32_t place_user(tx_resource_t** list, uint32_t count, uint32_t* next, uint32_t budget, bool* placed)
{
    uint32_t used = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        if (placed[i])
            continue;

        if (*next + resource_size(list[i]) > budget)
            break;

        list[i]->sgpr = (uint8_t)*next;
        list[i]->start = (uint8_t)*next;
        *next += resource_size(list[i]);
        placed[i] = true;
        used++;
    }

    return used;
}

static bool layout_sgprs(tx_context_t* ctx)
{
    static const uint8_t TABLE_USAGE[3] = { GNM_USAGE_PTR_RESOURCE_TABLE, GNM_USAGE_PTR_SAMPLER_TABLE, GNM_USAGE_PTR_RW_RESOURCE_TABLE };
    static const uint32_t TABLE_STRIDE[3] = { 8, 4, 8 };
    tx_resource_t* list[TX_RESOURCES_MAX];
    bool user[TX_RESOURCES_MAX] = {};
    const uint32_t count = order_resources(ctx, list);
    const bool vb_table = ctx->vs && ctx->vs_input_count > 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        list[i]->in_eud = false;
        list[i]->in_table = false;
        list[i]->on_demand = false;
    }

    const uint32_t limit = 16 - (ctx->vs ? 2u : 0u) - (vb_table ? 2u : 0u);
    uint32_t total = 0;

    for (uint32_t i = 0; i < count; ++i)
        total += resource_size(list[i]);

    bool eud = total > limit;
    bool tables = false;
    uint32_t next = 0;

    if (eud)
    {
        bool trial[TX_RESOURCES_MAX] = {};
        uint32_t trial_next = 0;

        place_user(list, count, &trial_next, limit - 2, trial);
        tables = total - trial_next > 240;
    }

    uint8_t table_sgpr[3] = { TX_NO_SGPR, TX_NO_SGPR, TX_NO_SGPR };
    uint32_t table_mask[3][4] = {};

    ctx->table_count = 0;

    if (tables)
    {
        uint32_t rest = 0;

        for (uint32_t i = 0; i < count; ++i)
        {
            const int32_t t = table_of(list[i]->kind);

            if (t < 0)
            {
                rest += resource_size(list[i]);
                continue;
            }

            if (table_sgpr[t] == TX_NO_SGPR)
                table_sgpr[t] = 0;

            if (list[i]->api_slot >= 32 * (t == 0 ? 4u : 1u))
                return tx_fail(ctx, TRANSLATE_LIMIT, "resource table slot out of range");

            user[i] = true;
            list[i]->in_table = true;
            list[i]->load_offset = (uint16_t)(list[i]->api_slot * TABLE_STRIDE[t]);
            table_mask[t][list[i]->api_slot / 32] |= 1u << (list[i]->api_slot % 32);
        }

        for (uint32_t t = 0; t < 3; ++t)
            if (table_sgpr[t] != TX_NO_SGPR)
            {
                table_sgpr[t] = (uint8_t)next;
                next += 2;
            }

        eud = next + rest > limit;
    }

    place_user(list, count, &next, eud ? limit - 2 : limit, user);

    ctx->eud_sgpr = TX_NO_SGPR;
    ctx->vb_table_sgpr = TX_NO_SGPR;
    ctx->vertex_offset_sgpr = TX_NO_SGPR;
    ctx->instance_offset_sgpr = TX_NO_SGPR;
    ctx->ps_state_sgpr = TX_NO_SGPR;

    if (eud)
    {
        ctx->eud_sgpr = (uint8_t)next;
        next += 2;
    }

    if (vb_table)
    {
        ctx->vb_table_sgpr = (uint8_t)next;
        next += 2;
    }

    if (ctx->vs)
    {
        ctx->vertex_offset_sgpr = (uint8_t)next++;
        ctx->instance_offset_sgpr = (uint8_t)next++;
    }

    ctx->user_sgprs = next;

    if (!ctx->vs)
        ctx->ps_state_sgpr = (uint8_t)next++;

    uint32_t eud_at = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        if (list[i]->in_table)
        {
            list[i]->base_sgpr = table_sgpr[table_of(list[i]->kind)];
            continue;
        }

        if (user[i])
            continue;

        list[i]->in_eud = true;
        list[i]->base_sgpr = ctx->eud_sgpr;
        list[i]->load_offset = (uint16_t)eud_at;
        list[i]->start = (uint8_t)(16 + eud_at);
        eud_at += resource_size(list[i]);

        if (eud_at > 240)
            return tx_fail(ctx, TRANSLATE_LIMIT, "extended user data over 240 dwords");
    }

    ctx->eud_dwords = eud_at;

    ctx->vb_window_sgpr = vb_table ? (uint8_t)sgpr_alloc(ctx, &next, 4 * (ctx->vs_input_count < TX_VB_WINDOW ? ctx->vs_input_count : TX_VB_WINDOW), 4)
                                   : TX_NO_SGPR;
    ctx->live_sgpr = ctx->uses_live ? (uint8_t)sgpr_alloc(ctx, &next, 2, 2) : TX_NO_SGPR;

    uint32_t flow_total = 0;

    for (uint32_t d = 0; d < ctx->max_depth; ++d)
        flow_total += ctx->flow_size[d];

    uint32_t flow_at = sgpr_alloc(ctx, &next, flow_total, 2);

    for (uint32_t d = 0; d < ctx->max_depth; ++d)
    {
        ctx->flow_sgpr[d] = (uint8_t)flow_at;
        flow_at += ctx->flow_size[d];
    }

    ctx->scratch_sgpr = (uint8_t)sgpr_alloc(ctx, &next, TX_SCRATCH_SGPRS, 4);
    ctx->resource_window_sgpr = TX_NO_SGPR;
    ctx->sampler_window_sgpr = TX_NO_SGPR;
    ctx->on_demand_count = 0;

    uint32_t resident_need = align_up(next, 4);

    for (uint32_t i = 0; i < count; ++i)
        if (list[i]->in_eud || list[i]->in_table)
            resident_need += resource_size(list[i]);

    if (resident_need <= TX_SGPR_LIMIT)
    {
        for (uint32_t i = 0; i < count; ++i)
            if (list[i]->in_eud || list[i]->in_table)
                list[i]->sgpr = (uint8_t)sgpr_alloc(ctx, &next, resource_size(list[i]), 4);
    }
    else
    {
        bool samplers = false;

        for (uint32_t i = 0; i < count; ++i)
            samplers = samplers || ((list[i]->in_eud || list[i]->in_table) && list[i]->kind == TX_RES_SAMPLER);

        ctx->resource_window_sgpr = (uint8_t)sgpr_alloc(ctx, &next, 8, 4);

        if (samplers)
            ctx->sampler_window_sgpr = (uint8_t)sgpr_alloc(ctx, &next, 4, 4);

        for (uint32_t i = 0; i < count; ++i)
        {
            if (!list[i]->in_eud && !list[i]->in_table)
                continue;

            const uint32_t at = align_up(next, 4);

            if (at + resource_size(list[i]) <= TX_SGPR_LIMIT)
            {
                list[i]->sgpr = (uint8_t)sgpr_alloc(ctx, &next, resource_size(list[i]), 4);
                continue;
            }

            list[i]->on_demand = true;
            list[i]->sgpr = list[i]->kind == TX_RES_SAMPLER ? ctx->sampler_window_sgpr : ctx->resource_window_sgpr;
            ctx->on_demand_count++;
        }
    }

    if (ctx->failed)
        return false;

    uint32_t cache_at = align_up(next, 4);
    const uint32_t cache_rows = cache_at < TX_SGPR_LIMIT ? (TX_SGPR_LIMIT - cache_at) / 4 : 0;
    bool chosen[TX_CB_ROWS_MAX] = {};
    uint32_t picked = 0;

    while (picked < cache_rows && picked < ctx->cb_row_count)
    {
        uint32_t best = TX_CB_ROWS_MAX;

        for (uint32_t i = 0; i < ctx->cb_row_count; ++i)
            if (!chosen[i] && (best == TX_CB_ROWS_MAX || ctx->cb_rows[i].uses > ctx->cb_rows[best].uses))
                best = i;

        chosen[best] = true;
        picked++;
    }

    for (uint32_t i = 0; i < ctx->cb_row_count; ++i)
        if (chosen[i])
        {
            ctx->cb_rows[i].sgpr = (uint8_t)cache_at;
            cache_at += 4;
        }

    ctx->result->cb_cached_rows = picked;
    ctx->sgpr_end = picked ? cache_at : next;

    for (uint32_t i = 0; i < count; ++i)
        if (user[i] && !list[i]->in_table)
            resource_slot(ctx, list[i]);

    for (uint32_t t = 0; t < 3; ++t)
    {
        if (table_sgpr[t] == TX_NO_SGPR)
            continue;

        uint32_t chunks = 0;

        for (uint32_t c = 0; c < 4; ++c)
            if (table_mask[t][c])
            {
                chunks |= 1u << c;
                ctx->table_masks[ctx->table_count++] = table_mask[t][c];
            }

        add_slot(ctx, TABLE_USAGE[t], 0, table_sgpr[t], gnm_slot_chunk_mask(chunks));
    }

    if (eud)
        add_slot(ctx, GNM_USAGE_PTR_EXTENDED_USER_DATA, 1, ctx->eud_sgpr, 0);

    if (vb_table)
        add_slot(ctx, GNM_USAGE_PTR_VERTEX_BUFFER_TABLE, 0, ctx->vb_table_sgpr, gnm_slot_chunk_mask(1));

    for (uint32_t i = 0; i < count; ++i)
        if (list[i]->in_eud)
            resource_slot(ctx, list[i]);

    return !ctx->failed;
}

static void sort_cb_rows(tx_context_t* ctx)
{
    for (uint32_t i = 1; i < ctx->cb_row_count; ++i)
    {
        const tx_cb_row_t row = ctx->cb_rows[i];
        const uint32_t key = ((uint32_t)row.cb << 16) | row.row;
        uint32_t j = i;

        while (j > 0 && (((uint32_t)ctx->cb_rows[j - 1].cb << 16) | ctx->cb_rows[j - 1].row) > key)
        {
            ctx->cb_rows[j] = ctx->cb_rows[j - 1];
            j--;
        }

        ctx->cb_rows[j] = row;
    }
}

static bool layout_vgprs(tx_context_t* ctx)
{
    uint32_t next = 0;

    if (ctx->vs)
    {
        next = 4 + 4 * ctx->vs_input_count;

        for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
        {
            tx_input_reg_t* in = &ctx->input_regs[r];

            if (in->kind == TX_IN_VARYING)
                for (uint32_t c = 0; c < in->size; ++c)
                    in->vgpr[c] = (uint16_t)(4 + 4 * in->vs_index + c);
            else if (in->kind == TX_IN_INSTANCE_ID)
                in->vgpr[0] = 3;
            else if (in->kind == TX_IN_VERTEX)
                in->vgpr[0] = 0;
        }
    }
    else
    {
        bool persp_centroid = false;
        bool linear = false;
        bool linear_centroid = false;
        uint8_t pos_mask = 0;
        bool front_face = false;

        for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
        {
            const tx_input_reg_t* in = &ctx->input_regs[r];

            if (in->kind == TX_IN_VARYING && !in->flat)
            {
                persp_centroid |= !in->noperspective && in->centroid;
                linear |= in->noperspective && !in->centroid;
                linear_centroid |= in->noperspective && in->centroid;
            }
            else if (in->kind == TX_IN_POSITION)
            {
                pos_mask |= in->mask;
            }
            else if (in->kind == TX_IN_FRONT_FACE)
            {
                front_face = true;
            }
        }

        ctx->ena = ENA_PERSP_CENTER;
        ctx->sys_vgpr_persp = 0;
        next = 2;

        if (persp_centroid)
        {
            ctx->ena |= ENA_PERSP_CENTROID;
            ctx->sys_vgpr_persp_centroid = (uint16_t)next;
            next += 2;
        }

        if (linear)
        {
            ctx->ena |= ENA_LINEAR_CENTER;
            ctx->sys_vgpr_linear = (uint16_t)next;
            next += 2;
        }

        if (linear_centroid)
        {
            ctx->ena |= ENA_LINEAR_CENTROID;
            ctx->sys_vgpr_linear_centroid = (uint16_t)next;
            next += 2;
        }

        for (uint32_t c = 0; c < 4; ++c)
        {
            ctx->sys_vgpr_pos[c] = TX_NONE;

            if (pos_mask & (1u << c))
            {
                ctx->ena |= ENA_POS_X << c;
                ctx->sys_vgpr_pos[c] = (uint16_t)next++;
            }
        }

        ctx->sys_vgpr_front_face = TX_NONE;

        if (front_face)
        {
            ctx->ena |= ENA_FRONT_FACE;
            ctx->sys_vgpr_front_face = (uint16_t)next++;
        }

        for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
        {
            tx_input_reg_t* in = &ctx->input_regs[r];

            if (in->kind == TX_IN_POSITION)
            {
                for (uint32_t c = 0; c < 4; ++c)
                    if (in->mask & (1u << c))
                        in->vgpr[c] = ctx->sys_vgpr_pos[c];
            }
            else if (in->kind == TX_IN_FRONT_FACE)
            {
                for (uint32_t c = 0; c < 4; ++c)
                    if (in->mask & (1u << c))
                        in->vgpr[c] = ctx->sys_vgpr_front_face;
            }
        }

        for (uint32_t i = 0; i < ctx->ps_input_count; ++i)
        {
            tx_input_reg_t* in = &ctx->input_regs[ctx->ps_input_reg[i]];

            for (uint32_t c = 0; c < 4; ++c)
                if (in->mask & (1u << c))
                    in->vgpr[c] = (uint16_t)(next + c);

            next += 4;
        }
    }

    ctx->temp_vgpr = next;
    next += ctx->temp_regs;
    ctx->output_vgpr = next;

    for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
    {
        tx_output_reg_t* out = &ctx->output_regs[r];

        if (!out->declared)
            continue;

        out->vgpr = (uint16_t)next;
        next += 4;

        if (ctx->vs && out->system_value != DXBC_SV_POSITION)
            ctx->param_reg[ctx->param_count++] = (uint8_t)r;
    }

    if (ctx->gb_active && !(ctx->output_regs[0].declared && ctx->output_regs[2].declared))
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "G-buffer targets 0 and 2 are not declared");

    if (ctx->gb_active)
    {
        ctx->gb_vgpr = next;
        next += 4;
    }

    for (uint32_t d = 0; d < ctx->max_depth; ++d)
        ctx->flow_vgpr[d] = ctx->flow_switch[d] ? (uint16_t)next++ : TX_NONE;

    ctx->scratch_vgpr = next;
    ctx->vgpr_end = next + TX_SCRATCH_VGPRS;

    if (ctx->vgpr_end > 256)
        return tx_fail(ctx, TRANSLATE_LIMIT, "out of VGPRs");

    if (ctx->vs && (ctx->position_output < 0 || !ctx->output_regs[ctx->position_output].declared))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "vertex shader without a position output");

    return true;
}

static void reset_emit(tx_context_t* ctx, uint32_t* words, uint32_t capacity)
{
    gcn_code_init(&ctx->code, words, capacity);
    ctx->vm_issued = 0;
    ctx->vm_done = 0;
    ctx->vm_barrier = 0;
    ctx->vm_last_store = 0;
    memset(ctx->vgpr_vm, 0, sizeof(ctx->vgpr_vm));
    memset(ctx->sgpr_lgkm, 0, sizeof(ctx->sgpr_lgkm));
    ctx->lgkm_pending = false;
    ctx->depth = 0;
    ctx->kill_branch_count = 0;
    ctx->ret_branch_count = 0;
    ctx->scratch_next = 0;
    ctx->scratch_sgpr_next = 0;
    ctx->result->cb_uncached_reads = 0;
}

static void emit_descriptor_loads(tx_context_t* ctx)
{
    for (uint32_t i = 0; i < ctx->resource_count; ++i)
    {
        const tx_resource_t* r = &ctx->resources[i];

        if ((r->in_eud || r->in_table) && !r->on_demand)
            tx_s_load(ctx, resource_size(r) == 8 ? GCN_S_LOAD_DWORDX8 : GCN_S_LOAD_DWORDX4, r->sgpr, r->base_sgpr, r->load_offset, resource_size(r));
    }

    uint32_t i = 0;

    while (i < ctx->cb_row_count)
    {
        const tx_cb_row_t* row = &ctx->cb_rows[i];

        if (row->sgpr == TX_NO_SGPR)
        {
            i++;
            continue;
        }

        uint32_t run = 1;

        while (run < 4 && i + run < ctx->cb_row_count && ctx->cb_rows[i + run].cb == row->cb && ctx->cb_rows[i + run].row == row->row + run &&
               ctx->cb_rows[i + run].sgpr == row->sgpr + 4 * run)
            run++;

        if (run == 3)
            run = 2;

        const gcn_smrd_t op = run == 4 ? GCN_S_BUFFER_LOAD_DWORDX16 : (run == 2 ? GCN_S_BUFFER_LOAD_DWORDX8 : GCN_S_BUFFER_LOAD_DWORDX4);
        const tx_resource_t* cb = nullptr;

        for (uint32_t k = 0; k < ctx->resource_count; ++k)
            if (ctx->resources[k].kind == TX_RES_CBUFFER && ctx->resources[k].reg == row->cb)
                cb = &ctx->resources[k];

        if (cb && cb->sgpr != TX_NO_SGPR)
            tx_s_buffer_load(ctx, op, row->sgpr, tx_resident(ctx, cb), 4u * row->row, 4 * run);

        i += run;
    }
}

static void zero_outputs(tx_context_t* ctx)
{
    for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
        if (ctx->output_regs[r].declared)
            for (uint32_t c = 0; c < 4; ++c)
                tx_mov_v(ctx, ctx->output_regs[r].vgpr + c, tx_value_t{ GCN_ZERO, 0 });

    if (ctx->gb_active)
        for (uint32_t c = 0; c < 4; ++c)
            tx_mov_v(ctx, ctx->gb_vgpr + c, tx_value_t{ GCN_ZERO, 0 });
}

static void emit_vs_prologue(tx_context_t* ctx)
{
    emit_descriptor_loads(ctx);

    if (ctx->uses_live)
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, ctx->live_sgpr, GCN_EXEC_LO);

    const tx_value_t zero = { GCN_ZERO, 0 };
    tx_value_t sad[3] = { { gcn_s(ctx->vertex_offset_sgpr), 0 }, zero, { tx_vgpr_operand(0), 0 } };

    tx_valu(ctx, GCN_V_SAD_U32, 0, sad, 3, 0, 0, false);
    sad[0].operand = gcn_s(ctx->instance_offset_sgpr);
    sad[2].operand = tx_vgpr_operand(3);
    tx_valu(ctx, GCN_V_SAD_U32, 3, sad, 3, 0, 0, false);

    uint32_t done = 0;

    while (done < ctx->vs_input_count)
    {
        const uint32_t batch = ctx->vs_input_count - done < TX_VB_WINDOW ? ctx->vs_input_count - done : TX_VB_WINDOW;

        for (uint32_t i = 0; i < batch; ++i)
            tx_s_load(ctx, GCN_S_LOAD_DWORDX4, ctx->vb_window_sgpr + 4 * i, ctx->vb_table_sgpr, 4 * (done + i), 4);

        for (uint32_t i = 0; i < batch; ++i)
        {
            const uint32_t k = done + i;
            const uint32_t reg = ctx->vs_input_reg[k];
            const tx_input_reg_t* in = &ctx->input_regs[reg];
            const bool instanced = (ctx->options->instance_inputs >> reg) & 1;
            gcn_buffer_t args = {};

            args.vdata = (uint8_t)(4 + 4 * k);
            args.vaddr = instanced ? 3 : 0;
            args.srsrc = (uint8_t)(ctx->vb_window_sgpr + 4 * i);
            args.soffset = GCN_ZERO;
            args.idxen = true;
            tx_use_range(ctx, gcn_s(args.srsrc), 4);
            tx_use(ctx, tx_vgpr_operand(args.vaddr));
            tx_def_v(ctx, args.vdata, in->size);
            gcn_mubuf(&ctx->code, (gcn_mubuf_t)(GCN_BUFFER_LOAD_FORMAT_X + in->size - 1), &args);
            tx_vm_load(ctx, args.vdata, in->size);
        }

        done += batch;
    }

    for (uint32_t k = 0; k < ctx->vs_input_count; ++k)
    {
        const uint32_t reg = ctx->vs_input_reg[k];
        const tx_input_reg_t* in = &ctx->input_regs[reg];
        const uint8_t xyz = (uint8_t)(ctx->unit_xyz[reg] & in->mask);

        if (!ctx->unit_xyz[reg])
            continue;

        for (uint32_t c = 0; c < 3; ++c)
        {
            if (!(xyz & (1u << c)))
                continue;

            const uint32_t v = in->vgpr[c];
            const tx_value_t mul[2] = { { GCN_LITERAL, UNIT_FIX_SCALE }, { tx_vgpr_operand(v), 0 } };
            const tx_value_t add[2] = { { GCN_LITERAL, UNIT_FIX_BIAS }, { tx_vgpr_operand(v), 0 } };

            tx_valu(ctx, GCN_VOP3_FROM_VOP2 + GCN_V_MUL_F32, v, mul, 2, 0, 0, false);
            tx_valu(ctx, GCN_VOP3_FROM_VOP2 + GCN_V_ADD_F32, v, add, 2, 0, 0, false);
        }

        if (ctx->unit_w[reg] && (in->mask & 8) && in->vgpr[3] != TX_NONE)
        {
            const uint32_t v = in->vgpr[3];

            tx_vcmp(ctx, GCN_CMP_F32, GCN_FCMP_NEQ, zero, tx_value_t{ tx_vgpr_operand(v), 0 }, 0, 0);
            tx_select(ctx, v, zero, tx_value_t{ GCN_FLOAT_ONE, FLOAT_ONE });
        }
    }

    zero_outputs(ctx);
}

static void emit_ps_prologue(tx_context_t* ctx)
{
    const uint32_t before = ctx->code.count;

    if (ctx->ps_input_count)
        gcn_sop1(&ctx->code, GCN_S_MOV_B32, GCN_M0, gcn_s(ctx->ps_state_sgpr));

    const uint32_t after_m0 = ctx->code.count;

    emit_descriptor_loads(ctx);

    if (ctx->uses_live)
    {
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, ctx->live_sgpr, GCN_EXEC_LO);

        if (ctx->uses_wqm)
            gcn_sop1(&ctx->code, GCN_S_WQM_B64, GCN_EXEC_LO, GCN_EXEC_LO);
    }

    if (ctx->ps_input_count && ctx->code.count == after_m0 && after_m0 != before)
        gcn_sopp(&ctx->code, GCN_S_NOP, 0);

    for (uint32_t i = 0; i < ctx->ps_input_count; ++i)
    {
        const tx_input_reg_t* in = &ctx->input_regs[ctx->ps_input_reg[i]];
        uint32_t ij = ctx->sys_vgpr_persp;

        if (in->noperspective)
            ij = in->centroid ? ctx->sys_vgpr_linear_centroid : ctx->sys_vgpr_linear;
        else if (in->centroid)
            ij = ctx->sys_vgpr_persp_centroid;

        for (uint32_t c = 0; c < 4; ++c)
        {
            if (!(in->mask & (1u << c)))
                continue;

            const uint8_t v = (uint8_t)in->vgpr[c];

            tx_def_v(ctx, v, 1);

            if (in->flat)
            {
                gcn_vintrp(&ctx->code, GCN_V_INTERP_MOV_F32, v, GCN_INTERP_P0, in->attribute, (uint8_t)c);
            }
            else
            {
                gcn_vintrp(&ctx->code, GCN_V_INTERP_P1_F32, v, (uint8_t)ij, in->attribute, (uint8_t)c);
                gcn_vintrp(&ctx->code, GCN_V_INTERP_P2_F32, v, (uint8_t)(ij + 1), in->attribute, (uint8_t)c);
            }
        }
    }

    if (ctx->sys_vgpr_pos[3] != TX_NONE)
    {
        const tx_value_t w = { tx_vgpr_operand(ctx->sys_vgpr_pos[3]), 0 };

        tx_valu(ctx, GCN_VOP3_FROM_VOP1 + GCN_V_RCP_F32, ctx->sys_vgpr_pos[3], &w, 1, 0, 0, false);
    }

    if (ctx->sys_vgpr_front_face != TX_NONE)
    {
        const tx_value_t face = { tx_vgpr_operand(ctx->sys_vgpr_front_face), 0 };

        tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_NE, tx_value_t{ GCN_ZERO, 0 }, face, 0, 0);
        tx_select(ctx, ctx->sys_vgpr_front_face, tx_value_t{ GCN_ZERO, 0 }, tx_value_t{ gcn_int(-1), 0xFFFFFFFFu });
    }

    zero_outputs(ctx);
}

static uint8_t target_format(const tx_context_t* ctx, uint32_t target)
{
    const uint8_t f = target < TRANSLATE_TARGETS_MAX ? ctx->options->target_format[target] : 0;

    return f ? f : TRANSLATE_TARGET_FP16_ABGR;
}

static bool compressed_format(uint8_t format)
{
    return format == TRANSLATE_TARGET_FP16_ABGR || format == TRANSLATE_TARGET_UNORM16_ABGR || format == TRANSLATE_TARGET_SNORM16_ABGR;
}

static void emit_vs_epilogue(tx_context_t* ctx)
{
    const tx_output_reg_t* pos = &ctx->output_regs[ctx->position_output];
    gcn_export_t e = {};

    if (ctx->uses_live)
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, gcn_s(ctx->live_sgpr));

    tx_use_range(ctx, tx_vgpr_operand(pos->vgpr), 4);
    e.target = gcn_exp_pos(0);
    e.enable = 0xF;
    e.done = true;

    for (uint32_t c = 0; c < 4; ++c)
        e.vsrc[c] = (uint8_t)(pos->vgpr + c);

    gcn_exp(&ctx->code, &e);

    for (uint32_t k = 0; k < ctx->param_count; ++k)
    {
        const tx_output_reg_t* out = &ctx->output_regs[ctx->param_reg[k]];
        gcn_export_t p = {};

        tx_use_range(ctx, tx_vgpr_operand(out->vgpr), 4);
        p.target = gcn_exp_param(k);
        p.enable = 0xF;

        for (uint32_t c = 0; c < 4; ++c)
            p.vsrc[c] = (uint8_t)(out->vgpr + c);

        gcn_exp(&ctx->code, &p);
    }

    tx_endpgm(ctx);
}

static uint32_t targets_descending(const tx_context_t* ctx, uint8_t* regs)
{
    uint32_t count = 0;

    for (int32_t t = TRANSLATE_TARGETS_MAX - 1; t >= 0; --t)
        for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
            if (ctx->output_regs[r].declared && ctx->output_regs[r].target == (uint32_t)t)
                regs[count++] = (uint8_t)r;

    return count;
}

static uint32_t export_slot(const tx_context_t* ctx, uint32_t target)
{
    uint32_t below = 0;

    for (uint32_t t = 0; t < target && t < TRANSLATE_TARGETS_MAX; ++t)
        for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
            if (ctx->output_regs[r].declared && ctx->output_regs[r].target == t)
            {
                ++below;
                break;
            }

    return below;
}

static tx_value_t gb_v(uint32_t vgpr)
{
    return tx_value_t{ tx_vgpr_operand(vgpr), 0 };
}

static tx_value_t gb_c(uint32_t bits)
{
    return tx_value_t{ gcn_constant(bits), bits };
}

static void gb_op(tx_context_t* ctx, uint16_t op3, uint32_t dst, tx_value_t a, tx_value_t b)
{
    const tx_value_t args[2] = { a, b };

    tx_valu(ctx, op3, dst, args, 2, 0, 0, false);
}

static void gb_mad(tx_context_t* ctx, uint32_t dst, tx_value_t a, tx_value_t b, tx_value_t c)
{
    const tx_value_t args[3] = { a, b, c };

    tx_valu(ctx, GCN_V_MAD_F32, dst, args, 3, 0, 0, false);
}

static void emit_gbuffer_specular(tx_context_t* ctx)
{
    const uint16_t add = (uint16_t)(GCN_VOP3_FROM_VOP2 + GCN_V_ADD_F32);
    const uint16_t mul = (uint16_t)(GCN_VOP3_FROM_VOP2 + GCN_V_MUL_F32);
    const uint32_t pc = ctx->output_regs[2].vgpr;
    const uint32_t gb = ctx->gb_vgpr;
    const bool decal = ctx->options->gbuffer_decal;

    ctx->scratch_next = 0;
    ctx->scratch_sgpr_next = 0;

    if (ctx->gb_target3)
    {
        const uint32_t t3 = ctx->output_regs[3].vgpr;

        for (uint32_t c = 0; c < 3; ++c)
            tx_mov_v(ctx, t3 + c, gb_c(0));

        tx_mov_v(ctx, t3 + 3, gb_v(pc + 3));
    }

    const uint32_t y = tx_scratch_v(ctx, 1, 1);
    const uint32_t co = tx_scratch_v(ctx, 1, 1);
    const uint32_t cg = tx_scratch_v(ctx, 1, 1);
    const uint32_t t = tx_scratch_v(ctx, 1, 1);
    const uint32_t alpha = tx_scratch_v(ctx, 1, 1);

    if (decal)
    {
        const uint32_t inverse = tx_scratch_v(ctx, 1, 1);
        const tx_value_t a = gb_v(pc + 3);

        tx_mov_v(ctx, alpha, a);
        tx_valu(ctx, (uint16_t)(GCN_VOP3_FROM_VOP1 + GCN_V_RCP_F32), inverse, &a, 1, 0, 0, false);
        tx_vcmp(ctx, GCN_CMP_F32, GCN_FCMP_LT, gb_c(0x358637BDu), a, 0, 2);
        tx_select(ctx, inverse, gb_c(0), gb_v(inverse));
        gb_op(ctx, mul, y, gb_v(pc), gb_v(inverse));
        gb_op(ctx, mul, co, gb_v(pc + 1), gb_v(inverse));
        gb_op(ctx, add, co, gb_v(co), gb_c(0xBF000000u));
    }
    else
    {
        tx_mov_v(ctx, y, gb_v(pc));
        gb_op(ctx, add, co, gb_v(pc + 1), gb_c(0xBF000000u));
    }

    gb_op(ctx, mul, co, gb_v(co), gb_c(0x40000000u));
    tx_vcmp(ctx, GCN_CMP_F32, GCN_FCMP_LT, gb_c(0x3F000000u), gb_v(gb + 3), 0, 0);
    tx_select(ctx, cg, gb_v(co), gb_v(gb + 2));
    tx_select(ctx, co, gb_v(co), gb_v(gb + 1));
    tx_select(ctx, y, gb_v(y), gb_v(gb));
    gb_mad(ctx, t, gb_v(cg), gb_c(0xBF000000u), gb_v(y));
    tx_mov_v(ctx, pc + 3, gb_v(pc + 2));
    gb_op(ctx, add, pc + 1, gb_v(cg), gb_v(t));
    gb_mad(ctx, pc + 2, gb_v(co), gb_c(0xBF000000u), gb_v(t));
    gb_op(ctx, add, pc, gb_v(pc + 2), gb_v(co));

    if (decal)
        for (uint32_t c = 0; c < 3; ++c)
            gb_op(ctx, mul, pc + c, gb_v(pc + c), gb_v(alpha));

    ctx->scratch_next = 0;
    ctx->scratch_sgpr_next = 0;
}

static void emit_ps_epilogue(tx_context_t* ctx)
{
    uint8_t regs[TX_REGS_MAX];
    const uint32_t count = targets_descending(ctx, regs);

    if (ctx->uses_live)
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, gcn_s(ctx->live_sgpr));

    if (ctx->gb_active)
        emit_gbuffer_specular(ctx);

    if (!count)
    {
        gcn_export_t e = {};

        e.target = GCN_EXP_NULL;
        e.valid_mask = true;
        e.done = true;
        gcn_exp(&ctx->code, &e);
    }

    for (uint32_t i = 0; i < count; ++i)
    {
        const tx_output_reg_t* out = &ctx->output_regs[regs[i]];
        const uint8_t format = target_format(ctx, out->target);
        gcn_export_t e = {};

        e.target = gcn_exp_mrt(export_slot(ctx, out->target));
        e.valid_mask = i == 0;
        e.done = i + 1 == count;

        if (compressed_format(format))
        {
            const gcn_vop2_t pack = format == TRANSLATE_TARGET_FP16_ABGR
                                        ? GCN_V_CVT_PKRTZ_F16_F32
                                        : (format == TRANSLATE_TARGET_UNORM16_ABGR ? GCN_V_CVT_PKNORM_U16_F32 : GCN_V_CVT_PKNORM_I16_F32);
            const uint32_t packed = out->vgpr;

            tx_use_range(ctx, tx_vgpr_operand(out->vgpr), 4);

            for (uint32_t h = 0; h < 2; ++h)
            {
                const tx_value_t args[2] = { { tx_vgpr_operand(out->vgpr + 2 * h), 0 }, { tx_vgpr_operand(out->vgpr + 2 * h + 1), 0 } };

                tx_valu(ctx, (uint16_t)(GCN_VOP3_FROM_VOP2 + pack), packed + h, args, 2, 0, 0, false);
            }

            e.compressed = true;
            e.enable = 0xF;
            e.vsrc[0] = (uint8_t)packed;
            e.vsrc[1] = (uint8_t)(packed + 1);
            gcn_exp(&ctx->code, &e);
            continue;
        }

        const uint32_t channels = format == TRANSLATE_TARGET_32_R ? 1 : (format == TRANSLATE_TARGET_32_GR ? 2 : 4);

        tx_use_range(ctx, tx_vgpr_operand(out->vgpr), channels);
        e.enable = (uint8_t)((1u << channels) - 1);

        for (uint32_t c = 0; c < channels; ++c)
            e.vsrc[c] = (uint8_t)(out->vgpr + c);

        gcn_exp(&ctx->code, &e);
    }

    tx_endpgm(ctx);

    if (!ctx->kill_branch_count)
        return;

    const uint32_t kill = ctx->code.count;

    for (uint32_t i = 0; i < ctx->kill_branch_count; ++i)
        if (!ctx->code.overflow && !gcn_patch_branch(&ctx->code, ctx->kill_branches[i], kill))
            tx_fail(ctx, TRANSLATE_LIMIT, "discard branch out of range");

    gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, GCN_ZERO);

    gcn_export_t e = {};

    e.target = count ? gcn_exp_mrt(export_slot(ctx, ctx->output_regs[regs[0]].target)) : GCN_EXP_NULL;
    e.compressed = count && compressed_format(target_format(ctx, ctx->output_regs[regs[0]].target));
    e.valid_mask = true;
    e.done = true;
    gcn_exp(&ctx->code, &e);
    tx_endpgm(ctx);
}

static bool emit_program(tx_context_t* ctx)
{
    gcn_sop1(&ctx->code, GCN_S_MOV_B32, GCN_VCC_HI, GCN_LITERAL, 0);

    if (ctx->vs)
        emit_vs_prologue(ctx);
    else
        emit_ps_prologue(ctx);

    for (uint32_t i = 0; i < ctx->program.instruction_count && !ctx->failed; ++i)
    {
        ctx->current_instruction = i;

        if (!tx_lower_instruction(ctx, &ctx->program.instructions[i]))
            return false;
    }

    if (ctx->failed)
        return false;

    if (ctx->depth)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "unterminated if");

    const uint32_t end = ctx->code.count;

    for (uint32_t i = 0; i < ctx->ret_branch_count; ++i)
        if (!ctx->code.overflow && !gcn_patch_branch(&ctx->code, ctx->ret_branches[i], end))
            return tx_fail(ctx, TRANSLATE_LIMIT, "return branch out of range");

    tx_join(ctx);

    if (ctx->vs)
        emit_vs_epilogue(ctx);
    else
        emit_ps_epilogue(ctx);

    return !ctx->failed;
}

static uint32_t vb_chunk_mask(uint32_t inputs)
{
    return inputs >= 32 ? 0xFFFFFFFFu : (1u << inputs) - 1;
}

static bool build_vs(tx_context_t* ctx, uint32_t code_bytes)
{
    gnm_vs_info_t* info = (gnm_vs_info_t*)codx_calloc(1, sizeof(gnm_vs_info_t));

    if (!info)
        return tx_fail(ctx, TRANSLATE_NO_MEMORY, "out of memory");

    info->rsrc1 = gnm_rsrc1(ctx->vgpr_end, ctx->sgpr_end + 2, 3);
    info->rsrc2 = ctx->user_sgprs << 1;
    info->vs_out_config = (ctx->param_count > 1 ? ctx->param_count - 1 : 0) << 1;
    info->pos_format = 4;
    info->cl_vs_out_cntl = 0;
    info->fetch_control = (uint8_t)((ctx->vertex_offset_sgpr & 0xF) | ((ctx->instance_offset_sgpr & 0xF) << 4));
    info->slot_count = ctx->slot_count;
    memcpy(info->slots, ctx->slots, sizeof(gnm_usage_slot_t) * ctx->slot_count);
    info->input_count = ctx->vs_input_count;

    for (uint32_t k = 0; k < ctx->vs_input_count; ++k)
    {
        info->inputs[k].semantic = (uint8_t)k;
        info->inputs[k].vgpr = (uint8_t)(4 + 4 * k);
        info->inputs[k].size = ctx->input_regs[ctx->vs_input_reg[k]].size;
    }

    info->export_count = ctx->param_count;

    for (uint32_t k = 0; k < ctx->param_count; ++k)
    {
        info->exports[k].semantic = ctx->param_reg[k];
        info->exports[k].out_index = (uint8_t)k;
    }

    const size_t size = gnm_vs_header_size(info);

    ctx->result->header = (uint8_t*)codx_malloc(size);

    if (!ctx->result->header || !gnm_vs_header(info, code_bytes, ctx->result->header, size))
    {
        codx_free(info);
        return tx_fail(ctx, TRANSLATE_NO_MEMORY, "header");
    }

    ctx->result->header_size = (uint32_t)size;
    codx_free(info);

    const size_t fetch = gnm_vs_fetch_size(ctx->result->header, size);

    ctx->result->fetch = (uint32_t*)codx_malloc(fetch ? fetch : 4);

    if (!ctx->result->fetch)
        return tx_fail(ctx, TRANSLATE_NO_MEMORY, "fetch shader");

    ctx->result->fetch_size = (uint32_t)gnm_vs_fetch_shader(ctx->result->header, size, ctx->result->fetch, fetch / 4, &ctx->result->fetch_modifier);
    return ctx->result->fetch_size == fetch || tx_fail(ctx, TRANSLATE_LIMIT, "fetch shader size");
}

static bool build_ps(tx_context_t* ctx, uint32_t code_bytes)
{
    gnm_ps_info_t* info = (gnm_ps_info_t*)codx_calloc(1, sizeof(gnm_ps_info_t));

    if (!info)
        return tx_fail(ctx, TRANSLATE_NO_MEMORY, "out of memory");

    info->rsrc1 = gnm_rsrc1(ctx->vgpr_end, ctx->sgpr_end + 2, 0);
    info->rsrc2 = ctx->user_sgprs << 1;
    info->z_format = 0;
    info->input_ena = ctx->ena;
    info->input_addr = ctx->ena;
    info->in_control = ctx->ps_input_count;
    info->baryc_cntl = (ctx->ena & ENA_FRONT_FACE) ? 0x1000000u : 0u;

    info->db_shader_control = 0x10u | (ctx->uses_discard ? 0x40u : 0u) | (ctx->early_depth ? 0x1400u : 0u);

    for (uint32_t r = 0; r < TX_REGS_MAX; ++r)
    {
        const tx_output_reg_t* out = &ctx->output_regs[r];

        if (!out->declared)
            continue;

        const uint8_t format = target_format(ctx, out->target);
        uint32_t mask = format == TRANSLATE_TARGET_32_R ? 1u : (format == TRANSLATE_TARGET_32_GR ? 3u : 0xFu);

        if (out->mask & mask)
            mask &= out->mask;

        info->col_format |= (uint32_t)format << (4 * export_slot(ctx, out->target));
        info->cb_shader_mask |= mask << (4 * out->target);
    }

    info->slot_count = ctx->slot_count;
    memcpy(info->slots, ctx->slots, sizeof(gnm_usage_slot_t) * ctx->slot_count);
    info->input_count = ctx->ps_input_count;

    for (uint32_t i = 0; i < ctx->ps_input_count; ++i)
    {
        const tx_input_reg_t* in = &ctx->input_regs[ctx->ps_input_reg[i]];

        info->inputs[i].semantic = ctx->ps_input_reg[i];
        info->inputs[i].flat = in->flat;
        info->inputs[i].linear = in->noperspective;
    }

    const size_t size = gnm_ps_header_size(info);

    ctx->result->header = (uint8_t*)codx_malloc(size);

    if (!ctx->result->header || !gnm_ps_header(info, code_bytes, ctx->result->header, size))
    {
        codx_free(info);
        return tx_fail(ctx, TRANSLATE_NO_MEMORY, "header");
    }

    ctx->result->header_size = (uint32_t)size;
    codx_free(info);
    return true;
}

static bool same_text(const char* a, const char* b, bool any_case)
{
    if (!a || !b)
        return false;

    for (;; ++a, ++b)
    {
        char x = *a;
        char y = *b;

        if (any_case)
        {
            x = x >= 'A' && x <= 'Z' ? (char)(x + 32) : x;
            y = y >= 'A' && y <= 'Z' ? (char)(y + 32) : y;
        }

        if (x != y)
            return false;

        if (!x)
            return true;
    }
}

static bool cbuffer_variable(const dxbc_rdef_t* rdef, const char* buffer, const char* variable, uint32_t* offset)
{
    for (uint32_t i = 0; i < rdef->buffer_count; ++i)
    {
        dxbc_cbuffer_t cb;

        if (!dxbc_rdef_cbuffer(rdef, i, &cb) || !same_text(cb.name, buffer, false))
            continue;

        for (uint32_t v = 0; v < cb.variable_count; ++v)
        {
            dxbc_variable_t var;

            if (dxbc_rdef_variable(rdef, &cb, v, &var) && same_text(var.name, variable, false))
            {
                *offset = var.offset;
                return true;
            }
        }
    }

    return false;
}

static void scan_oit(tx_context_t* ctx, const dxbc_container_t* container)
{
    const dxbc_chunk_t* chunk = dxbc_find_chunk(container, DXBC_TAG_RDEF);
    dxbc_rdef_t rdef;

    if (!chunk || !dxbc_parse_rdef(chunk, &rdef))
        return;

    for (uint32_t i = 0; i < rdef.binding_count; ++i)
    {
        dxbc_binding_t b;

        if (!dxbc_rdef_binding(&rdef, i, &b) || b.bind_point > 255)
            continue;

        uint32_t offset = 0;

        if (b.type == 0 && same_text(b.name, "LightingGlobals", false) && cbuffer_variable(&rdef, "LightingGlobals", "oitMaxEntries", &offset) && offset % 4 == 0)
        {
            ctx->oit_entries = true;
            ctx->oit_entries_cb = (uint8_t)b.bind_point;
            ctx->oit_entries_dword = offset / 4;
        }
        else if (b.type == 0 && same_text(b.name, "$Globals", false) && cbuffer_variable(&rdef, "$Globals", "zFeatherComputeSprites", &offset) && offset % 4 == 0)
        {
            ctx->oit_feather = true;
            ctx->oit_feather_cb = (uint8_t)b.bind_point;
            ctx->oit_feather_dword = offset / 4;
        }
        else if (b.type >= 4 && b.type <= 11 && same_text(b.name, "gOit_Pixels", true))
        {
            ctx->oit_pixels = true;
            ctx->oit_pixels_uav = (uint8_t)b.bind_point;
        }
    }
}

static bool translate(tx_context_t* ctx, const void* data, size_t size)
{
    dxbc_container_t container;

    if (!dxbc_parse_container(data, size, &container))
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "not a DXBC container");

    const dxbc_chunk_t* code = dxbc_find_code(&container);

    if (!code || !dxbc_decode_program(code, &ctx->program))
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "shader code does not decode");

    const dxbc_chunk_t* isgn = dxbc_find_chunk(&container, DXBC_TAG_ISGN);
    const dxbc_chunk_t* osgn = dxbc_find_chunk(&container, DXBC_TAG_OSGN);

    if (!isgn)
        isgn = dxbc_find_chunk(&container, DXBC_TAG_ISG1);

    if (!osgn)
        osgn = dxbc_find_chunk(&container, DXBC_TAG_OSG1);

    if ((isgn && !dxbc_parse_signature(isgn, &ctx->inputs)) || (osgn && !dxbc_parse_signature(osgn, &ctx->outputs)))
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "signature does not parse");

    scan_oit(ctx, &container);

    if (ctx->program.stage != DXBC_STAGE_VS && ctx->program.stage != DXBC_STAGE_PS)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "only vertex and pixel shaders are translated");

    ctx->vs = ctx->program.stage == DXBC_STAGE_VS;
    ctx->position_output = -1;
    ctx->result->stage = ctx->vs ? GNM_STAGE_VS : GNM_STAGE_PS;

    bool early_depth = false;

    if (!scan_signatures(ctx) || !scan_program(ctx, &early_depth))
        return false;

    sort_cb_rows(ctx);

    if (!layout_sgprs(ctx) || !layout_vgprs(ctx))
        return false;

    uint32_t capacity = TX_CODE_INITIAL;

    for (uint32_t attempt = 0; attempt < 3; ++attempt)
    {
        ctx->words = (uint32_t*)codx_malloc((size_t)capacity * 4);

        if (!ctx->words)
            return tx_fail(ctx, TRANSLATE_NO_MEMORY, "out of memory");

        reset_emit(ctx, ctx->words, capacity);

        if (!emit_program(ctx))
            return false;

        if (gcn_code_ok(&ctx->code))
            break;

        if (!ctx->code.overflow)
            return tx_fail(ctx, TRANSLATE_LIMIT, "encoder rejected an instruction");

        const uint32_t needed = ctx->code.count + 512;

        codx_free(ctx->words);
        ctx->words = nullptr;
        capacity = needed;
    }

    if (!ctx->words || !gcn_code_ok(&ctx->code))
        return tx_fail(ctx, TRANSLATE_LIMIT, "code does not fit");

    gnm_footer_t footer = {};
    uint32_t masks[TX_TABLE_MASKS_MAX + 1] = {};
    uint32_t mask_count = 0;

    for (uint32_t i = 0; i < ctx->table_count; ++i)
        masks[mask_count++] = ctx->table_masks[i];

    if (ctx->vs && ctx->vs_input_count)
        masks[mask_count++] = vb_chunk_mask(ctx->vs_input_count);

    footer.stage = ctx->result->stage;
    footer.slots = ctx->slots;
    footer.slot_count = ctx->slot_count;
    footer.chunk_masks = masks;
    footer.chunk_mask_count = mask_count;

    const uint32_t program_words = ctx->code.count;
    const uint32_t total = program_words + gnm_footer_words(&footer, program_words);

    if (total > capacity)
    {
        uint32_t* grown = (uint32_t*)codx_realloc(ctx->words, (size_t)total * 4);

        if (!grown)
            return tx_fail(ctx, TRANSLATE_NO_MEMORY, "out of memory");

        ctx->words = grown;
    }

    uint32_t written = 0;

    if (!gnm_finish_code(ctx->words, total, program_words, &footer, &written))
        return tx_fail(ctx, TRANSLATE_LIMIT, "footer");

    ctx->result->code = ctx->words;
    ctx->result->code_size = written * 4;
    ctx->result->program_size = program_words * 4;
    ctx->words = nullptr;
    ctx->result->vgprs = ctx->vgpr_end;
    ctx->result->sgprs = ctx->sgpr_end + 2;
    ctx->result->user_sgprs = ctx->user_sgprs;
    ctx->result->eud_dwords = ctx->eud_dwords;

    ctx->early_depth = !ctx->vs && early_depth && !ctx->uses_discard;
    return ctx->vs ? build_vs(ctx, ctx->result->code_size) : build_ps(ctx, ctx->result->code_size);
}

bool translate_dxbc(const void* data, size_t size, const translate_options_t* options, translate_result_t* out)
{
    if (!out)
        return false;

    memset(out, 0, sizeof(*out));

    translate_options_t defaults;

    if (!options)
    {
        translate_default_options(&defaults);
        options = &defaults;
    }

    tx_context_t* ctx = (tx_context_t*)codx_calloc(1, sizeof(tx_context_t));

    if (!ctx)
    {
        out->status = TRANSLATE_NO_MEMORY;
        return false;
    }

    ctx->options = options;
    ctx->result = out;

    const bool ok = translate(ctx, data, size) && !ctx->failed;

    codx_free(ctx->words);
    dxbc_free_program(&ctx->program);
    codx_free(ctx);

    if (!ok)
    {
        if (out->status == TRANSLATE_OK)
            out->status = TRANSLATE_BAD_INPUT;

        translate_free(out);
        return false;
    }

    out->status = TRANSLATE_OK;
    return true;
}
