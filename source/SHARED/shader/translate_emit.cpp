#include "SHARED/shader/translate_context.hpp"

#include <string.h>

bool tx_fail(tx_context_t* ctx, translate_status_t status, const char* message, const char* detail)
{
    if (ctx->failed)
        return false;

    ctx->failed = true;
    ctx->result->status = status;
    ctx->result->failed_instruction = ctx->current_instruction;

    char* out = ctx->result->message;
    const size_t size = sizeof(ctx->result->message);
    size_t at = 0;

    for (const char* p = message; p && *p && at + 1 < size; ++p)
        out[at++] = *p;

    if (detail)
    {
        if (at + 3 < size)
        {
            out[at++] = ':';
            out[at++] = ' ';
        }

        for (const char* p = detail; *p && at + 1 < size; ++p)
            out[at++] = *p;
    }

    out[at] = 0;
    return false;
}

uint16_t tx_vgpr_operand(uint32_t vgpr)
{
    return gcn_v(vgpr);
}

static bool is_sgpr(uint16_t operand)
{
    return operand < GCN_ZERO;
}

bool tx_is_scalar_operand(uint16_t operand)
{
    return is_sgpr(operand) || operand == GCN_LITERAL;
}

static void wait(tx_context_t* ctx, uint32_t vm, uint32_t lgkm)
{
    gcn_sopp(&ctx->code, GCN_S_WAITCNT, gcn_waitcnt(vm, GCN_WAIT_NONE_EXP, lgkm));
}

static void wait_vm(tx_context_t* ctx, uint32_t seq)
{
    if (!seq || seq <= ctx->vm_done)
        return;

    const uint32_t since = seq <= ctx->vm_last_store ? 0 : (seq <= ctx->vm_barrier ? ctx->vm_issued - ctx->vm_barrier : ctx->vm_issued - seq);
    const uint32_t count = since > 15 ? 15 : since;

    wait(ctx, count, GCN_WAIT_NONE_LGKM);

    const uint32_t done = ctx->vm_issued - count;

    if (done > ctx->vm_done)
        ctx->vm_done = done;
}

static void wait_lgkm(tx_context_t* ctx)
{
    wait(ctx, GCN_WAIT_NONE_VM, 0);
    memset(ctx->sgpr_lgkm, 0, sizeof(ctx->sgpr_lgkm));
    ctx->lgkm_pending = false;
}

void tx_use(tx_context_t* ctx, uint16_t operand)
{
    if (gcn_is_vgpr(operand))
        wait_vm(ctx, ctx->vgpr_vm[operand - GCN_VGPR_BASE]);
    else if (is_sgpr(operand) && ctx->lgkm_pending && ctx->sgpr_lgkm[operand])
        wait_lgkm(ctx);
}

void tx_use_range(tx_context_t* ctx, uint16_t operand, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
        tx_use(ctx, (uint16_t)(operand + i));
}

void tx_def_v(tx_context_t* ctx, uint32_t vgpr, uint32_t count)
{
    for (uint32_t i = 0; i < count && vgpr + i < 256; ++i)
    {
        wait_vm(ctx, ctx->vgpr_vm[vgpr + i]);
        ctx->vgpr_vm[vgpr + i] = 0;
    }
}

void tx_def_s(tx_context_t* ctx, uint32_t sgpr, uint32_t count)
{
    for (uint32_t i = 0; i < count && sgpr + i < 128; ++i)
        if (ctx->lgkm_pending && ctx->sgpr_lgkm[sgpr + i])
            wait_lgkm(ctx);
}

void tx_vm_load(tx_context_t* ctx, uint32_t vgpr, uint32_t count)
{
    ctx->vm_issued++;

    for (uint32_t i = 0; i < count && vgpr + i < 256; ++i)
        ctx->vgpr_vm[vgpr + i] = ctx->vm_issued;
}

void tx_vm_store(tx_context_t* ctx)
{
    ctx->vm_issued++;
    ctx->vm_last_store = ctx->vm_issued;
}

void tx_wait_lgkm(tx_context_t* ctx)
{
    wait_lgkm(ctx);
}

void tx_smem_load(tx_context_t* ctx, uint32_t sgpr, uint32_t count)
{
    for (uint32_t i = 0; i < count && sgpr + i < 128; ++i)
        ctx->sgpr_lgkm[sgpr + i] = true;

    ctx->lgkm_pending = true;
}

void tx_join(tx_context_t* ctx)
{
    ctx->vm_barrier = ctx->vm_issued;
}

void tx_wait_all(tx_context_t* ctx)
{
    if (ctx->vm_done < ctx->vm_issued || ctx->lgkm_pending)
    {
        wait(ctx, 0, 0);
        ctx->vm_done = ctx->vm_issued;
        memset(ctx->sgpr_lgkm, 0, sizeof(ctx->sgpr_lgkm));
        ctx->lgkm_pending = false;
    }
}

uint32_t tx_scratch_v(tx_context_t* ctx, uint32_t count, uint32_t align)
{
    uint32_t at = ctx->scratch_next;

    if (align > 1)
        at = (at + align - 1) / align * align;

    if (at + count > TX_SCRATCH_VGPRS)
    {
        tx_fail(ctx, TRANSLATE_LIMIT, "out of scratch VGPRs");
        return ctx->scratch_vgpr;
    }

    ctx->scratch_next = at + count;
    return ctx->scratch_vgpr + at;
}

uint32_t tx_scratch_s(tx_context_t* ctx)
{
    if (ctx->scratch_sgpr_next >= TX_SCRATCH_SGPRS)
    {
        tx_fail(ctx, TRANSLATE_LIMIT, "out of scratch SGPRs");
        return ctx->scratch_sgpr;
    }

    return ctx->scratch_sgpr + ctx->scratch_sgpr_next++;
}

void tx_mov_v(tx_context_t* ctx, uint32_t dst, tx_value_t src)
{
    tx_use(ctx, src.operand);
    tx_def_v(ctx, dst, 1);
    gcn_vop1(&ctx->code, GCN_V_MOV_B32, (uint8_t)dst, src.operand, src.literal);
}

tx_value_t tx_in_vgpr(tx_context_t* ctx, tx_value_t value)
{
    if (gcn_is_vgpr(value.operand))
        return value;

    const uint32_t v = tx_scratch_v(ctx, 1, 1);

    tx_mov_v(ctx, v, value);
    return tx_value_t{ tx_vgpr_operand(v), 0 };
}

static bool commutative(uint32_t op2)
{
    switch (op2)
    {
    case GCN_V_ADD_F32:
    case GCN_V_MUL_F32:
    case GCN_V_MIN_F32:
    case GCN_V_MAX_F32:
    case GCN_V_MIN_I32:
    case GCN_V_MAX_I32:
    case GCN_V_MIN_U32:
    case GCN_V_MAX_U32:
    case GCN_V_AND_B32:
    case GCN_V_OR_B32:
    case GCN_V_XOR_B32:
    case GCN_V_ADD_I32:
    case GCN_V_MUL_I32_I24:
    case GCN_V_MUL_U32_U24:
    case GCN_V_MUL_LEGACY_F32:
        return true;
    default:
        return false;
    }
}

static int32_t reversed(uint32_t op2)
{
    switch (op2)
    {
    case GCN_V_SUB_F32:
        return GCN_V_SUBREV_F32;
    case GCN_V_SUBREV_F32:
        return GCN_V_SUB_F32;
    case GCN_V_SUB_I32:
        return GCN_V_SUBREV_I32;
    case GCN_V_SUBREV_I32:
        return GCN_V_SUB_I32;
    case GCN_V_LSHR_B32:
        return GCN_V_LSHRREV_B32;
    case GCN_V_LSHRREV_B32:
        return GCN_V_LSHR_B32;
    case GCN_V_ASHR_I32:
        return GCN_V_ASHRREV_I32;
    case GCN_V_ASHRREV_I32:
        return GCN_V_ASHR_I32;
    case GCN_V_LSHL_B32:
        return GCN_V_LSHLREV_B32;
    case GCN_V_LSHLREV_B32:
        return GCN_V_LSHL_B32;
    default:
        return commutative(op2) ? (int32_t)op2 : -1;
    }
}

static void legalize_vop3(tx_context_t* ctx, tx_value_t* src, uint32_t count, uint16_t reserved)
{
    uint16_t seen = reserved;

    for (uint32_t i = 0; i < count; ++i)
    {
        if (src[i].operand == GCN_LITERAL)
            src[i] = tx_in_vgpr(ctx, src[i]);
        else if (is_sgpr(src[i].operand))
        {
            if (seen == TX_NONE)
                seen = src[i].operand;
            else if (seen != src[i].operand)
                src[i] = tx_in_vgpr(ctx, src[i]);
        }
    }
}

static void emit_vop3(tx_context_t* ctx, uint16_t op3, uint32_t dst, const tx_value_t* src, uint32_t count, uint8_t neg, uint8_t abs, bool clamp)
{
    gcn_vop3_args_t args = {};

    args.op = op3;
    args.vdst = (uint8_t)dst;
    args.src0 = count > 0 ? src[0].operand : (uint16_t)0;
    args.src1 = count > 1 ? src[1].operand : (uint16_t)0;
    args.src2 = count > 2 ? src[2].operand : (uint16_t)0;
    args.neg = neg;
    args.abs = abs;
    args.clamp = clamp;

    if (gcn_vop3_has_sdst(op3))
    {
        args.sdst = (uint8_t)GCN_VCC_LO;
        args.abs = 0;
        args.clamp = false;
    }

    gcn_vop3(&ctx->code, &args);
}

void tx_valu(tx_context_t* ctx, uint16_t op3, uint32_t dst, const tx_value_t* in, uint32_t count, uint8_t neg, uint8_t abs, bool clamp)
{
    tx_value_t src[3] = {};

    for (uint32_t i = 0; i < count && i < 3; ++i)
        src[i] = in[i];

    const bool modifiers = neg || abs || clamp;
    const bool vop1 = op3 >= GCN_VOP3_FROM_VOP1;
    const bool vop2 = op3 >= GCN_VOP3_FROM_VOP2 && op3 < GCN_V_MAD_LEGACY_F32;

    if (op3 == GCN_V_MAD_F32 && !modifiers)
    {
        if (src[2].operand == GCN_LITERAL && gcn_is_vgpr(src[1].operand) && gcn_is_vgpr(src[0].operand))
        {
            tx_use(ctx, src[0].operand);
            tx_use(ctx, src[1].operand);
            tx_def_v(ctx, dst, 1);
            gcn_vop2_constant(&ctx->code, GCN_V_MADAK_F32, (uint8_t)dst, src[0].operand, (uint8_t)(src[1].operand - GCN_VGPR_BASE), src[2].literal);
            return;
        }

        for (uint32_t k = 0; k < 2; ++k)
            if (src[k].operand == GCN_LITERAL && gcn_is_vgpr(src[1 - k].operand) && gcn_is_vgpr(src[2].operand))
            {
                tx_use(ctx, src[1 - k].operand);
                tx_use(ctx, src[2].operand);
                tx_def_v(ctx, dst, 1);
                gcn_vop2_constant(&ctx->code, GCN_V_MADMK_F32, (uint8_t)dst, src[1 - k].operand, (uint8_t)(src[2].operand - GCN_VGPR_BASE), src[k].literal);
                return;
            }
    }

    if (vop1 && !modifiers)
    {
        tx_use(ctx, src[0].operand);
        tx_def_v(ctx, dst, 1);
        gcn_vop1(&ctx->code, (gcn_vop1_t)(op3 - GCN_VOP3_FROM_VOP1), (uint8_t)dst, src[0].operand, src[0].literal);
        return;
    }

    if (vop2 && !modifiers)
    {
        uint32_t op2 = op3 - GCN_VOP3_FROM_VOP2;

        if (!gcn_is_vgpr(src[1].operand) && gcn_is_vgpr(src[0].operand))
        {
            const int32_t other = reversed(op2);

            if (other >= 0)
            {
                const tx_value_t t = src[0];

                src[0] = src[1];
                src[1] = t;
                op2 = (uint32_t)other;
            }
        }

        if (!gcn_is_vgpr(src[1].operand))
            src[1] = tx_in_vgpr(ctx, src[1]);

        tx_use(ctx, src[0].operand);
        tx_use(ctx, src[1].operand);
        tx_def_v(ctx, dst, 1);
        gcn_vop2(&ctx->code, (gcn_vop2_t)op2, (uint8_t)dst, src[0].operand, (uint8_t)(src[1].operand - GCN_VGPR_BASE), src[0].literal);
        return;
    }

    legalize_vop3(ctx, src, count, gcn_vop3_has_sdst(op3) ? (uint16_t)GCN_VCC_LO : TX_NONE);

    for (uint32_t i = 0; i < count; ++i)
        tx_use(ctx, src[i].operand);

    tx_def_v(ctx, dst, 1);
    emit_vop3(ctx, op3, dst, src, count, neg, abs, clamp);
}

static uint8_t swap_condition(uint8_t type, uint8_t condition)
{
    if (type >= GCN_CMP_I32)
    {
        switch (condition)
        {
        case GCN_ICMP_LT:
            return GCN_ICMP_GT;
        case GCN_ICMP_GT:
            return GCN_ICMP_LT;
        case GCN_ICMP_LE:
            return GCN_ICMP_GE;
        case GCN_ICMP_GE:
            return GCN_ICMP_LE;
        default:
            return condition;
        }
    }

    switch (condition)
    {
    case GCN_FCMP_LT:
        return GCN_FCMP_GT;
    case GCN_FCMP_GT:
        return GCN_FCMP_LT;
    case GCN_FCMP_LE:
        return GCN_FCMP_GE;
    case GCN_FCMP_GE:
        return GCN_FCMP_LE;
    case GCN_FCMP_NGE:
        return GCN_FCMP_NLE;
    case GCN_FCMP_NLE:
        return GCN_FCMP_NGE;
    case GCN_FCMP_NGT:
        return GCN_FCMP_NLT;
    case GCN_FCMP_NLT:
        return GCN_FCMP_NGT;
    default:
        return condition;
    }
}

void tx_vcmp(tx_context_t* ctx, uint8_t type, uint8_t condition, tx_value_t a, tx_value_t b, uint8_t neg, uint8_t abs)
{
    if (!neg && !abs)
    {
        if (!gcn_is_vgpr(b.operand) && gcn_is_vgpr(a.operand))
        {
            const tx_value_t t = a;

            a = b;
            b = t;
            condition = swap_condition(type, condition);
        }

        if (gcn_is_vgpr(b.operand))
        {
            tx_use(ctx, a.operand);
            tx_use(ctx, b.operand);
            gcn_vopc_e32(&ctx->code, gcn_vopc((gcn_vopc_type_t)type, condition), a.operand, (uint8_t)(b.operand - GCN_VGPR_BASE), a.literal);
            return;
        }
    }

    tx_value_t src[2] = { a, b };

    legalize_vop3(ctx, src, 2, TX_NONE);
    tx_use(ctx, src[0].operand);
    tx_use(ctx, src[1].operand);
    emit_vop3(ctx, gcn_vopc((gcn_vopc_type_t)type, condition), GCN_VCC_LO, src, 2, neg, abs, false);
}

void tx_select(tx_context_t* ctx, uint32_t dst, tx_value_t if_false, tx_value_t if_true)
{
    if (tx_is_scalar_operand(if_false.operand))
        if_false = tx_in_vgpr(ctx, if_false);

    if (tx_is_scalar_operand(if_true.operand))
        if_true = tx_in_vgpr(ctx, if_true);

    tx_use(ctx, if_false.operand);
    tx_use(ctx, if_true.operand);
    tx_def_v(ctx, dst, 1);

    if (gcn_is_vgpr(if_true.operand))
    {
        gcn_vop2(&ctx->code, GCN_V_CNDMASK_B32, (uint8_t)dst, if_false.operand, (uint8_t)(if_true.operand - GCN_VGPR_BASE));
        return;
    }

    gcn_vop3a(&ctx->code, GCN_VOP3_FROM_VOP2 + GCN_V_CNDMASK_B32, (uint8_t)dst, if_false.operand, if_true.operand, GCN_VCC_LO);
}

static void smem(tx_context_t* ctx, gcn_smrd_t op, uint32_t sdst, uint32_t sbase, uint32_t offset_dwords, uint32_t count, uint32_t base_count)
{
    tx_use_range(ctx, gcn_s(sbase), base_count);
    tx_def_s(ctx, sdst, count);

    if (offset_dwords <= 255)
        gcn_smrd(&ctx->code, op, (uint8_t)sdst, (uint8_t)sbase, (uint8_t)offset_dwords);
    else
        gcn_smrd_literal(&ctx->code, op, (uint8_t)sdst, (uint8_t)sbase, offset_dwords);

    tx_smem_load(ctx, sdst, count);
}

uint8_t tx_resident(tx_context_t* ctx, const tx_resource_t* r)
{
    if (!r->on_demand)
        return r->sgpr;

    const bool texture = r->kind == TX_RES_TEXTURE || r->kind == TX_RES_UAV;
    const uint8_t window = r->kind == TX_RES_SAMPLER ? ctx->sampler_window_sgpr : ctx->resource_window_sgpr;

    tx_s_load(ctx, texture ? GCN_S_LOAD_DWORDX8 : GCN_S_LOAD_DWORDX4, window, r->base_sgpr, r->load_offset, texture ? 8u : 4u);

    return window;
}

void tx_s_load(tx_context_t* ctx, gcn_smrd_t op, uint32_t sdst, uint32_t sbase, uint32_t offset_dwords, uint32_t count)
{
    smem(ctx, op, sdst, sbase, offset_dwords, count, 2);
}

void tx_s_buffer_load(tx_context_t* ctx, gcn_smrd_t op, uint32_t sdst, uint32_t sbase, uint32_t offset_dwords, uint32_t count)
{
    smem(ctx, op, sdst, sbase, offset_dwords, count, 4);
}

void tx_endpgm(tx_context_t* ctx)
{
    for (uint32_t i = 0; i < ctx->options->endpgm_padding; ++i)
        gcn_sopp(&ctx->code, GCN_S_NOP, 0);

    gcn_sopp(&ctx->code, GCN_S_ENDPGM, 0);
}
