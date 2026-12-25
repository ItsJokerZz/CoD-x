#include "SHARED/shader/translate_context.hpp"

#include <string.h>

static constexpr uint32_t SIGN_BIT = 0x80000000u;
static constexpr uint32_t ONE_OVER_TWO_PI = 0x3E22F983u;

static uint16_t vop1(gcn_vop1_t op)
{
    return (uint16_t)(GCN_VOP3_FROM_VOP1 + op);
}

static uint16_t vop2(gcn_vop2_t op)
{
    return (uint16_t)(GCN_VOP3_FROM_VOP2 + op);
}

static tx_value_t constant(uint32_t bits)
{
    return tx_value_t{ gcn_constant(bits), bits };
}

static tx_value_t vreg(uint32_t vgpr)
{
    return tx_value_t{ tx_vgpr_operand(vgpr), 0 };
}

static const dxbc_operand_t* operand(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t index)
{
    static const dxbc_operand_t NONE = { DXBC_OPERAND_NULL, 0, 0, 0, { 0, 1, 2, 3 }, 0, 0, 0, 0, { 0, 0, 0 }, 0, { 0, 0, 0 }, { 0, 0, 0 }, { 0, 0, 0, 0 } };
    const dxbc_operand_t* o = index < ins->operand_count ? dxbc_instruction_operand(&ctx->program, ins, index) : nullptr;

    return o ? o : &NONE;
}

static bool immediate_index(const dxbc_operand_t* o, uint32_t d)
{
    return o->index_repr[d] == 0;
}

static int32_t find_cb_row(tx_context_t* ctx, uint32_t cb, uint32_t row)
{
    int32_t lo = 0;
    int32_t hi = (int32_t)ctx->cb_row_count - 1;
    const uint32_t key = (cb << 16) | row;

    while (lo <= hi)
    {
        const int32_t mid = (lo + hi) / 2;
        const uint32_t at = ((uint32_t)ctx->cb_rows[mid].cb << 16) | ctx->cb_rows[mid].row;

        if (at == key)
            return mid;

        if (at < key)
            lo = mid + 1;
        else
            hi = mid - 1;
    }

    return -1;
}

static constexpr uint32_t OIT_NODES = 9;
static constexpr uint32_t OIT_COUNT_MASK = 0xFFFF;
static constexpr uint32_t OIT_FEATHER_SHIFT = 16;

static tx_resource_t* find_resource(tx_context_t* ctx, uint8_t kind, uint32_t reg)
{
    for (uint32_t i = 0; i < ctx->resource_count; ++i)
        if (ctx->resources[i].kind == kind && ctx->resources[i].reg == reg)
            return &ctx->resources[i];

    return nullptr;
}

static tx_resource_t* find_texture(tx_context_t* ctx, uint32_t reg)
{
    tx_resource_t* r = find_resource(ctx, TX_RES_TEXTURE, reg);

    return r ? r : find_resource(ctx, TX_RES_BUFFER, reg);
}

static bool tx_cb_dword(tx_context_t* ctx, uint32_t cb, uint32_t dword, uint32_t* out)
{
    if (cb < TRANSLATE_CBUFFERS_MAX && ctx->options->cb_remap[cb])
    {
        if (dword >= ctx->options->cb_remap_count[cb] || ctx->options->cb_remap[cb][dword] == TRANSLATE_CB_ZERO)
            return false;

        *out = ctx->options->cb_remap[cb][dword];
        return true;
    }

    *out = dword;
    return true;
}

static constexpr uint32_t ICB_ROWS_MAX = 1024;

static tx_value_t int_value(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t c);

static tx_value_t icb_value(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t sel)
{
    const uint32_t rows = ctx->icb_dwords / 4;

    if (!ctx->icb || !rows || o->dimension != 1)
    {
        tx_fail(ctx, TRANSLATE_BAD_INPUT, "immediate constant buffer read without a declaration");
        return constant(0);
    }

    const uint32_t base = (uint32_t)o->index[0];

    if (o->relative[0] == DXBC_INDEX_NONE)
        return constant(base < rows ? ctx->icb[4 * base + sel] : 0u);

    if (rows > ICB_ROWS_MAX || o->relative[0] >= ctx->program.relative_count)
    {
        tx_fail(ctx, TRANSLATE_LIMIT, "immediate constant buffer too large for a select chain");
        return constant(0);
    }

    const tx_value_t index = tx_in_vgpr(ctx, int_value(ctx, &ctx->program.relatives[o->relative[0]], 0));
    const uint32_t t = tx_scratch_v(ctx, 1, 1);

    tx_mov_v(ctx, t, constant(ctx->icb[sel]));

    for (uint32_t r = 1; r < rows; ++r)
    {
        tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_EQ, constant(r - base), index, 0, 0);
        tx_select(ctx, t, vreg(t), constant(ctx->icb[4 * r + sel]));
    }

    return vreg(t);
}

static tx_value_t cb_dynamic(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t sel)
{
    const uint32_t cb = (uint32_t)o->index[0];
    const tx_resource_t* res = find_resource(ctx, TX_RES_CBUFFER, cb);

    if (!res || o->relative[1] >= ctx->program.relative_count || o->index[1] > 0xFFFF)
    {
        tx_fail(ctx, TRANSLATE_BAD_INPUT, "dynamically indexed constant buffer read missed by the scan");
        return constant(0);
    }

    if (cb < TRANSLATE_CBUFFERS_MAX && ctx->options->cb_remap[cb])
    {
        tx_fail(ctx, TRANSLATE_UNSUPPORTED, "dynamically indexed constant buffer with a remap");
        return constant(0);
    }

    const tx_value_t index = int_value(ctx, &ctx->program.relatives[o->relative[1]], 0);
    const uint32_t address = tx_scratch_v(ctx, 1, 1);
    const tx_value_t shift[2] = { constant(4), index };
    const uint32_t bytes = 16 * (uint32_t)o->index[1] + 4 * sel;
    gcn_buffer_t args = {};

    tx_valu(ctx, vop2(GCN_V_LSHLREV_B32), address, shift, 2, 0, 0, false);
    args.vaddr = (uint8_t)address;
    args.offen = true;
    args.soffset = GCN_ZERO;

    if (bytes < 4096)
    {
        args.offset = (uint16_t)bytes;
    }
    else
    {
        const uint32_t s = tx_scratch_s(ctx);

        tx_def_s(ctx, s, 1);
        gcn_sop1(&ctx->code, GCN_S_MOV_B32, (uint8_t)s, GCN_LITERAL, bytes);
        args.soffset = gcn_s(s);
    }

    const uint32_t v = tx_scratch_v(ctx, 1, 1);

    args.vdata = (uint8_t)v;
    args.srsrc = tx_resident(ctx, res);
    tx_use(ctx, tx_vgpr_operand(address));
    tx_use_range(ctx, gcn_s(args.srsrc), 4);
    tx_use(ctx, args.soffset);
    tx_def_v(ctx, v, 1);
    gcn_mubuf(&ctx->code, GCN_BUFFER_LOAD_DWORD, &args);
    tx_vm_load(ctx, v, 1);
    return vreg(v);
}

static tx_value_t indexable_entry(const tx_context_t* ctx, uint32_t x, uint32_t entry, uint32_t c)
{
    const int32_t var = tx_indexable_var(ctx, x, entry, c);

    if (var < 0 || ctx->var_vgpr[var] == TX_NONE)
        return constant(0);

    return vreg(ctx->temp_vgpr + ctx->var_vgpr[var]);
}

static tx_value_t indexable_index(tx_context_t* ctx, const dxbc_operand_t* o)
{
    if (o->relative[1] >= ctx->program.relative_count)
    {
        tx_fail(ctx, TRANSLATE_BAD_INPUT, "dynamically indexed register without an index");
        return constant(0);
    }

    return tx_in_vgpr(ctx, int_value(ctx, &ctx->program.relatives[o->relative[1]], 0));
}

static tx_value_t indexable_read(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t sel)
{
    const uint32_t x = (uint32_t)o->index[0];
    const uint32_t size = ctx->indexable_size[x];
    const uint32_t base = (uint32_t)o->index[1];

    if (!size)
    {
        tx_fail(ctx, TRANSLATE_BAD_INPUT, "indexable register out of range");
        return constant(0);
    }

    const tx_value_t index = indexable_index(ctx, o);
    const uint32_t t = tx_scratch_v(ctx, 1, 1);

    tx_mov_v(ctx, t, indexable_entry(ctx, x, 0, sel));

    for (uint32_t e = 1; e < size; ++e)
    {
        tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_EQ, constant(e - base), index, 0, 0);
        tx_select(ctx, t, vreg(t), indexable_entry(ctx, x, e, sel));
    }

    return vreg(t);
}

static tx_value_t component(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t c)
{
    const uint32_t sel = o->swizzle[c & 3] & 3;

    switch (o->type)
    {
    case DXBC_OPERAND_TEMP:
    case DXBC_OPERAND_INDEXABLE_TEMP:
    {
        if (tx_indexable_dynamic(o))
            return indexable_read(ctx, o, sel);

        const int32_t var = tx_temp_var(ctx, o, sel);

        if (var < 0 || ctx->var_vgpr[var] == TX_NONE)
            break;

        return vreg(ctx->temp_vgpr + ctx->var_vgpr[var]);
    }
    case DXBC_OPERAND_INPUT:
    {
        if (o->dimension != 1 || !immediate_index(o, 0) || o->index[0] >= TX_REGS_MAX)
            break;

        const uint16_t v = ctx->input_regs[o->index[0]].vgpr[sel];

        if (v == TX_NONE)
        {
            tx_fail(ctx, TRANSLATE_BAD_INPUT, "reads an undeclared input component");
            return constant(0);
        }

        return vreg(v);
    }
    case DXBC_OPERAND_IMMEDIATE32:
        return constant(o->components == 1 ? o->values[0] : o->values[sel]);
    case DXBC_OPERAND_IMMEDIATE_CONSTANT_BUFFER:
        return icb_value(ctx, o, sel);
    case DXBC_OPERAND_CONSTANT_BUFFER:
    {
        if (o->dimension != 2 || !immediate_index(o, 0))
        {
            tx_fail(ctx, TRANSLATE_UNSUPPORTED, "constant buffer operand");
            return constant(0);
        }

        if (!immediate_index(o, 1))
            return cb_dynamic(ctx, o, sel);

        const uint32_t cb = (uint32_t)o->index[0];
        uint32_t dword = 0;

        if (ctx->oit_entries && cb == ctx->oit_entries_cb && 4 * (uint32_t)o->index[1] + sel == ctx->oit_entries_dword)
            return constant(OIT_NODES);

        if (!tx_cb_dword(ctx, cb, 4 * (uint32_t)o->index[1] + sel, &dword))
            return constant(0);

        const tx_resource_t* res = find_resource(ctx, TX_RES_CBUFFER, cb);
        const int32_t row = find_cb_row(ctx, cb, dword / 4);

        if (!res || row < 0)
        {
            tx_fail(ctx, TRANSLATE_BAD_INPUT, "constant buffer read missed by the scan");
            return constant(0);
        }

        if (ctx->cb_rows[row].sgpr != TX_NO_SGPR)
            return tx_value_t{ gcn_s(ctx->cb_rows[row].sgpr + (dword & 3)), 0 };

        const uint32_t s = tx_scratch_s(ctx);

        tx_s_buffer_load(ctx, GCN_S_BUFFER_LOAD_DWORD, s, tx_resident(ctx, res), dword, 1);
        ctx->result->cb_uncached_reads++;
        return tx_value_t{ gcn_s(s), 0 };
    }
    default:
        break;
    }

    tx_fail(ctx, TRANSLATE_UNSUPPORTED, "source operand type", dxbc_operand_prefix(o->type));
    return constant(0);
}

static uint8_t neg_of(const dxbc_operand_t* o)
{
    return (o->modifier & DXBC_MODIFIER_NEG) ? 1 : 0;
}

static uint8_t abs_of(const dxbc_operand_t* o)
{
    return (o->modifier & DXBC_MODIFIER_ABS) ? 1 : 0;
}

static tx_value_t float_bits(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t c)
{
    tx_value_t v = component(ctx, o, c);

    if (!o->modifier)
        return v;

    if (o->type == DXBC_OPERAND_IMMEDIATE32)
    {
        uint32_t bits = v.literal;

        if (o->modifier & DXBC_MODIFIER_ABS)
            bits &= ~SIGN_BIT;

        if (o->modifier & DXBC_MODIFIER_NEG)
            bits ^= SIGN_BIT;

        return constant(bits);
    }

    const uint32_t t = tx_scratch_v(ctx, 1, 1);
    const tx_value_t args[2] = { constant(o->modifier == DXBC_MODIFIER_ABS ? ~SIGN_BIT : SIGN_BIT), v };
    const gcn_vop2_t op = o->modifier == DXBC_MODIFIER_NEG ? GCN_V_XOR_B32 : (o->modifier == DXBC_MODIFIER_ABS ? GCN_V_AND_B32 : GCN_V_OR_B32);

    tx_valu(ctx, vop2(op), t, args, 2, 0, 0, false);
    return vreg(t);
}

static tx_value_t int_value(tx_context_t* ctx, const dxbc_operand_t* o, uint32_t c)
{
    tx_value_t v = component(ctx, o, c);

    if (o->modifier & DXBC_MODIFIER_ABS)
    {
        tx_fail(ctx, TRANSLATE_UNSUPPORTED, "abs modifier on an integer source");
        return v;
    }

    if (!(o->modifier & DXBC_MODIFIER_NEG))
        return v;

    if (o->type == DXBC_OPERAND_IMMEDIATE32)
        return constant(0u - (o->components == 1 ? o->values[0] : o->values[o->swizzle[c & 3] & 3]));

    const uint32_t t = tx_scratch_v(ctx, 1, 1);
    const tx_value_t args[2] = { constant(0), v };

    tx_valu(ctx, vop2(GCN_V_SUB_I32), t, args, 2, 0, 0, false);
    return vreg(t);
}

static bool dest_vgpr(tx_context_t* ctx, const dxbc_operand_t* d, uint32_t c, uint32_t* out)
{
    const int32_t var = tx_temp_var(ctx, d, c);

    if (var >= 0 && ctx->var_vgpr[var] != TX_NONE)
    {
        *out = ctx->temp_vgpr + ctx->var_vgpr[var];
        return true;
    }

    if (d->type == DXBC_OPERAND_OUTPUT && d->dimension == 1 && immediate_index(d, 0) && d->index[0] < TX_REGS_MAX &&
        ctx->output_regs[d->index[0]].declared)
    {
        *out = ctx->output_regs[d->index[0]].vgpr + c;
        return true;
    }

    return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "destination operand type", dxbc_operand_prefix(d->type));
}

static uint8_t dest_mask(const dxbc_operand_t* d)
{
    if (d->type == DXBC_OPERAND_NULL)
        return 0;

    return d->components == 1 ? 1 : d->mask;
}

static bool same_register(const dxbc_operand_t* a, const dxbc_operand_t* b)
{
    if (a->type != b->type || a->dimension != b->dimension || a->index[0] != b->index[0])
        return false;

    return a->dimension == 1 || (a->dimension == 2 && a->index[1] == b->index[1]);
}

static bool component_hazard(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t first, uint32_t last)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const uint8_t mask = dest_mask(d);

    if (d->type != DXBC_OPERAND_TEMP && d->type != DXBC_OPERAND_INDEXABLE_TEMP)
        return false;

    for (uint32_t s = first; s <= last && s < ins->operand_count; ++s)
    {
        const dxbc_operand_t* o = operand(ctx, ins, s);

        if (!same_register(d, o))
            continue;

        uint8_t written = 0;

        for (uint32_t c = 0; c < 4; ++c)
        {
            if (!(mask & (1u << c)))
                continue;

            if (written & (1u << (o->swizzle[c] & 3)))
                return true;

            written |= (uint8_t)(1u << c);
        }
    }

    return false;
}

static void clamp_in_place(tx_context_t* ctx, uint32_t v)
{
    const tx_value_t args[2] = { vreg(v), vreg(v) };

    tx_valu(ctx, vop2(GCN_V_MAX_F32), v, args, 2, 0, 0, true);
}

enum op_kind_t : uint8_t
{
    KIND_FLOAT,
    KIND_INT,
    KIND_BITS
};

struct alu_t
{
    uint16_t op3;
    uint8_t  sources;
    uint8_t  kind;
    bool     swap;
};

static bool alu_info(uint32_t opcode, alu_t* out)
{
    switch (opcode)
    {
    case DXBC_OP_ADD:
        *out = { vop2(GCN_V_ADD_F32), 2, KIND_FLOAT, false };
        return true;
    case DXBC_OP_MUL:
        *out = { vop2(GCN_V_MUL_F32), 2, KIND_FLOAT, false };
        return true;
    case DXBC_OP_MIN:
        *out = { vop2(GCN_V_MIN_F32), 2, KIND_FLOAT, false };
        return true;
    case DXBC_OP_MAX:
        *out = { vop2(GCN_V_MAX_F32), 2, KIND_FLOAT, false };
        return true;
    case DXBC_OP_MAD:
        *out = { GCN_V_MAD_F32, 3, KIND_FLOAT, false };
        return true;
    case DXBC_OP_EXP:
        *out = { vop1(GCN_V_EXP_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_LOG:
        *out = { vop1(GCN_V_LOG_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_RSQ:
        *out = { vop1(GCN_V_RSQ_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_SQRT:
        *out = { vop1(GCN_V_SQRT_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_RCP:
        *out = { vop1(GCN_V_RCP_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_FRC:
        *out = { vop1(GCN_V_FRACT_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_ROUND_NI:
        *out = { vop1(GCN_V_FLOOR_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_ROUND_PI:
        *out = { vop1(GCN_V_CEIL_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_ROUND_Z:
        *out = { vop1(GCN_V_TRUNC_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_ROUND_NE:
        *out = { vop1(GCN_V_RNDNE_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_FTOI:
        *out = { vop1(GCN_V_CVT_I32_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_FTOU:
        *out = { vop1(GCN_V_CVT_U32_F32), 1, KIND_FLOAT, false };
        return true;
    case DXBC_OP_ITOF:
        *out = { vop1(GCN_V_CVT_F32_I32), 1, KIND_INT, false };
        return true;
    case DXBC_OP_UTOF:
        *out = { vop1(GCN_V_CVT_F32_U32), 1, KIND_INT, false };
        return true;
    case DXBC_OP_IADD:
        *out = { vop2(GCN_V_ADD_I32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_AND:
        *out = { vop2(GCN_V_AND_B32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_OR:
        *out = { vop2(GCN_V_OR_B32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_XOR:
        *out = { vop2(GCN_V_XOR_B32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_NOT:
        *out = { vop1(GCN_V_NOT_B32), 1, KIND_INT, false };
        return true;
    case DXBC_OP_ISHL:
        *out = { vop2(GCN_V_LSHLREV_B32), 2, KIND_INT, true };
        return true;
    case DXBC_OP_ISHR:
        *out = { vop2(GCN_V_ASHRREV_I32), 2, KIND_INT, true };
        return true;
    case DXBC_OP_USHR:
        *out = { vop2(GCN_V_LSHRREV_B32), 2, KIND_INT, true };
        return true;
    case DXBC_OP_IMAX:
        *out = { vop2(GCN_V_MAX_I32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_IMIN:
        *out = { vop2(GCN_V_MIN_I32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_UMAX:
        *out = { vop2(GCN_V_MAX_U32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_UMIN:
        *out = { vop2(GCN_V_MIN_U32), 2, KIND_INT, false };
        return true;
    case DXBC_OP_INEG:
        *out = { vop2(GCN_V_SUB_I32), 1, KIND_INT, false };
        return true;
    case DXBC_OP_FIRSTBIT_LO:
        *out = { vop1(GCN_V_FFBL_B32), 1, KIND_INT, false };
        return true;
    case DXBC_OP_F16TOF32:
        *out = { vop1(GCN_V_CVT_F32_F16), 1, KIND_INT, false };
        return true;
    default:
        return false;
    }
}

struct compare_t
{
    uint8_t type;
    uint8_t condition;
    bool    is_float;
};

static bool compare_info(uint32_t opcode, compare_t* out)
{
    switch (opcode)
    {
    case DXBC_OP_EQ:
        *out = { GCN_CMP_F32, GCN_FCMP_EQ, true };
        return true;
    case DXBC_OP_NE:
        *out = { GCN_CMP_F32, GCN_FCMP_NEQ, true };
        return true;
    case DXBC_OP_LT:
        *out = { GCN_CMP_F32, GCN_FCMP_LT, true };
        return true;
    case DXBC_OP_GE:
        *out = { GCN_CMP_F32, GCN_FCMP_GE, true };
        return true;
    case DXBC_OP_IEQ:
        *out = { GCN_CMP_U32, GCN_ICMP_EQ, false };
        return true;
    case DXBC_OP_INE:
        *out = { GCN_CMP_U32, GCN_ICMP_NE, false };
        return true;
    case DXBC_OP_ILT:
        *out = { GCN_CMP_I32, GCN_ICMP_LT, false };
        return true;
    case DXBC_OP_IGE:
        *out = { GCN_CMP_I32, GCN_ICMP_GE, false };
        return true;
    case DXBC_OP_ULT:
        *out = { GCN_CMP_U32, GCN_ICMP_LT, false };
        return true;
    case DXBC_OP_UGE:
        *out = { GCN_CMP_U32, GCN_ICMP_GE, false };
        return true;
    default:
        return false;
    }
}

struct pending_t
{
    uint32_t count;
    uint32_t dst[8];
    uint32_t src[8];
};

static uint32_t target_for(tx_context_t* ctx, bool hazard, uint32_t dst, pending_t* pending)
{
    if (!hazard)
        return dst;

    const uint32_t t = tx_scratch_v(ctx, 1, 1);

    pending->dst[pending->count] = dst;
    pending->src[pending->count] = t;
    pending->count++;
    return t;
}

static void flush(tx_context_t* ctx, const pending_t* pending)
{
    for (uint32_t i = 0; i < pending->count; ++i)
        tx_mov_v(ctx, pending->dst[i], vreg(pending->src[i]));
}

static bool lower_alu(tx_context_t* ctx, const dxbc_instruction_t* ins, const alu_t* alu)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const uint8_t mask = dest_mask(d);
    const bool hazard = component_hazard(ctx, ins, 1, alu->sources);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;
        tx_value_t src[3] = {};
        uint8_t neg = 0;
        uint8_t abs = 0;

        for (uint32_t s = 0; s < alu->sources; ++s)
        {
            const dxbc_operand_t* o = operand(ctx, ins, 1 + s);

            if (alu->kind == KIND_FLOAT)
            {
                src[s] = component(ctx, o, c);
                neg |= (uint8_t)(neg_of(o) << s);
                abs |= (uint8_t)(abs_of(o) << s);
            }
            else
            {
                src[s] = int_value(ctx, o, c);
            }
        }

        if (ins->opcode == DXBC_OP_INEG)
        {
            src[1] = src[0];
            src[0] = constant(0);
        }

        if (alu->swap)
        {
            const tx_value_t x = src[0];

            src[0] = src[1];
            src[1] = x;
        }

        const uint32_t count = ins->opcode == DXBC_OP_INEG ? 2u : alu->sources;
        const bool clamp = ins->saturate && alu->kind == KIND_FLOAT && alu->op3 != vop1(GCN_V_CVT_I32_F32) && alu->op3 != vop1(GCN_V_CVT_U32_F32);

        tx_valu(ctx, alu->op3, t, src, count, neg, abs, clamp);

        if (ins->saturate && !clamp)
            clamp_in_place(ctx, t);

        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_bitfield(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const uint8_t mask = dest_mask(d);
    const uint32_t sources = ins->opcode == DXBC_OP_BFI ? 4u : (ins->opcode == DXBC_OP_BFREV ? 1u : 3u);
    const bool hazard = component_hazard(ctx, ins, 1, sources);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;
        tx_value_t src[4] = {};

        for (uint32_t s = 0; s < sources; ++s)
            src[s] = int_value(ctx, operand(ctx, ins, 1 + s), c);

        if (ins->opcode == DXBC_OP_BFREV)
        {
            tx_valu(ctx, vop1(GCN_V_BFREV_B32), t, src, 1, 0, 0, false);
        }
        else if (ins->opcode == DXBC_OP_BFI)
        {
            const uint32_t bits = tx_scratch_v(ctx, 1, 1);
            const uint32_t shifted = tx_scratch_v(ctx, 1, 1);
            const tx_value_t bfm[2] = { src[0], src[1] };
            const tx_value_t shift[2] = { src[1], src[2] };

            tx_valu(ctx, vop2(GCN_V_BFM_B32), bits, bfm, 2, 0, 0, false);
            tx_valu(ctx, vop2(GCN_V_LSHLREV_B32), shifted, shift, 2, 0, 0, false);

            const tx_value_t bfi[3] = { vreg(bits), vreg(shifted), src[3] };

            tx_valu(ctx, GCN_V_BFI_B32, t, bfi, 3, 0, 0, false);
        }
        else
        {
            const tx_value_t bfe[3] = { src[2], src[1], src[0] };

            tx_valu(ctx, ins->opcode == DXBC_OP_IBFE ? GCN_V_BFE_I32 : GCN_V_BFE_U32, t, bfe, 3, 0, 0, false);
        }

        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_mov_indexed(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* s = operand(ctx, ins, 1);
    const uint8_t mask = dest_mask(d);
    const uint32_t x = (uint32_t)d->index[0];
    const uint32_t size = ctx->indexable_size[x];
    const uint32_t base = (uint32_t)d->index[1];
    const uint32_t mark = ctx->scratch_next;
    uint32_t values[4] = {};

    if (!size)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "indexable register out of range");

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        values[c] = tx_scratch_v(ctx, 1, 1);

        if (ins->saturate)
        {
            const tx_value_t v = component(ctx, s, c);
            const tx_value_t args[2] = { v, v };

            tx_valu(ctx, vop2(GCN_V_MAX_F32), values[c], args, 2, (uint8_t)(neg_of(s) * 3), (uint8_t)(abs_of(s) * 3), true);
        }
        else
        {
            tx_mov_v(ctx, values[c], float_bits(ctx, s, c));
        }
    }

    const tx_value_t index = indexable_index(ctx, d);

    for (uint32_t e = 0; e < size && !ctx->failed; ++e)
    {
        tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_EQ, constant(e - base), index, 0, 0);

        for (uint32_t c = 0; c < 4; ++c)
        {
            if (!(mask & (1u << c)))
                continue;

            const int32_t var = tx_indexable_var(ctx, x, e, c);

            if (var < 0 || ctx->var_vgpr[var] == TX_NONE)
                continue;

            const uint32_t dst = ctx->temp_vgpr + ctx->var_vgpr[var];

            tx_select(ctx, dst, vreg(dst), vreg(values[c]));
        }
    }

    ctx->scratch_sgpr_next = 0;
    ctx->scratch_next = mark;
    return !ctx->failed;
}

static bool lower_mov(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* s = operand(ctx, ins, 1);
    const uint8_t mask = dest_mask(d);

    if (tx_indexable_dynamic(d))
        return lower_mov_indexed(ctx, ins);
    const bool hazard = component_hazard(ctx, ins, 1, 1);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;

        if (ins->saturate)
        {
            const tx_value_t v = component(ctx, s, c);
            const tx_value_t args[2] = { v, v };

            tx_valu(ctx, vop2(GCN_V_MAX_F32), t, args, 2, (uint8_t)(neg_of(s) * 3), (uint8_t)(abs_of(s) * 3), true);
        }
        else
        {
            const tx_value_t v = float_bits(ctx, s, c);

            if (v.operand != tx_vgpr_operand(t))
                tx_mov_v(ctx, t, v);
        }

        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool chroma_select(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t* c0, uint32_t* c1)
{
    if (ins->operand_count != 4)
        return false;

    const dxbc_operand_t* a = operand(ctx, ins, 2);
    const dxbc_operand_t* b = operand(ctx, ins, 3);
    const uint8_t mask = dest_mask(operand(ctx, ins, 0));
    uint32_t picked[2] = {};
    uint32_t n = 0;

    for (uint32_t c = 0; c < 4; ++c)
        if (mask & (1u << c))
        {
            if (n == 2)
                return false;

            picked[n++] = c;
        }

    if (n != 2 || a->type != DXBC_OPERAND_TEMP || b->type != DXBC_OPERAND_TEMP || !same_register(a, b) || a->modifier || b->modifier)
        return false;

    const uint32_t a0 = a->swizzle[picked[0]] & 3;
    const uint32_t a1 = a->swizzle[picked[1]] & 3;
    const uint32_t b0 = b->swizzle[picked[0]] & 3;
    const uint32_t b1 = b->swizzle[picked[1]] & 3;

    if (a0 != b0 || a1 == b1 || a0 == a1 || b0 == b1)
        return false;

    *c0 = picked[0];
    *c1 = picked[1];
    return true;
}

static void capture_chroma(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    uint32_t c0 = 0;
    uint32_t c1 = 0;

    if (!ctx->gb_active || !chroma_select(ctx, ins, &c0, &c1))
        return;

    const dxbc_operand_t* a = operand(ctx, ins, 2);
    const dxbc_operand_t* b = operand(ctx, ins, 3);

    tx_mov_v(ctx, ctx->gb_vgpr, component(ctx, a, c0));
    tx_mov_v(ctx, ctx->gb_vgpr + 1, component(ctx, a, c1));
    tx_mov_v(ctx, ctx->gb_vgpr + 2, component(ctx, b, c1));
    tx_mov_v(ctx, ctx->gb_vgpr + 3, constant(0x3F800000u));
}

static bool lower_movc(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const uint8_t mask = dest_mask(d);
    const bool hazard = component_hazard(ctx, ins, 1, 3);
    pending_t pending = {};

    capture_chroma(ctx, ins);

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;
        const tx_value_t cond = component(ctx, operand(ctx, ins, 1), c);
        const tx_value_t yes = float_bits(ctx, operand(ctx, ins, 2), c);
        const tx_value_t no = float_bits(ctx, operand(ctx, ins, 3), c);

        tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_NE, constant(0), cond, 0, 0);
        tx_select(ctx, t, no, yes);

        if (ins->saturate)
            clamp_in_place(ctx, t);

        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_compare(tx_context_t* ctx, const dxbc_instruction_t* ins, const compare_t* cmp)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* b = operand(ctx, ins, 2);
    const uint8_t mask = dest_mask(d);
    const bool hazard = component_hazard(ctx, ins, 1, 2);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;

        if (cmp->is_float)
            tx_vcmp(ctx, cmp->type, cmp->condition, component(ctx, a, c), component(ctx, b, c), (uint8_t)(neg_of(a) | (neg_of(b) << 1)),
                    (uint8_t)(abs_of(a) | (abs_of(b) << 1)));
        else
            tx_vcmp(ctx, cmp->type, cmp->condition, int_value(ctx, a, c), int_value(ctx, b, c), 0, 0);

        tx_select(ctx, t, constant(0), constant(0xFFFFFFFFu));
        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_dot(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t n)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* b = operand(ctx, ins, 2);
    const uint8_t mask = dest_mask(d);
    const uint8_t neg = (uint8_t)(neg_of(a) | (neg_of(b) << 1));
    const uint8_t abs = (uint8_t)(abs_of(a) | (abs_of(b) << 1));

    if (!mask)
        return true;

    uint32_t first = 0;

    while (!(mask & (1u << first)))
        first++;

    uint32_t target = 0;

    if (!dest_vgpr(ctx, d, first, &target))
        return false;

    const uint32_t acc = tx_scratch_v(ctx, 1, 1);
    const uint32_t mark = ctx->scratch_next;
    tx_value_t src[3] = { component(ctx, a, 0), component(ctx, b, 0), {} };

    tx_valu(ctx, vop2(GCN_V_MUL_F32), n == 1 ? target : acc, src, 2, neg, abs, ins->saturate && n == 1);
    ctx->scratch_sgpr_next = 0;
    ctx->scratch_next = mark;

    for (uint32_t i = 1; i < n && !ctx->failed; ++i)
    {
        src[0] = component(ctx, a, i);
        src[1] = component(ctx, b, i);
        src[2] = vreg(acc);
        tx_valu(ctx, GCN_V_MAD_F32, i + 1 == n ? target : acc, src, 3, neg, abs, ins->saturate && i + 1 == n);
        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    for (uint32_t c = first + 1; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        tx_mov_v(ctx, dst, vreg(target));
    }

    return !ctx->failed;
}

static bool lower_div(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* b = operand(ctx, ins, 2);
    const uint8_t mask = dest_mask(d);
    const bool hazard = component_hazard(ctx, ins, 1, 2);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;
        const uint32_t r = tx_scratch_v(ctx, 1, 1);
        tx_value_t src[2] = { component(ctx, b, c), {} };

        tx_valu(ctx, vop1(GCN_V_RCP_F32), r, src, 1, neg_of(b), abs_of(b), false);
        src[0] = component(ctx, a, c);
        src[1] = vreg(r);
        tx_valu(ctx, vop2(GCN_V_MUL_F32), t, src, 2, neg_of(a), abs_of(a), ins->saturate != 0);
        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_sincos(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* ds = operand(ctx, ins, 0);
    const dxbc_operand_t* dc = operand(ctx, ins, 1);
    const dxbc_operand_t* x = operand(ctx, ins, 2);
    const uint8_t sin_mask = dest_mask(ds);
    const uint8_t cos_mask = dest_mask(dc);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!((sin_mask | cos_mask) & (1u << c)))
            continue;

        const uint32_t t = tx_scratch_v(ctx, 1, 1);
        tx_value_t src[2] = { constant(ONE_OVER_TWO_PI), component(ctx, x, c) };

        tx_valu(ctx, vop2(GCN_V_MUL_F32), t, src, 2, (uint8_t)(neg_of(x) << 1), (uint8_t)(abs_of(x) << 1), false);
        ctx->scratch_sgpr_next = 0;

        const dxbc_operand_t* dests[2] = { ds, dc };
        const gcn_vop1_t ops[2] = { GCN_V_SIN_F32, GCN_V_COS_F32 };

        for (uint32_t k = 0; k < 2; ++k)
        {
            if (!(dest_mask(dests[k]) & (1u << c)))
                continue;

            uint32_t dst = 0;

            if (!dest_vgpr(ctx, dests[k], c, &dst))
                return false;

            const uint32_t r = tx_scratch_v(ctx, 1, 1);
            const tx_value_t arg = vreg(t);

            tx_valu(ctx, vop1(ops[k]), r, &arg, 1, 0, 0, ins->saturate != 0);
            pending.dst[pending.count] = dst;
            pending.src[pending.count] = r;
            pending.count++;
        }
    }

    for (uint32_t i = 0; i < pending.count; ++i)
        tx_mov_v(ctx, pending.dst[i], vreg(pending.src[i]));

    return !ctx->failed;
}

static void condition_to_vcc(tx_context_t* ctx, const dxbc_instruction_t* ins, const dxbc_operand_t* o)
{
    const tx_value_t v = component(ctx, o, 0);

    tx_vcmp(ctx, GCN_CMP_U32, ins->test_nonzero ? GCN_ICMP_NE : GCN_ICMP_EQ, constant(0), v, 0, 0);
}

static int32_t innermost_breakable(const tx_context_t* ctx)
{
    for (int32_t i = (int32_t)ctx->depth - 1; i >= 0; --i)
        if (ctx->flow[i].kind != TX_FLOW_IF)
            return i;

    return -1;
}

static tx_flow_t* push_flow(tx_context_t* ctx, uint8_t kind)
{
    if (ctx->depth >= TX_DEPTH_MAX || ctx->depth >= ctx->max_depth)
    {
        tx_fail(ctx, TRANSLATE_LIMIT, "control flow nesting too deep");
        return nullptr;
    }

    const int32_t outer = innermost_breakable(ctx);
    tx_flow_t* flow = &ctx->flow[ctx->depth];

    memset(flow, 0, sizeof(*flow));
    flow->kind = kind;
    flow->save = ctx->flow_sgpr[ctx->depth];
    flow->active = (uint8_t)(flow->save + 2);
    flow->temp = (uint8_t)(flow->save + 4);
    flow->outer = (int8_t)outer;
    flow->selector = ctx->flow_vgpr[ctx->depth];
    flow->start = ctx->current_instruction;
    ctx->depth++;
    return flow;
}

static tx_flow_t* top_flow(tx_context_t* ctx, uint8_t kind, const char* message)
{
    if (!ctx->depth || ctx->flow[ctx->depth - 1].kind != kind)
    {
        tx_fail(ctx, TRANSLATE_BAD_INPUT, message);
        return nullptr;
    }

    return &ctx->flow[ctx->depth - 1];
}

static bool lower_if(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    condition_to_vcc(ctx, ins, operand(ctx, ins, 0));

    tx_flow_t* flow = push_flow(ctx, TX_FLOW_IF);

    if (!flow)
        return false;

    tx_def_s(ctx, flow->save, 2);
    gcn_sop1(&ctx->code, GCN_S_AND_SAVEEXEC_B64, flow->save, GCN_VCC_LO);
    flow->branch = gcn_branch(&ctx->code, GCN_S_CBRANCH_EXECZ);
    return true;
}

static bool patch(tx_context_t* ctx, uint32_t branch, uint32_t target)
{
    if (ctx->code.overflow)
        return true;

    if (!gcn_patch_branch(&ctx->code, branch, target))
        return tx_fail(ctx, TRANSLATE_LIMIT, "branch out of range");

    return true;
}

static bool lower_else(tx_context_t* ctx)
{
    tx_flow_t* flow = top_flow(ctx, TX_FLOW_IF, "else without if");

    if (!flow)
        return false;

    if (flow->has_else)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "else without if");

    if (!patch(ctx, flow->branch, ctx->code.count))
        return false;

    tx_join(ctx);
    gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, GCN_EXEC_LO, flow->save, GCN_EXEC_LO);

    if (flow->outer >= 0)
        gcn_sop2(&ctx->code, GCN_S_AND_B64, GCN_EXEC_LO, GCN_EXEC_LO, ctx->flow[flow->outer].active);

    flow->branch = gcn_branch(&ctx->code, GCN_S_CBRANCH_EXECZ);
    flow->has_else = true;
    return true;
}

static bool lower_endif(tx_context_t* ctx)
{
    tx_flow_t* flow = top_flow(ctx, TX_FLOW_IF, "endif without if");

    if (!flow)
        return false;

    ctx->depth--;

    if (!patch(ctx, flow->branch, ctx->code.count))
        return false;

    tx_join(ctx);

    if (flow->outer >= 0)
        gcn_sop2(&ctx->code, GCN_S_AND_B64, GCN_EXEC_LO, flow->save, ctx->flow[flow->outer].active);
    else
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, flow->save);

    return true;
}

static bool lower_loop(tx_context_t* ctx)
{
    tx_flow_t* flow = push_flow(ctx, TX_FLOW_LOOP);

    if (!flow)
        return false;

    flow->continues = ctx->flow_size[ctx->depth - 1] >= 6;
    tx_def_s(ctx, flow->save, flow->continues ? 6 : 4);
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, flow->save, GCN_EXEC_LO);
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, flow->active, GCN_EXEC_LO);

    if (flow->continues)
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, flow->temp, GCN_ZERO);

    flow->top = ctx->code.count;
    return true;
}

static bool lower_endloop(tx_context_t* ctx)
{
    tx_flow_t* flow = top_flow(ctx, TX_FLOW_LOOP, "endloop without loop");

    if (!flow)
        return false;

    ctx->depth--;
    tx_wait_all(ctx);

    if (flow->continues)
    {
        gcn_sop2(&ctx->code, GCN_S_OR_B64, flow->active, flow->active, flow->temp);
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, flow->active);
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, flow->temp, GCN_ZERO);
    }

    const uint32_t back = gcn_branch(&ctx->code, GCN_S_CBRANCH_EXECNZ);

    if (!patch(ctx, back, flow->top))
        return false;

    gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, flow->save);
    tx_join(ctx);
    return true;
}

static bool lower_break(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const int32_t target = innermost_breakable(ctx);

    if (target < 0)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "break outside a loop or switch");

    const tx_flow_t* flow = &ctx->flow[target];

    if (ins->opcode == DXBC_OP_BREAKC)
    {
        condition_to_vcc(ctx, ins, operand(ctx, ins, 0));
        gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, GCN_EXEC_LO, GCN_EXEC_LO, GCN_VCC_LO);
        gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, flow->active, flow->active, GCN_VCC_LO);
        return true;
    }

    gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, flow->active, flow->active, GCN_EXEC_LO);
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, GCN_ZERO);
    return true;
}

static bool lower_continue(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    int32_t loop = -1;

    for (int32_t i = (int32_t)ctx->depth - 1; i >= 0 && loop < 0; --i)
        if (ctx->flow[i].kind == TX_FLOW_LOOP)
            loop = i;

    if (loop < 0)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "continue outside a loop");

    const bool conditional = ins->opcode == DXBC_OP_CONTINUEC;
    const uint8_t lanes = conditional ? GCN_VCC_LO : GCN_EXEC_LO;

    if (conditional)
        condition_to_vcc(ctx, ins, operand(ctx, ins, 0));

    for (int32_t i = loop + 1; i < (int32_t)ctx->depth; ++i)
    {
        const tx_flow_t* inner = &ctx->flow[i];

        gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, inner->save, inner->save, lanes);

        if (inner->kind != TX_FLOW_IF)
            gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, inner->active, inner->active, lanes);
    }

    const tx_flow_t* flow = &ctx->flow[loop];

    if (!flow->continues)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "continue missed by the scan");

    gcn_sop2(&ctx->code, GCN_S_OR_B64, flow->temp, flow->temp, lanes);
    gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, flow->active, flow->active, lanes);

    if (conditional)
        gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, GCN_EXEC_LO, GCN_EXEC_LO, GCN_VCC_LO);
    else
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, GCN_ZERO);

    return true;
}

static bool lower_switch(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const tx_value_t selector = int_value(ctx, operand(ctx, ins, 0), 0);
    tx_flow_t* flow = push_flow(ctx, TX_FLOW_SWITCH);

    if (!flow)
        return false;

    if (flow->selector == TX_NONE)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "switch missed by the scan");

    tx_mov_v(ctx, flow->selector, selector);
    tx_def_s(ctx, flow->save, 6);
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, flow->save, GCN_EXEC_LO);
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, flow->active, GCN_EXEC_LO);
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, GCN_ZERO);
    return true;
}

static bool case_value(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t* out)
{
    const dxbc_operand_t* o = operand(ctx, ins, 0);

    if (o->type != DXBC_OPERAND_IMMEDIATE32)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "case label is not a literal");

    *out = o->values[0];
    return true;
}

static bool lower_case(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    tx_flow_t* flow = top_flow(ctx, TX_FLOW_SWITCH, "case outside a switch");
    uint32_t value = 0;

    if (!flow || !case_value(ctx, ins, &value))
        return false;

    gcn_sop1(&ctx->code, GCN_S_OR_SAVEEXEC_B64, flow->temp, flow->save);
    tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_EQ, constant(value), vreg(flow->selector), 0, 0);
    gcn_sop2(&ctx->code, GCN_S_OR_B64, GCN_EXEC_LO, flow->temp, GCN_VCC_LO);
    return true;
}

static bool lower_default(tx_context_t* ctx)
{
    tx_flow_t* flow = top_flow(ctx, TX_FLOW_SWITCH, "default outside a switch");

    if (!flow)
        return false;

    gcn_sop1(&ctx->code, GCN_S_OR_SAVEEXEC_B64, flow->temp, flow->save);

    const uint32_t t = tx_scratch_v(ctx, 1, 1);
    uint32_t nesting = 0;

    tx_mov_v(ctx, t, constant(1));

    for (uint32_t i = flow->start + 1; i < ctx->program.instruction_count && !ctx->failed; ++i)
    {
        const dxbc_instruction_t* other = &ctx->program.instructions[i];

        if (other->opcode == DXBC_OP_SWITCH)
            nesting++;
        else if (other->opcode == DXBC_OP_ENDSWITCH && nesting-- == 0)
            break;
        else if (other->opcode == DXBC_OP_CASE && nesting == 0)
        {
            uint32_t value = 0;

            if (!case_value(ctx, other, &value))
                return false;

            tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_EQ, constant(value), vreg(flow->selector), 0, 0);
            tx_select(ctx, t, vreg(t), constant(0));
        }
    }

    tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_NE, constant(0), vreg(t), 0, 0);
    gcn_sop2(&ctx->code, GCN_S_OR_B64, GCN_EXEC_LO, flow->temp, GCN_VCC_LO);
    return !ctx->failed;
}

static bool lower_endswitch(tx_context_t* ctx)
{
    tx_flow_t* flow = top_flow(ctx, TX_FLOW_SWITCH, "endswitch without switch");

    if (!flow)
        return false;

    ctx->depth--;
    gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, flow->save);
    return true;
}

static bool lower_discard(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    if (ctx->vs)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "discard in a vertex shader");

    if (ctx->kill_branch_count >= sizeof(ctx->kill_branches) / sizeof(ctx->kill_branches[0]))
        return tx_fail(ctx, TRANSLATE_LIMIT, "too many discards");

    condition_to_vcc(ctx, ins, operand(ctx, ins, 0));
    gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, ctx->live_sgpr, ctx->live_sgpr, GCN_VCC_LO);
    ctx->kill_branches[ctx->kill_branch_count++] = gcn_branch(&ctx->code, GCN_S_CBRANCH_SCC0);
    return true;
}

static bool lower_imul(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* dests[2] = { operand(ctx, ins, 0), operand(ctx, ins, 1) };
    const dxbc_operand_t* a = operand(ctx, ins, 2);
    const dxbc_operand_t* b = operand(ctx, ins, 3);
    const uint16_t ops[2] = { GCN_V_MUL_HI_I32, GCN_V_MUL_LO_I32 };
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
        for (uint32_t k = 0; k < 2; ++k)
        {
            if (!(dest_mask(dests[k]) & (1u << c)))
                continue;

            uint32_t dst = 0;

            if (!dest_vgpr(ctx, dests[k], c, &dst))
                return false;

            const uint32_t t = tx_scratch_v(ctx, 1, 1);
            const uint32_t mark = ctx->scratch_next;
            const tx_value_t src[2] = { int_value(ctx, a, c), int_value(ctx, b, c) };

            tx_valu(ctx, ops[k], t, src, 2, 0, 0, false);
            pending.dst[pending.count] = dst;
            pending.src[pending.count] = t;
            pending.count++;
            ctx->scratch_sgpr_next = 0;
            ctx->scratch_next = mark;
        }

    flush(ctx, &pending);
    return !ctx->failed;
}

static constexpr uint32_t RECIPROCAL_SCALE = 0x4F7FFFFEu;

static void udiv_component(tx_context_t* ctx, tx_value_t n, tx_value_t divisor, uint32_t q, uint32_t r)
{
    const uint32_t z = tx_scratch_v(ctx, 1, 1);
    const uint32_t t = tx_scratch_v(ctx, 1, 1);
    const uint32_t k = tx_scratch_v(ctx, 1, 1);
    const uint32_t nv = tx_scratch_v(ctx, 1, 1);
    const uint32_t dv = tx_scratch_v(ctx, 1, 1);

    tx_mov_v(ctx, nv, n);
    tx_mov_v(ctx, dv, divisor);
    tx_mov_v(ctx, k, constant(RECIPROCAL_SCALE));

    const tx_value_t d1[1] = { vreg(dv) };

    tx_valu(ctx, vop1(GCN_V_CVT_F32_U32), z, d1, 1, 0, 0, false);

    const tx_value_t z1[1] = { vreg(z) };

    tx_valu(ctx, vop1(GCN_V_RCP_IFLAG_F32), z, z1, 1, 0, 0, false);

    const tx_value_t scale[2] = { vreg(z), vreg(k) };

    tx_valu(ctx, vop2(GCN_V_MUL_F32), z, scale, 2, 0, 0, false);
    tx_valu(ctx, vop1(GCN_V_CVT_U32_F32), z, z1, 1, 0, 0, false);

    const tx_value_t negate[2] = { constant(0), vreg(dv) };

    tx_valu(ctx, vop2(GCN_V_SUB_I32), t, negate, 2, 0, 0, false);

    const tx_value_t lo[2] = { vreg(t), vreg(z) };

    tx_valu(ctx, GCN_V_MUL_LO_U32, t, lo, 2, 0, 0, false);

    const tx_value_t hi[2] = { vreg(z), vreg(t) };

    tx_valu(ctx, GCN_V_MUL_HI_U32, t, hi, 2, 0, 0, false);

    const tx_value_t refine[2] = { vreg(z), vreg(t) };

    tx_valu(ctx, vop2(GCN_V_ADD_I32), z, refine, 2, 0, 0, false);

    const tx_value_t estimate[2] = { vreg(nv), vreg(z) };

    tx_valu(ctx, GCN_V_MUL_HI_U32, q, estimate, 2, 0, 0, false);

    const tx_value_t product[2] = { vreg(q), vreg(dv) };

    tx_valu(ctx, GCN_V_MUL_LO_U32, t, product, 2, 0, 0, false);

    const tx_value_t rest[2] = { vreg(nv), vreg(t) };

    tx_valu(ctx, vop2(GCN_V_SUB_I32), r, rest, 2, 0, 0, false);

    for (int step = 0; step < 2; ++step)
    {
        const tx_value_t next_q[2] = { vreg(q), constant(1) };
        const tx_value_t next_r[2] = { vreg(r), vreg(dv) };

        tx_valu(ctx, vop2(GCN_V_ADD_I32), z, next_q, 2, 0, 0, false);
        tx_valu(ctx, vop2(GCN_V_SUB_I32), t, next_r, 2, 0, 0, false);
        tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_GE, vreg(r), vreg(dv), 0, 0);
        tx_select(ctx, q, vreg(q), vreg(z));
        tx_select(ctx, r, vreg(r), vreg(t));
    }

    tx_vcmp(ctx, GCN_CMP_U32, GCN_ICMP_EQ, vreg(dv), constant(0), 0, 0);
    tx_select(ctx, q, vreg(q), constant(0xFFFFFFFFu));
    tx_select(ctx, r, vreg(r), constant(0xFFFFFFFFu));
}

static bool lower_udiv(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* dests[2] = { operand(ctx, ins, 0), operand(ctx, ins, 1) };
    const dxbc_operand_t* a = operand(ctx, ins, 2);
    const dxbc_operand_t* b = operand(ctx, ins, 3);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        const bool wants[2] = { (dest_mask(dests[0]) & (1u << c)) != 0, (dest_mask(dests[1]) & (1u << c)) != 0 };

        if (!wants[0] && !wants[1])
            continue;

        uint32_t dst[2] = {};

        for (uint32_t k = 0; k < 2; ++k)
            if (wants[k] && !dest_vgpr(ctx, dests[k], c, &dst[k]))
                return false;

        const uint32_t results = tx_scratch_v(ctx, 2, 1);
        const uint32_t mark = ctx->scratch_next;

        udiv_component(ctx, int_value(ctx, a, c), int_value(ctx, b, c), results, results + 1);

        for (uint32_t k = 0; k < 2; ++k)
            if (wants[k])
            {
                pending.dst[pending.count] = dst[k];
                pending.src[pending.count] = results + k;
                pending.count++;
            }

        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_imad(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const uint8_t mask = dest_mask(d);
    const bool hazard = component_hazard(ctx, ins, 1, 3);
    pending_t pending = {};

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;
        const tx_value_t mul[2] = { int_value(ctx, operand(ctx, ins, 1), c), int_value(ctx, operand(ctx, ins, 2), c) };
        const tx_value_t addend = int_value(ctx, operand(ctx, ins, 3), c);
        const uint32_t product = tx_scratch_v(ctx, 1, 1);

        tx_valu(ctx, GCN_V_MUL_LO_U32, product, mul, 2, 0, 0, false);

        const tx_value_t add[2] = { addend, vreg(product) };

        tx_valu(ctx, vop2(GCN_V_ADD_I32), t, add, 2, 0, 0, false);
        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static uint8_t quad_perm(uint32_t l0, uint32_t l1, uint32_t l2, uint32_t l3)
{
    return (uint8_t)(l0 | (l1 << 2) | (l2 << 4) | (l3 << 6));
}

static bool lower_deriv(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* src = operand(ctx, ins, 1);
    const uint8_t mask = dest_mask(d);
    const bool hazard = component_hazard(ctx, ins, 1, 1);
    const bool fine = ins->opcode == DXBC_OP_DERIV_RTX_FINE || ins->opcode == DXBC_OP_DERIV_RTY_FINE;
    const bool y = ins->opcode == DXBC_OP_DERIV_RTY || ins->opcode == DXBC_OP_DERIV_RTY_COARSE || ins->opcode == DXBC_OP_DERIV_RTY_FINE;
    uint8_t lane_far = y ? quad_perm(2, 2, 2, 2) : quad_perm(1, 1, 1, 1);
    uint8_t lane_near = quad_perm(0, 0, 0, 0);
    pending_t pending = {};

    if (fine)
    {
        lane_far = y ? quad_perm(2, 3, 2, 3) : quad_perm(1, 1, 3, 3);
        lane_near = y ? quad_perm(0, 1, 0, 1) : quad_perm(0, 0, 2, 2);
    }

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t t = target_for(ctx, hazard, dst, &pending);
        const uint32_t mark = ctx->scratch_next;
        const tx_value_t v = tx_in_vgpr(ctx, float_bits(ctx, src, c));
        const uint32_t a = tx_scratch_v(ctx, 1, 1);
        const uint32_t b = tx_scratch_v(ctx, 1, 1);

        tx_use(ctx, v.operand);
        tx_def_v(ctx, a, 1);
        tx_def_v(ctx, b, 1);
        gcn_ds(&ctx->code, GCN_DS_SWIZZLE_B32, (uint8_t)a, (uint8_t)(v.operand - GCN_VGPR_BASE), 0, 0, lane_far, 0x80, false);
        gcn_ds(&ctx->code, GCN_DS_SWIZZLE_B32, (uint8_t)b, (uint8_t)(v.operand - GCN_VGPR_BASE), 0, 0, lane_near, 0x80, false);
        tx_wait_lgkm(ctx);

        const tx_value_t args[2] = { vreg(a), vreg(b) };

        tx_valu(ctx, vop2(GCN_V_SUB_F32), t, args, 2, 0, 0, ins->saturate != 0);
        ctx->scratch_sgpr_next = 0;
        ctx->scratch_next = mark;
    }

    flush(ctx, &pending);
    return !ctx->failed;
}

static bool lower_ret(tx_context_t* ctx, bool last)
{
    if (ctx->depth)
    {
        if (!ctx->uses_live)
            return tx_fail(ctx, TRANSLATE_BAD_INPUT, "return inside control flow missed by the scan");

        for (uint32_t i = 0; i < ctx->depth; ++i)
        {
            const tx_flow_t* flow = &ctx->flow[i];

            gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, flow->save, flow->save, GCN_EXEC_LO);

            if (flow->kind != TX_FLOW_IF)
                gcn_sop2(&ctx->code, GCN_S_ANDN2_B64, flow->active, flow->active, GCN_EXEC_LO);
        }

        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, GCN_ZERO);
        return true;
    }

    if (last)
        return true;

    if (ctx->ret_branch_count >= sizeof(ctx->ret_branches) / sizeof(ctx->ret_branches[0]))
        return tx_fail(ctx, TRANSLATE_LIMIT, "too many returns");

    ctx->ret_branches[ctx->ret_branch_count++] = gcn_branch(&ctx->code, GCN_S_BRANCH);
    return true;
}

static uint32_t popcount4(uint32_t mask)
{
    return (mask & 1) + ((mask >> 1) & 1) + ((mask >> 2) & 1) + ((mask >> 3) & 1);
}

static uint32_t rank4(uint32_t mask, uint32_t bit)
{
    return popcount4(mask & ((1u << bit) - 1));
}

static bool zero_dest(tx_context_t* ctx, const dxbc_operand_t* d)
{
    const uint8_t mask = dest_mask(d);

    for (uint32_t c = 0; c < 4; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        tx_mov_v(ctx, dst, constant(0));
    }

    return true;
}

static bool write_result(tx_context_t* ctx, const dxbc_instruction_t* ins, const dxbc_operand_t* d, const dxbc_operand_t* res, uint32_t block,
                         uint32_t loaded_mask, uint32_t first_component)
{
    const uint8_t mask = dest_mask(d);

    for (uint32_t c = 0; c < 4 && !ctx->failed; ++c)
    {
        if (!(mask & (1u << c)))
            continue;

        uint32_t dst = 0;

        if (!dest_vgpr(ctx, d, c, &dst))
            return false;

        const uint32_t k = (res->swizzle[c] & 3u) - first_component;

        if (k >= 4 || !(loaded_mask & (1u << k)))
        {
            tx_mov_v(ctx, dst, constant(0));
            continue;
        }

        const uint32_t v = block + rank4(loaded_mask, k);

        if (ins->saturate)
        {
            const tx_value_t args[2] = { vreg(v), vreg(v) };

            tx_valu(ctx, vop2(GCN_V_MAX_F32), dst, args, 2, 0, 0, true);
        }
        else
        {
            tx_mov_v(ctx, dst, vreg(v));
        }
    }

    return !ctx->failed;
}

static uint32_t needed_components(const dxbc_operand_t* d, const dxbc_operand_t* res)
{
    const uint8_t mask = dest_mask(d);
    uint32_t needed = 0;

    for (uint32_t c = 0; c < 4; ++c)
        if (mask & (1u << c))
            needed |= 1u << (res->swizzle[c] & 3);

    return needed;
}

static uint32_t address_block(tx_context_t* ctx, const tx_value_t* values, uint32_t count)
{
    bool direct = gcn_is_vgpr(values[0].operand);

    for (uint32_t i = 1; i < count && direct; ++i)
        direct = values[i].operand == values[0].operand + i;

    if (direct)
        return values[0].operand - GCN_VGPR_BASE;

    const uint32_t block = tx_scratch_v(ctx, count, 1);

    for (uint32_t i = 0; i < count; ++i)
        tx_mov_v(ctx, block + i, values[i]);

    return block;
}

static uint32_t coordinate_count(uint8_t dimension, bool* array, bool* cube)
{
    *array = false;
    *cube = false;

    switch (dimension)
    {
    case DXBC_RESOURCE_TEXTURE1D:
        return 1;
    case DXBC_RESOURCE_TEXTURE1DARRAY:
        *array = true;
        return 2;
    case DXBC_RESOURCE_TEXTURE2D:
        return 2;
    case DXBC_RESOURCE_TEXTURE2DARRAY:
        *array = true;
        return 3;
    case DXBC_RESOURCE_TEXTURE3D:
        return 3;
    case DXBC_RESOURCE_TEXTURECUBE:
        *cube = true;
        return 3;
    case DXBC_RESOURCE_TEXTURECUBEARRAY:
        *cube = true;
        *array = true;
        return 4;
    default:
        return 0;
    }
}

static void cube_coordinates(tx_context_t* ctx, const dxbc_operand_t* a, tx_value_t* out)
{
    tx_value_t xyz[3];

    for (uint32_t i = 0; i < 3; ++i)
        xyz[i] = tx_in_vgpr(ctx, component(ctx, a, i));

    const uint8_t neg = (uint8_t)(neg_of(a) * 7);
    const uint8_t abs = (uint8_t)(abs_of(a) * 7);
    const uint32_t ma = tx_scratch_v(ctx, 1, 1);
    const uint32_t sc = tx_scratch_v(ctx, 1, 1);
    const uint32_t tc = tx_scratch_v(ctx, 1, 1);
    const uint32_t id = tx_scratch_v(ctx, 1, 1);

    tx_valu(ctx, GCN_V_CUBEMA_F32, ma, xyz, 3, neg, abs, false);
    tx_valu(ctx, GCN_V_CUBESC_F32, sc, xyz, 3, neg, abs, false);
    tx_valu(ctx, GCN_V_CUBETC_F32, tc, xyz, 3, neg, abs, false);
    tx_valu(ctx, GCN_V_CUBEID_F32, id, xyz, 3, neg, abs, false);

    const tx_value_t rcp_in = vreg(ma);

    tx_valu(ctx, vop1(GCN_V_RCP_F32), ma, &rcp_in, 1, 0, 1, false);

    tx_value_t mad[3] = { vreg(sc), vreg(ma), constant(0x3FC00000u) };

    tx_valu(ctx, GCN_V_MAD_F32, sc, mad, 3, 0, 0, false);
    mad[0] = vreg(tc);
    tx_valu(ctx, GCN_V_MAD_F32, tc, mad, 3, 0, 0, false);
    out[0] = vreg(sc);
    out[1] = vreg(tc);
    out[2] = vreg(id);
}

static bool texture_setup(tx_context_t* ctx, const dxbc_instruction_t* ins, uint32_t res_index, tx_resource_t** res_out)
{
    const dxbc_operand_t* r = operand(ctx, ins, res_index);

    if (r->type != DXBC_OPERAND_RESOURCE || !immediate_index(r, 0))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "texture operand");

    tx_resource_t* res = find_texture(ctx, (uint32_t)r->index[0]);

    if (!res)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared texture");

    *res_out = res;
    return true;
}

static constexpr uint32_t SAMPLE_OFFSET_VARIANT = GCN_IMAGE_SAMPLE_O - GCN_IMAGE_SAMPLE;
static constexpr uint32_t OFFSET_FIELD_BITS = 6;
static constexpr uint32_t OFFSET_FIELD_STRIDE = 8;

static uint32_t texel_offsets(const dxbc_instruction_t* ins)
{
    uint32_t packed = 0;

    for (uint32_t i = 0; i < 3; ++i)
        packed |= ((uint32_t)ins->offsets[i] & ((1u << OFFSET_FIELD_BITS) - 1)) << (OFFSET_FIELD_STRIDE * i);

    return packed;
}

static bool lower_sample(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* r = operand(ctx, ins, 2);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 2, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    const bool offsets = ins->has_offsets && (ins->offsets[0] || ins->offsets[1] || ins->offsets[2]);
    const bool explicit_lod = ins->opcode == DXBC_OP_SAMPLE_L;
    const bool gradients = ins->opcode == DXBC_OP_SAMPLE_D;
    const bool bias = ins->opcode == DXBC_OP_SAMPLE_B;
    const bool compare = ins->opcode == DXBC_OP_SAMPLE_C || ins->opcode == DXBC_OP_SAMPLE_C_LZ;
    const bool zero_lod = ins->opcode == DXBC_OP_SAMPLE_C_LZ;
    const dxbc_operand_t* s = operand(ctx, ins, 3);
    const tx_resource_t* sampler = s && s->type == DXBC_OPERAND_SAMPLER ? find_resource(ctx, TX_RES_SAMPLER, (uint32_t)s->index[0]) : nullptr;

    if (!sampler)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared sampler");

    bool array = false;
    bool cube = false;
    const uint32_t coords = coordinate_count(res->dimension, &array, &cube);

    if (!coords || (gradients && cube))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "sample on this resource dimension");

    if (offsets && cube)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "sample with texel offsets on a cube");

    tx_value_t values[12] = {};
    uint32_t count = 0;

    if (offsets)
        values[count++] = constant(texel_offsets(ins));

    if (bias)
        values[count++] = component(ctx, operand(ctx, ins, 4), 0);

    if (compare)
        values[count++] = component(ctx, operand(ctx, ins, 4), 0);

    if (gradients)
    {
        const uint32_t axes = array ? coords - 1 : coords;

        for (uint32_t k = 0; k < 2; ++k)
            for (uint32_t i = 0; i < axes; ++i)
                values[count++] = float_bits(ctx, operand(ctx, ins, 4 + k), i);
    }

    if (cube)
    {
        cube_coordinates(ctx, a, values + count);
        count += 3;

        if (array)
        {
            const uint32_t slice = tx_scratch_v(ctx, 1, 1);
            const tx_value_t layer = float_bits(ctx, a, 3);

            tx_valu(ctx, vop1(GCN_V_RNDNE_F32), slice, &layer, 1, 0, 0, false);

            const tx_value_t mad[3] = { vreg(slice), { GCN_LITERAL, 0x41000000u }, values[count - 1] };

            tx_valu(ctx, GCN_V_MAD_F32, slice, mad, 3, 0, 0, false);
            values[count - 1] = vreg(slice);
        }
    }
    else
    {
        for (uint32_t i = 0; i < coords; ++i)
            values[count++] = float_bits(ctx, a, i);

        if (array)
        {
            const uint32_t t = tx_scratch_v(ctx, 1, 1);
            const tx_value_t slice = values[count - 1];

            tx_valu(ctx, vop1(GCN_V_RNDNE_F32), t, &slice, 1, 0, 0, false);
            values[count - 1] = vreg(t);
        }
    }

    if (explicit_lod)
        values[count++] = component(ctx, operand(ctx, ins, 4), 0);

    const uint32_t needed = needed_components(d, r);

    if (!needed)
        return true;

    const uint32_t vaddr = address_block(ctx, values, count);
    const uint32_t loaded = compare ? 1u : needed;
    const uint32_t block = tx_scratch_v(ctx, popcount4(loaded), 1);
    gcn_mimg_t op = GCN_IMAGE_SAMPLE;

    if (explicit_lod)
        op = GCN_IMAGE_SAMPLE_L;
    else if (gradients)
        op = GCN_IMAGE_SAMPLE_D;
    else if (bias)
        op = GCN_IMAGE_SAMPLE_B;
    else if (zero_lod)
        op = GCN_IMAGE_SAMPLE_C_LZ;
    else if (compare)
        op = GCN_IMAGE_SAMPLE_C;

    if (offsets)
        op = (gcn_mimg_t)(op + SAMPLE_OFFSET_VARIANT);

    gcn_image_t args = {};

    args.vdata = (uint8_t)block;
    args.vaddr = (uint8_t)vaddr;
    args.srsrc = tx_resident(ctx, res);
    args.ssamp = tx_resident(ctx, sampler);
    args.dmask = (uint8_t)loaded;
    args.da = array || cube;
    tx_use_range(ctx, tx_vgpr_operand(vaddr), count);
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    tx_use_range(ctx, gcn_s(args.ssamp), 4);
    tx_def_v(ctx, block, popcount4(loaded));
    gcn_mimg(&ctx->code, op, &args);
    tx_vm_load(ctx, block, popcount4(loaded));

    if (compare)
    {
        const uint8_t mask = dest_mask(d);

        for (uint32_t c = 0; c < 4; ++c)
        {
            uint32_t dst = 0;

            if ((mask & (1u << c)) && dest_vgpr(ctx, d, c, &dst))
                tx_mov_v(ctx, dst, vreg(block));
        }

        return !ctx->failed;
    }

    return write_result(ctx, ins, d, r, block, loaded, 0);
}

static bool component_span(uint32_t needed, uint32_t* lo, uint32_t* hi)
{
    if (!needed)
        return false;

    *lo = 0;
    *hi = 3;

    while (!(needed & (1u << *lo)))
        ++*lo;

    while (!(needed & (1u << *hi)))
        --*hi;

    return true;
}

static bool lower_ld_buffer(tx_context_t* ctx, const dxbc_instruction_t* ins, const dxbc_operand_t* d, const dxbc_operand_t* a, const dxbc_operand_t* r,
                            tx_resource_t* res)
{
    if (res->dimension != DXBC_RESOURCE_BUFFER)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "ld on a structured or raw buffer");

    uint32_t lo = 0;
    uint32_t hi = 0;

    if (!component_span(needed_components(d, r), &lo, &hi))
        return true;

    static const gcn_mubuf_t OPS[4] = { GCN_BUFFER_LOAD_FORMAT_X, GCN_BUFFER_LOAD_FORMAT_XY, GCN_BUFFER_LOAD_FORMAT_XYZ, GCN_BUFFER_LOAD_FORMAT_XYZW };
    const uint32_t count = hi + 1;
    const uint32_t block = tx_scratch_v(ctx, count, 1);
    gcn_buffer_t args = {};

    args.soffset = GCN_ZERO;
    args.idxen = true;
    args.vaddr = (uint8_t)(tx_in_vgpr(ctx, int_value(ctx, a, 0)).operand - GCN_VGPR_BASE);
    args.vdata = (uint8_t)block;
    args.srsrc = tx_resident(ctx, res);
    tx_use_range(ctx, tx_vgpr_operand(args.vaddr), 1);
    tx_use_range(ctx, gcn_s(args.srsrc), 4);
    tx_use(ctx, args.soffset);
    tx_def_v(ctx, block, count);
    gcn_mubuf(&ctx->code, OPS[hi], &args);
    tx_vm_load(ctx, block, count);
    return write_result(ctx, ins, d, r, block, (1u << count) - 1, 0);
}

static bool lower_ld_raw(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* r = operand(ctx, ins, 2);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 2, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    if (res->kind != TX_RES_BUFFER || res->dimension != DXBC_RESOURCE_RAW_BUFFER)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "ld_raw on a resource that is not a raw buffer");

    uint32_t lo = 0;
    uint32_t hi = 0;

    if (!component_span(needed_components(d, r), &lo, &hi))
        return true;

    static const gcn_mubuf_t OPS[4] = { GCN_BUFFER_LOAD_DWORD, GCN_BUFFER_LOAD_DWORDX2, GCN_BUFFER_LOAD_DWORDX3, GCN_BUFFER_LOAD_DWORDX4 };
    const uint32_t count = hi - lo + 1;
    const uint32_t loaded = ((1u << count) - 1) << lo;
    const uint32_t block = tx_scratch_v(ctx, count, 1);
    gcn_buffer_t args = {};

    args.soffset = GCN_ZERO;
    args.offen = true;
    args.offset = (uint16_t)(4 * lo);
    args.vaddr = (uint8_t)(tx_in_vgpr(ctx, int_value(ctx, a, 0)).operand - GCN_VGPR_BASE);
    args.vdata = (uint8_t)block;
    args.srsrc = tx_resident(ctx, res);
    tx_use_range(ctx, tx_vgpr_operand(args.vaddr), 1);
    tx_use_range(ctx, gcn_s(args.srsrc), 4);
    tx_use(ctx, args.soffset);
    tx_def_v(ctx, block, count);
    gcn_mubuf(&ctx->code, OPS[count - 1], &args);
    tx_vm_load(ctx, block, count);
    return write_result(ctx, ins, d, r, block, loaded >> lo, lo);
}

static bool lower_ld(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* r = operand(ctx, ins, 2);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 2, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    if (res->kind == TX_RES_BUFFER)
        return lower_ld_buffer(ctx, ins, d, a, r, res);

    bool array = false;
    bool cube = false;
    const uint32_t coords = coordinate_count(res->dimension, &array, &cube);

    if (!coords || cube)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "ld on this resource dimension");

    tx_value_t values[5] = {};
    uint32_t count = 0;
    const uint32_t axes = array ? coords - 1 : coords;

    for (uint32_t i = 0; i < coords; ++i)
    {
        tx_value_t value = int_value(ctx, a, i);

        if (i < axes && ins->has_offsets && ins->offsets[i])
        {
            const uint32_t moved = tx_scratch_v(ctx, 1, 1);
            const tx_value_t add[2] = { constant((uint32_t)(int32_t)ins->offsets[i]), value };

            tx_valu(ctx, vop2(GCN_V_ADD_I32), moved, add, 2, 0, 0, false);
            value = vreg(moved);
        }

        values[count++] = value;
    }

    values[count++] = int_value(ctx, a, 3);

    const uint32_t needed = needed_components(d, r);

    if (!needed)
        return true;

    const uint32_t vaddr = address_block(ctx, values, count);
    const uint32_t block = tx_scratch_v(ctx, popcount4(needed), 1);
    gcn_image_t args = {};

    args.vdata = (uint8_t)block;
    args.vaddr = (uint8_t)vaddr;
    args.srsrc = tx_resident(ctx, res);
    args.dmask = (uint8_t)needed;
    args.da = array;
    tx_use_range(ctx, tx_vgpr_operand(vaddr), count);
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    tx_def_v(ctx, block, popcount4(needed));
    gcn_mimg(&ctx->code, GCN_IMAGE_LOAD_MIP, &args);
    tx_vm_load(ctx, block, popcount4(needed));
    return write_result(ctx, ins, d, r, block, needed, 0);
}

static bool lower_lod(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* r = operand(ctx, ins, 2);
    const dxbc_operand_t* s = operand(ctx, ins, 3);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 2, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    const tx_resource_t* sampler = s && s->type == DXBC_OPERAND_SAMPLER ? find_resource(ctx, TX_RES_SAMPLER, (uint32_t)s->index[0]) : nullptr;

    if (!sampler)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared sampler");

    bool array = false;
    bool cube = false;
    const uint32_t coords = coordinate_count(res->dimension, &array, &cube);

    if (!coords || array)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "lod on this resource dimension");

    tx_value_t values[3] = {};
    uint32_t count = 0;

    if (cube)
    {
        cube_coordinates(ctx, a, values);
        count = 3;
    }
    else
    {
        for (uint32_t i = 0; i < coords; ++i)
            values[count++] = float_bits(ctx, a, i);
    }

    const uint32_t needed = needed_components(d, r) & 3u;
    const uint32_t loaded = needed ? needed : 1u;
    const uint32_t vaddr = address_block(ctx, values, count);
    const uint32_t block = tx_scratch_v(ctx, popcount4(loaded), 1);
    gcn_image_t args = {};

    args.vdata = (uint8_t)block;
    args.vaddr = (uint8_t)vaddr;
    args.srsrc = tx_resident(ctx, res);
    args.ssamp = tx_resident(ctx, sampler);
    args.dmask = (uint8_t)loaded;
    args.da = cube;
    tx_use_range(ctx, tx_vgpr_operand(vaddr), count);
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    tx_use_range(ctx, gcn_s(args.ssamp), 4);
    tx_def_v(ctx, block, popcount4(loaded));
    gcn_mimg(&ctx->code, GCN_IMAGE_GET_LOD, &args);
    tx_vm_load(ctx, block, popcount4(loaded));
    return write_result(ctx, ins, d, r, block, needed, 0);
}

static bool lower_gather(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* r = operand(ctx, ins, 2);
    const dxbc_operand_t* s = operand(ctx, ins, 3);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 2, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    if (ins->has_offsets && (ins->offsets[0] || ins->offsets[1] || ins->offsets[2]))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "gather4 with texel offsets");

    const tx_resource_t* sampler = s->type == DXBC_OPERAND_SAMPLER ? find_resource(ctx, TX_RES_SAMPLER, (uint32_t)s->index[0]) : nullptr;

    if (!sampler)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared sampler");

    bool array = false;
    bool cube = false;
    const uint32_t coords = coordinate_count(res->dimension, &array, &cube);

    if (cube || (res->dimension != DXBC_RESOURCE_TEXTURE2D && res->dimension != DXBC_RESOURCE_TEXTURE2DARRAY))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "gather4 on this resource dimension");

    tx_value_t values[3] = {};

    for (uint32_t i = 0; i < coords; ++i)
        values[i] = float_bits(ctx, a, i);

    if (array)
    {
        const uint32_t t = tx_scratch_v(ctx, 1, 1);

        tx_valu(ctx, vop1(GCN_V_RNDNE_F32), t, &values[2], 1, 0, 0, false);
        values[2] = vreg(t);
    }

    if (!needed_components(d, r))
        return true;

    const uint32_t vaddr = address_block(ctx, values, coords);
    const uint32_t block = tx_scratch_v(ctx, 4, 1);
    gcn_image_t args = {};

    args.vdata = (uint8_t)block;
    args.vaddr = (uint8_t)vaddr;
    args.srsrc = tx_resident(ctx, res);
    args.ssamp = tx_resident(ctx, sampler);
    args.dmask = (uint8_t)(1u << (s->swizzle[0] & 3));
    args.da = array;
    tx_use_range(ctx, tx_vgpr_operand(vaddr), coords);
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    tx_use_range(ctx, gcn_s(args.ssamp), 4);
    tx_def_v(ctx, block, 4);
    gcn_mimg(&ctx->code, GCN_IMAGE_GATHER4_LZ, &args);
    tx_vm_load(ctx, block, 4);
    return write_result(ctx, ins, d, r, block, 0xF, 0);
}

static bool lower_resinfo(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* mip = operand(ctx, ins, 1);
    const dxbc_operand_t* r = operand(ctx, ins, 2);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 2, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    if (res->kind != TX_RES_TEXTURE || res->dimension == DXBC_RESOURCE_TEXTURE1D || res->dimension == DXBC_RESOURCE_TEXTURE1DARRAY)
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "resinfo on this resource dimension");

    const uint32_t mode = ins->controls & 3;
    const bool depth_used = res->dimension == DXBC_RESOURCE_TEXTURE3D || res->dimension == DXBC_RESOURCE_TEXTURE2DARRAY || res->dimension == DXBC_RESOURCE_TEXTURECUBEARRAY;
    const tx_value_t level = tx_in_vgpr(ctx, int_value(ctx, mip, 0));

    if (!needed_components(d, r))
        return true;

    const uint32_t block = tx_scratch_v(ctx, 4, 1);
    gcn_image_t args = {};

    args.vdata = (uint8_t)block;
    args.vaddr = (uint8_t)(level.operand - GCN_VGPR_BASE);
    args.srsrc = tx_resident(ctx, res);
    args.dmask = 0xF;
    args.da = res->dimension == DXBC_RESOURCE_TEXTURE2DARRAY || res->dimension == DXBC_RESOURCE_TEXTURECUBE ||
              res->dimension == DXBC_RESOURCE_TEXTURECUBEARRAY;
    tx_use(ctx, level.operand);
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    tx_def_v(ctx, block, 4);
    gcn_mimg(&ctx->code, GCN_IMAGE_GET_RESINFO, &args);
    tx_vm_load(ctx, block, 4);

    if (!depth_used)
        tx_mov_v(ctx, block + 2, constant(0));

    if (mode != 2)
        for (uint32_t c = 0; c < 4; ++c)
        {
            const tx_value_t v = vreg(block + c);

            tx_valu(ctx, vop1(GCN_V_CVT_F32_U32), block + c, &v, 1, 0, 0, false);

            if (mode == 1 && c < 3)
            {
                const tx_value_t f = vreg(block + c);

                tx_valu(ctx, vop1(GCN_V_RCP_F32), block + c, &f, 1, 0, 0, false);
            }
        }

    return write_result(ctx, ins, d, r, block, 0xF, 0);
}

static bool lower_ld_structured(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* index = operand(ctx, ins, 1);
    const dxbc_operand_t* offset = operand(ctx, ins, 2);
    const dxbc_operand_t* r = operand(ctx, ins, 3);
    tx_resource_t* res = nullptr;

    if (!texture_setup(ctx, ins, 3, &res))
        return false;

    if (res->absent)
        return zero_dest(ctx, d);

    if (res->kind != TX_RES_BUFFER)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "ld_structured on a texture");

    const uint32_t needed = needed_components(d, r);

    if (!needed)
        return true;

    uint32_t lo = 0;
    uint32_t hi = 3;

    while (!(needed & (1u << lo)))
        lo++;

    while (!(needed & (1u << hi)))
        hi--;

    const uint32_t count = hi - lo + 1;
    const uint32_t loaded = ((1u << count) - 1) << lo;
    gcn_buffer_t args = {};
    uint32_t vaddr_count = 1;

    args.soffset = GCN_ZERO;
    args.idxen = true;

    if (offset->type == DXBC_OPERAND_IMMEDIATE32)
    {
        const uint32_t bytes = offset->values[0] + 4 * lo;

        args.vaddr = (uint8_t)(tx_in_vgpr(ctx, int_value(ctx, index, 0)).operand - GCN_VGPR_BASE);

        if (bytes < 4096)
        {
            args.offset = (uint16_t)bytes;
        }
        else
        {
            const uint32_t s = tx_scratch_s(ctx);

            tx_def_s(ctx, s, 1);
            gcn_sop1(&ctx->code, GCN_S_MOV_B32, (uint8_t)s, GCN_LITERAL, bytes);
            args.soffset = gcn_s(s);
        }
    }
    else
    {
        const tx_value_t pair[2] = { int_value(ctx, index, 0), int_value(ctx, offset, 0) };
        const uint32_t block = tx_scratch_v(ctx, 2, 1);

        tx_mov_v(ctx, block, pair[0]);
        tx_mov_v(ctx, block + 1, pair[1]);
        args.vaddr = (uint8_t)block;
        args.offen = true;
        args.offset = (uint16_t)(4 * lo);
        vaddr_count = 2;
    }

    const uint32_t block = tx_scratch_v(ctx, count, 1);
    static const gcn_mubuf_t OPS[4] = { GCN_BUFFER_LOAD_DWORD, GCN_BUFFER_LOAD_DWORDX2, GCN_BUFFER_LOAD_DWORDX3, GCN_BUFFER_LOAD_DWORDX4 };

    args.vdata = (uint8_t)block;
    args.srsrc = tx_resident(ctx, res);
    tx_use_range(ctx, tx_vgpr_operand(args.vaddr), vaddr_count);
    tx_use_range(ctx, gcn_s(args.srsrc), 4);
    tx_use(ctx, args.soffset);
    tx_def_v(ctx, block, count);
    gcn_mubuf(&ctx->code, OPS[count - 1], &args);
    tx_vm_load(ctx, block, count);
    return write_result(ctx, ins, d, r, block, loaded >> lo, lo);
}

static bool uav_setup(tx_context_t* ctx, const dxbc_operand_t* u, tx_resource_t** out, uint32_t* coords)
{
    if (u->type != DXBC_OPERAND_UAV || !immediate_index(u, 0))
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "unordered access view operand");

    tx_resource_t* res = find_resource(ctx, TX_RES_UAV, (uint32_t)u->index[0]);

    if (!res)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "undeclared unordered access view");

    *out = res;
    *coords = res->dimension == DXBC_RESOURCE_TEXTURE2DARRAY ? 3u : 2u;
    return true;
}

static void live_exec_begin(tx_context_t* ctx)
{
    if (ctx->uses_live)
        gcn_sop1(&ctx->code, GCN_S_AND_SAVEEXEC_B64, GCN_VCC_LO, gcn_s(ctx->live_sgpr));
}

static void live_exec_end(tx_context_t* ctx)
{
    if (ctx->uses_live)
        gcn_sop1(&ctx->code, GCN_S_MOV_B64, GCN_EXEC_LO, GCN_VCC_LO);
}

static bool lower_store_uav(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* u = operand(ctx, ins, 0);
    const dxbc_operand_t* a = operand(ctx, ins, 1);
    const dxbc_operand_t* v = operand(ctx, ins, 2);
    tx_resource_t* res = nullptr;
    uint32_t coords = 0;

    if (!uav_setup(ctx, u, &res, &coords))
        return false;

    tx_value_t address[3] = {};
    tx_value_t data[4] = {};

    for (uint32_t i = 0; i < coords; ++i)
        address[i] = int_value(ctx, a, i);

    for (uint32_t c = 0; c < 4; ++c)
        data[c] = float_bits(ctx, v, c);

    const uint32_t vaddr = address_block(ctx, address, coords);
    const uint32_t vdata = address_block(ctx, data, 4);
    gcn_image_t args = {};

    args.vdata = (uint8_t)vdata;
    args.vaddr = (uint8_t)vaddr;
    args.srsrc = tx_resident(ctx, res);
    args.dmask = 0xF;
    args.da = coords == 3;
    tx_use_range(ctx, tx_vgpr_operand(vaddr), coords);
    tx_use_range(ctx, tx_vgpr_operand(vdata), 4);
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    live_exec_begin(ctx);
    gcn_mimg(&ctx->code, GCN_IMAGE_STORE, &args);
    tx_vm_store(ctx);
    live_exec_end(ctx);
    return !ctx->failed;
}

static bool lower_atomic_iadd(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_operand_t* d = operand(ctx, ins, 0);
    const dxbc_operand_t* u = operand(ctx, ins, 1);
    const dxbc_operand_t* a = operand(ctx, ins, 2);
    const dxbc_operand_t* v = operand(ctx, ins, 3);
    tx_resource_t* res = nullptr;
    uint32_t coords = 0;

    if (!uav_setup(ctx, u, &res, &coords))
        return false;

    tx_value_t address[3] = {};

    for (uint32_t i = 0; i < coords; ++i)
        address[i] = int_value(ctx, a, i);

    const uint32_t vaddr = address_block(ctx, address, coords);
    const uint32_t vdata = tx_scratch_v(ctx, 1, 1);
    const bool returns = dest_mask(d) != 0;
    gcn_image_t args = {};

    tx_mov_v(ctx, vdata, int_value(ctx, v, 0));

    const bool oit = ctx->oit_pixels && u->index[0] == ctx->oit_pixels_uav;

    if (oit && ctx->oit_feather)
    {
        const tx_resource_t* globals = find_resource(ctx, TX_RES_CBUFFER, ctx->oit_feather_cb);
        uint32_t dword = 0;

        if (globals && globals->used && tx_cb_dword(ctx, ctx->oit_feather_cb, ctx->oit_feather_dword, &dword))
        {
            const uint32_t s = tx_scratch_s(ctx);
            const uint32_t flag = tx_scratch_v(ctx, 1, 1);

            tx_s_buffer_load(ctx, GCN_S_BUFFER_LOAD_DWORD, s, tx_resident(ctx, globals), dword, 1);

            const tx_value_t low[2] = { constant(1), tx_value_t{ gcn_s(s), 0 } };
            tx_valu(ctx, vop2(GCN_V_AND_B32), flag, low, 2, 0, 0, false);

            const tx_value_t shifted[2] = { constant(OIT_FEATHER_SHIFT), vreg(flag) };
            tx_valu(ctx, vop2(GCN_V_LSHLREV_B32), flag, shifted, 2, 0, 0, false);

            const tx_value_t merged[2] = { vreg(flag), vreg(vdata) };
            tx_valu(ctx, vop2(GCN_V_OR_B32), vdata, merged, 2, 0, 0, false);
        }
    }

    args.vdata = (uint8_t)vdata;
    args.vaddr = (uint8_t)vaddr;
    args.srsrc = tx_resident(ctx, res);
    args.dmask = 1;
    args.glc = returns;
    args.da = coords == 3;
    tx_use_range(ctx, tx_vgpr_operand(vaddr), coords);
    tx_use(ctx, tx_vgpr_operand(vdata));
    tx_use_range(ctx, gcn_s(args.srsrc), 8);
    live_exec_begin(ctx);
    gcn_mimg(&ctx->code, GCN_IMAGE_ATOMIC_ADD, &args);

    if (returns)
    {
        tx_vm_load(ctx, vdata, 1);
        ctx->vm_last_store = ctx->vm_issued;
    }
    else
    {
        tx_vm_store(ctx);
    }

    live_exec_end(ctx);

    if (!returns)
        return !ctx->failed;

    if (oit)
    {
        const tx_value_t count[2] = { constant(OIT_COUNT_MASK), vreg(vdata) };
        tx_valu(ctx, vop2(GCN_V_AND_B32), vdata, count, 2, 0, 0, false);
    }

    for (uint32_t c = 0; c < 4; ++c)
    {
        uint32_t dst = 0;

        if ((dest_mask(d) & (1u << c)) && dest_vgpr(ctx, d, c, &dst))
            tx_mov_v(ctx, dst, vreg(vdata));
    }

    return !ctx->failed;
}

bool tx_lower_instruction(tx_context_t* ctx, const dxbc_instruction_t* ins)
{
    const dxbc_opcode_info_t* info = dxbc_opcode_info(ins->opcode);

    ctx->scratch_next = 0;
    ctx->scratch_sgpr_next = 0;

    if (!info)
        return tx_fail(ctx, TRANSLATE_BAD_INPUT, "unknown opcode");

    if (info->declaration || ins->opcode == DXBC_OP_NOP || ins->opcode == DXBC_OP_CUSTOMDATA)
        return true;

    alu_t alu = {};
    compare_t cmp = {};

    if (alu_info(ins->opcode, &alu))
        return lower_alu(ctx, ins, &alu);

    if (compare_info(ins->opcode, &cmp))
        return lower_compare(ctx, ins, &cmp);

    switch (ins->opcode)
    {
    case DXBC_OP_MOV:
        return lower_mov(ctx, ins);
    case DXBC_OP_MOVC:
        return lower_movc(ctx, ins);
    case DXBC_OP_UBFE:
    case DXBC_OP_IBFE:
    case DXBC_OP_BFI:
    case DXBC_OP_BFREV:
        return lower_bitfield(ctx, ins);
    case DXBC_OP_DP2:
        return lower_dot(ctx, ins, 2);
    case DXBC_OP_DP3:
        return lower_dot(ctx, ins, 3);
    case DXBC_OP_DP4:
        return lower_dot(ctx, ins, 4);
    case DXBC_OP_DIV:
        return lower_div(ctx, ins);
    case DXBC_OP_SINCOS:
        return lower_sincos(ctx, ins);
    case DXBC_OP_IF:
        return lower_if(ctx, ins);
    case DXBC_OP_ELSE:
        return lower_else(ctx);
    case DXBC_OP_ENDIF:
        return lower_endif(ctx);
    case DXBC_OP_LOOP:
        return lower_loop(ctx);
    case DXBC_OP_ENDLOOP:
        return lower_endloop(ctx);
    case DXBC_OP_BREAK:
    case DXBC_OP_BREAKC:
        return lower_break(ctx, ins);
    case DXBC_OP_CONTINUE:
    case DXBC_OP_CONTINUEC:
        return lower_continue(ctx, ins);
    case DXBC_OP_SWITCH:
        return lower_switch(ctx, ins);
    case DXBC_OP_CASE:
        return lower_case(ctx, ins);
    case DXBC_OP_DEFAULT:
        return lower_default(ctx);
    case DXBC_OP_ENDSWITCH:
        return lower_endswitch(ctx);
    case DXBC_OP_IMUL:
        return lower_imul(ctx, ins);
    case DXBC_OP_UDIV:
        return lower_udiv(ctx, ins);
    case DXBC_OP_IMAD:
        return lower_imad(ctx, ins);
    case DXBC_OP_GATHER4:
        return lower_gather(ctx, ins);
    case DXBC_OP_RESINFO:
        return lower_resinfo(ctx, ins);
    case DXBC_OP_DERIV_RTX:
    case DXBC_OP_DERIV_RTY:
    case DXBC_OP_DERIV_RTX_COARSE:
    case DXBC_OP_DERIV_RTY_COARSE:
    case DXBC_OP_DERIV_RTX_FINE:
    case DXBC_OP_DERIV_RTY_FINE:
        return lower_deriv(ctx, ins);
    case DXBC_OP_STORE_UAV_TYPED:
        return lower_store_uav(ctx, ins);
    case DXBC_OP_IMM_ATOMIC_IADD:
        return lower_atomic_iadd(ctx, ins);
    case DXBC_OP_DISCARD:
        return lower_discard(ctx, ins);
    case DXBC_OP_RET:
        return lower_ret(ctx, ctx->current_instruction + 1 == ctx->program.instruction_count);
    case DXBC_OP_SAMPLE:
    case DXBC_OP_SAMPLE_L:
    case DXBC_OP_SAMPLE_B:
    case DXBC_OP_SAMPLE_C:
    case DXBC_OP_SAMPLE_C_LZ:
    case DXBC_OP_SAMPLE_D:
        return lower_sample(ctx, ins);
    case DXBC_OP_LD:
        return lower_ld(ctx, ins);
    case DXBC_OP_LOD:
        return lower_lod(ctx, ins);
    case DXBC_OP_LD_STRUCTURED:
        return lower_ld_structured(ctx, ins);
    case DXBC_OP_LD_RAW:
        return lower_ld_raw(ctx, ins);
    default:
        return tx_fail(ctx, TRANSLATE_UNSUPPORTED, "opcode", dxbc_opcode_name(ins->opcode));
    }
}
