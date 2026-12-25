#include "SHARED/shader/gcn.hpp"

#include <string.h>

void gcn_code_init(gcn_code_t* code, uint32_t* words, uint32_t capacity)
{
    code->words = words;
    code->capacity = words ? capacity : 0;
    code->count = 0;
    code->overflow = false;
    code->invalid = false;
}

bool gcn_code_ok(const gcn_code_t* code)
{
    return !code->overflow && !code->invalid;
}

void gcn_emit_word(gcn_code_t* code, uint32_t word)
{
    if (code->count < code->capacity)
        code->words[code->count] = word;
    else
        code->overflow = true;

    if (code->count != UINT32_MAX)
        code->count++;
}

uint16_t gcn_constant(uint32_t bits)
{
    const int32_t value = (int32_t)bits;

    if (value >= 0 && value <= 64)
        return (uint16_t)(GCN_ZERO + value);

    if (value < 0 && value >= -16)
        return (uint16_t)(192 - value);

    switch (bits)
    {
    case 0x3F000000u:
        return GCN_FLOAT_HALF;
    case 0xBF000000u:
        return GCN_FLOAT_NEG_HALF;
    case 0x3F800000u:
        return GCN_FLOAT_ONE;
    case 0xBF800000u:
        return GCN_FLOAT_NEG_ONE;
    case 0x40000000u:
        return GCN_FLOAT_TWO;
    case 0xC0000000u:
        return GCN_FLOAT_NEG_TWO;
    case 0x40800000u:
        return GCN_FLOAT_FOUR;
    case 0xC0800000u:
        return GCN_FLOAT_NEG_FOUR;
    default:
        return GCN_LITERAL;
    }
}

bool gcn_is_vgpr(uint16_t operand)
{
    return operand >= GCN_VGPR_BASE && operand < GCN_VGPR_BASE + GCN_VGPR_COUNT;
}

static bool scalar_source_ok(uint16_t operand)
{
    return operand < GCN_VGPR_BASE && operand != GCN_LDS_DIRECT;
}

static bool vector_source_ok(uint16_t operand)
{
    return operand < GCN_VGPR_BASE + GCN_VGPR_COUNT;
}

static bool scalar_dest_ok(uint8_t sdst)
{
    return sdst < 128;
}

static void flag(gcn_code_t* code, bool bad)
{
    if (bad)
        code->invalid = true;
}

void gcn_sop1(gcn_code_t* code, gcn_sop1_t op, uint8_t sdst, uint16_t ssrc0, uint32_t literal)
{
    flag(code, !scalar_dest_ok(sdst) || !scalar_source_ok(ssrc0));
    gcn_emit_word(code, 0xBE800000u | ((uint32_t)(sdst & 0x7F) << 16) | ((uint32_t)op << 8) | (uint32_t)(ssrc0 & 0xFF));

    if (ssrc0 == GCN_LITERAL)
        gcn_emit_word(code, literal);
}

void gcn_sop2(gcn_code_t* code, gcn_sop2_t op, uint8_t sdst, uint16_t ssrc0, uint16_t ssrc1, uint32_t literal)
{
    flag(code, op > 0x5F || !scalar_dest_ok(sdst) || !scalar_source_ok(ssrc0) || !scalar_source_ok(ssrc1));
    gcn_emit_word(code, 0x80000000u | ((uint32_t)(op & 0x7F) << 23) | ((uint32_t)(sdst & 0x7F) << 16) | ((uint32_t)(ssrc1 & 0xFF) << 8) |
                            (uint32_t)(ssrc0 & 0xFF));

    if (ssrc0 == GCN_LITERAL || ssrc1 == GCN_LITERAL)
        gcn_emit_word(code, literal);
}

void gcn_sopp(gcn_code_t* code, gcn_sopp_t op, uint16_t simm16)
{
    flag(code, op > 0x7F);
    gcn_emit_word(code, 0xBF800000u | ((uint32_t)(op & 0x7F) << 16) | simm16);
}

static bool is_branch(uint32_t op)
{
    return op == GCN_S_BRANCH || (op >= GCN_S_CBRANCH_SCC0 && op <= GCN_S_CBRANCH_EXECNZ) ||
           (op >= GCN_S_CBRANCH_CDBGSYS && op <= GCN_S_CBRANCH_CDBGSYS_AND_USER);
}

uint32_t gcn_branch(gcn_code_t* code, gcn_sopp_t op)
{
    const uint32_t at = code->count;

    flag(code, !is_branch(op));
    gcn_sopp(code, op, 0);
    return at;
}

bool gcn_patch_branch(gcn_code_t* code, uint32_t branch, uint32_t target)
{
    if (branch >= code->count || branch >= code->capacity)
        return false;

    const uint32_t word = code->words[branch];

    if ((word >> 23) != 0x17F || !is_branch((word >> 16) & 0x7F))
        return false;

    const int64_t delta = (int64_t)target - (int64_t)branch - 1;

    if (delta < INT16_MIN || delta > INT16_MAX)
        return false;

    code->words[branch] = (word & 0xFFFF0000u) | ((uint32_t)delta & 0xFFFFu);
    return true;
}

static void smrd(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, bool imm, uint8_t offset)
{
    flag(code, op > 0x1F || !scalar_dest_ok(sdst) || (sbase & 1) || sbase > 127);
    gcn_emit_word(code, 0xC0000000u | ((uint32_t)(op & 0x1F) << 22) | ((uint32_t)(sdst & 0x7F) << 15) | ((uint32_t)((sbase >> 1) & 0x3F) << 9) |
                            (imm ? 0x100u : 0u) | offset);
}

void gcn_smrd(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, uint8_t offset_dwords)
{
    smrd(code, op, sdst, sbase, true, offset_dwords);
}

void gcn_smrd_literal(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, uint32_t offset_dwords)
{
    smrd(code, op, sdst, sbase, false, (uint8_t)GCN_LITERAL);
    gcn_emit_word(code, offset_dwords);
}

void gcn_vop1(gcn_code_t* code, gcn_vop1_t op, uint8_t vdst, uint16_t src0, uint32_t literal)
{
    flag(code, !vector_source_ok(src0));
    gcn_emit_word(code, 0x7E000000u | ((uint32_t)vdst << 17) | ((uint32_t)op << 9) | (uint32_t)(src0 & 0x1FF));

    if (src0 == GCN_LITERAL)
        gcn_emit_word(code, literal);
}

static bool takes_constant(gcn_vop2_t op)
{
    return op == GCN_V_MADMK_F32 || op == GCN_V_MADAK_F32;
}

static void vop2_word(gcn_code_t* code, gcn_vop2_t op, uint8_t vdst, uint16_t src0, uint8_t vsrc1)
{
    flag(code, op > 0x3D || !vector_source_ok(src0));
    gcn_emit_word(code, ((uint32_t)(op & 0x3F) << 25) | ((uint32_t)vdst << 17) | ((uint32_t)vsrc1 << 9) | (uint32_t)(src0 & 0x1FF));
}

void gcn_vop2(gcn_code_t* code, gcn_vop2_t op, uint8_t vdst, uint16_t src0, uint8_t vsrc1, uint32_t literal)
{
    if (takes_constant(op))
    {
        gcn_vop2_constant(code, op, vdst, src0, vsrc1, literal);
        return;
    }

    vop2_word(code, op, vdst, src0, vsrc1);

    if (src0 == GCN_LITERAL)
        gcn_emit_word(code, literal);
}

void gcn_vop2_constant(gcn_code_t* code, gcn_vop2_t op, uint8_t vdst, uint16_t src0, uint8_t vsrc1, uint32_t constant)
{
    flag(code, !takes_constant(op) || src0 == GCN_LITERAL);
    vop2_word(code, op, vdst, src0, vsrc1);
    gcn_emit_word(code, constant);
}

void gcn_vopc_e32(gcn_code_t* code, uint8_t op, uint16_t src0, uint8_t vsrc1, uint32_t literal)
{
    flag(code, !vector_source_ok(src0));
    gcn_emit_word(code, 0x7C000000u | ((uint32_t)op << 17) | ((uint32_t)vsrc1 << 9) | (uint32_t)(src0 & 0x1FF));

    if (src0 == GCN_LITERAL)
        gcn_emit_word(code, literal);
}

bool gcn_vop3_has_sdst(uint16_t op)
{
    switch (op)
    {
    case GCN_VOP3_FROM_VOP2 + GCN_V_ADD_I32:
    case GCN_VOP3_FROM_VOP2 + GCN_V_SUB_I32:
    case GCN_VOP3_FROM_VOP2 + GCN_V_SUBREV_I32:
    case GCN_VOP3_FROM_VOP2 + GCN_V_ADDC_U32:
    case GCN_VOP3_FROM_VOP2 + GCN_V_SUBB_U32:
    case GCN_VOP3_FROM_VOP2 + GCN_V_SUBBREV_U32:
    case GCN_V_DIV_SCALE_F32:
    case GCN_V_DIV_SCALE_F64:
    case GCN_V_MAD_U64_U32:
    case GCN_V_MAD_I64_I32:
        return true;
    default:
        return false;
    }
}

static bool vop3_source_ok(uint16_t operand)
{
    return vector_source_ok(operand) && operand != GCN_LITERAL;
}

void gcn_vop3(gcn_code_t* code, const gcn_vop3_args_t* args)
{
    const uint32_t op = args->op;
    bool bad = op > 0x1FF || !vop3_source_ok(args->src0) || !vop3_source_ok(args->src1) || !vop3_source_ok(args->src2) || args->omod > 3 ||
               args->neg > 7;
    uint32_t first = 0xD0000000u | ((op & 0x1FF) << 17) | args->vdst;

    if (gcn_vop3_has_sdst(args->op))
    {
        bad = bad || args->abs || args->clamp || !scalar_dest_ok(args->sdst);
        first |= (uint32_t)(args->sdst & 0x7F) << 8;
    }
    else
    {
        bad = bad || args->sdst || args->abs > 7;
        first |= ((uint32_t)(args->abs & 7) << 8) | (args->clamp ? 0x800u : 0u);
    }

    flag(code, bad);
    gcn_emit_word(code, first);
    gcn_emit_word(code, (uint32_t)(args->src0 & 0x1FF) | ((uint32_t)(args->src1 & 0x1FF) << 9) | ((uint32_t)(args->src2 & 0x1FF) << 18) |
                            ((uint32_t)(args->omod & 3) << 27) | ((uint32_t)(args->neg & 7) << 29));
}

void gcn_vop3a(gcn_code_t* code, uint16_t op, uint8_t vdst, uint16_t src0, uint16_t src1, uint16_t src2)
{
    gcn_vop3_args_t args = {};

    args.op = op;
    args.vdst = vdst;
    args.src0 = src0;
    args.src1 = src1;
    args.src2 = src2;
    flag(code, gcn_vop3_has_sdst(op));
    gcn_vop3(code, &args);
}

void gcn_vintrp(gcn_code_t* code, gcn_vintrp_t op, uint8_t vdst, uint8_t vsrc, uint8_t attribute, uint8_t channel)
{
    flag(code, op > GCN_V_INTERP_MOV_F32 || attribute > 63 || channel > 3 || (op == GCN_V_INTERP_MOV_F32 && vsrc > GCN_INTERP_P0));
    gcn_emit_word(code, 0xC8000000u | ((uint32_t)vdst << 18) | ((uint32_t)(op & 3) << 16) | ((uint32_t)(attribute & 0x3F) << 10) |
                            ((uint32_t)(channel & 3) << 8) | vsrc);
}

void gcn_ds(gcn_code_t* code, gcn_ds_t op, uint8_t vdst, uint8_t addr, uint8_t data0, uint8_t data1, uint8_t offset0, uint8_t offset1, bool gds)
{
    gcn_emit_word(code, 0xD8000000u | ((uint32_t)op << 18) | (gds ? 0x20000u : 0u) | ((uint32_t)offset1 << 8) | offset0);
    gcn_emit_word(code, ((uint32_t)vdst << 24) | ((uint32_t)data1 << 16) | ((uint32_t)data0 << 8) | addr);
}

static bool buffer_ok(const gcn_buffer_t* args)
{
    return args->offset < 4096 && (args->srsrc & 3) == 0 && args->srsrc < 128 && args->soffset < GCN_LITERAL &&
           args->soffset != GCN_LDS_DIRECT;
}

static uint32_t buffer_second(const gcn_buffer_t* args)
{
    return ((uint32_t)(args->soffset & 0xFF) << 24) | (args->tfe ? 0x800000u : 0u) | (args->slc ? 0x400000u : 0u) |
           ((uint32_t)((args->srsrc >> 2) & 0x1F) << 16) | ((uint32_t)args->vdata << 8) | args->vaddr;
}

static uint32_t buffer_flags(const gcn_buffer_t* args)
{
    return (args->addr64 ? 0x8000u : 0u) | (args->glc ? 0x4000u : 0u) | (args->idxen ? 0x2000u : 0u) | (args->offen ? 0x1000u : 0u) |
           (uint32_t)(args->offset & 0xFFF);
}

void gcn_mubuf(gcn_code_t* code, gcn_mubuf_t op, const gcn_buffer_t* args)
{
    flag(code, op > 0x7F || !buffer_ok(args) || args->dfmt || args->nfmt);
    gcn_emit_word(code, 0xE0000000u | ((uint32_t)(op & 0x7F) << 18) | (args->lds ? 0x10000u : 0u) | buffer_flags(args));
    gcn_emit_word(code, buffer_second(args));
}

void gcn_mimg(gcn_code_t* code, gcn_mimg_t op, const gcn_image_t* args)
{
    flag(code, op > 0x7F || args->dmask > 15 || (args->srsrc & 3) || args->srsrc > 127 || (args->ssamp & 3) || args->ssamp > 127);
    gcn_emit_word(code, 0xF0000000u | (args->slc ? 0x2000000u : 0u) | ((uint32_t)(op & 0x7F) << 18) | (args->lwe ? 0x20000u : 0u) |
                            (args->tfe ? 0x10000u : 0u) | (args->r128 ? 0x8000u : 0u) | (args->da ? 0x4000u : 0u) | (args->glc ? 0x2000u : 0u) |
                            (args->unorm ? 0x1000u : 0u) | ((uint32_t)(args->dmask & 0xF) << 8));
    gcn_emit_word(code, ((uint32_t)((args->ssamp >> 2) & 0x1F) << 21) | ((uint32_t)((args->srsrc >> 2) & 0x1F) << 16) | ((uint32_t)args->vdata << 8) |
                            args->vaddr);
}

void gcn_exp(gcn_code_t* code, const gcn_export_t* args)
{
    flag(code, args->target > 63 || args->enable > 15);
    gcn_emit_word(code, 0xF8000000u | (args->valid_mask ? 0x1000u : 0u) | (args->done ? 0x800u : 0u) | (args->compressed ? 0x400u : 0u) |
                            ((uint32_t)(args->target & 0x3F) << 4) | (uint32_t)(args->enable & 0xF));
    gcn_emit_word(code, (uint32_t)args->vsrc[0] | ((uint32_t)args->vsrc[1] << 8) | ((uint32_t)args->vsrc[2] << 16) | ((uint32_t)args->vsrc[3] << 24));
}
