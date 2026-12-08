#include "SHARED/shader/dxbc.hpp"
#include "SHARED/memory/arena.hpp"
#include "SHARED/core/bytes.hpp"

#include <stdlib.h>
#include <string.h>

static constexpr uint32_t CONTAINER_HEADER = 32;
static constexpr uint32_t CHUNK_HEADER = 8;
static constexpr uint32_t MAGIC_DXBC = dxbc_tag("DXBC");
static constexpr uint32_t MAGIC_RD11 = dxbc_tag("RD11");
static constexpr uint32_t OPERAND_INDEX_MAX = 3;
static constexpr uint32_t OPERAND_NESTING_MAX = 4;
static constexpr uint32_t EXTENDED_SAMPLE_CONTROLS = 1;
static constexpr uint32_t EXTENDED_RESOURCE_DIMENSION = 2;
static constexpr uint32_t EXTENDED_RETURN_TYPE = 3;
static constexpr uint32_t EXTENDED_OPERAND_MODIFIER = 1;

static const dxbc_opcode_info_t OPCODES[DXBC_OPCODE_COUNT] = {
    { "add", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "and", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "break", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "breakc", DXBC_LAYOUT_OPERANDS, 0, false, true },
    { "call", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "callc", DXBC_LAYOUT_OPERANDS, 0, false, true },
    { "case", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "continue", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "continuec", DXBC_LAYOUT_OPERANDS, 0, false, true },
    { "cut", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "default", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deriv_rtx", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deriv_rty", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "discard", DXBC_LAYOUT_OPERANDS, 0, false, true },
    { "div", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dp2", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dp3", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dp4", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "else", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "emit", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "emitthencut", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "endif", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "endloop", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "endswitch", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "eq", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "exp", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "frc", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ftoi", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ftou", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ge", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "iadd", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "if", DXBC_LAYOUT_OPERANDS, 0, false, true },
    { "ieq", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ige", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ilt", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imad", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imul", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ine", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ineg", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ishl", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ishr", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "itof", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "label", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ldms", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "log", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "loop", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "lt", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "mad", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "min", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "max", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "customdata", DXBC_LAYOUT_CUSTOMDATA, 0, true, false },
    { "mov", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "movc", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "mul", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ne", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "nop", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "not", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "or", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "resinfo", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ret", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "retc", DXBC_LAYOUT_OPERANDS, 0, false, true },
    { "round_ne", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "round_ni", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "round_pi", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "round_z", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "rsq", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_c", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_c_lz", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_l", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_d", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_b", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sqrt", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "switch", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sincos", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "udiv", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ult", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "uge", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "umul", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "umad", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "umax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "umin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ushr", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "utof", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "xor", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dcl_resource", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_constantbuffer", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_sampler", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_indexrange", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_outputtopology", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_inputprimitive", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_maxout", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "dcl_input", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_input_sgv", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_input_siv", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_input_ps", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_input_ps_sgv", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_input_ps_siv", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_output", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_output_sgv", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_output_siv", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_temps", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "dcl_indexableTemp", DXBC_LAYOUT_DWORDS, 3, true, false },
    { "dcl_globalFlags", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { nullptr, DXBC_LAYOUT_RAW, 0, false, false },
    { "lod", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "samplepos", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sampleinfo", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { nullptr, DXBC_LAYOUT_RAW, 0, false, false },
    { "hs_decls", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "hs_control_point_phase", DXBC_LAYOUT_CONTROLS, 0, false, false },
    { "hs_fork_phase", DXBC_LAYOUT_CONTROLS, 0, false, false },
    { "hs_join_phase", DXBC_LAYOUT_CONTROLS, 0, false, false },
    { "emit_stream", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "cut_stream", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "emitthencut_stream", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "fcall", DXBC_LAYOUT_DWORD_OPERANDS, 1, false, false },
    { "bufinfo", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deriv_rtx_coarse", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deriv_rtx_fine", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deriv_rty_coarse", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deriv_rty_fine", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4_c", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4_po", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4_po_c", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "rcp", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "f32tof16", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "f16tof32", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "uaddc", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "usubb", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "countbits", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "firstbit_hi", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "firstbit_lo", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "firstbit_shi", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ubfe", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ibfe", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "bfi", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "bfrev", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "swapc", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dcl_stream", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_function_body", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "dcl_function_table", DXBC_LAYOUT_RAW, 0, true, false },
    { "dcl_interface", DXBC_LAYOUT_RAW, 0, true, false },
    { "dcl_input_control_point_count", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_output_control_point_count", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_tessellator_domain", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_tessellator_partitioning", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_tessellator_output_primitive", DXBC_LAYOUT_CONTROLS, 0, true, false },
    { "dcl_hs_max_tessfactor", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "dcl_hs_fork_phase_instance_count", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "dcl_hs_join_phase_instance_count", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "dcl_thread_group", DXBC_LAYOUT_DWORDS, 3, true, false },
    { "dcl_uav_typed", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_uav_raw", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_uav_structured", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_tgsm_raw", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "dcl_tgsm_structured", DXBC_LAYOUT_OPERAND_DWORDS, 2, true, false },
    { "dcl_resource_raw", DXBC_LAYOUT_OPERAND, 0, true, false },
    { "dcl_resource_structured", DXBC_LAYOUT_OPERAND_DWORDS, 1, true, false },
    { "ld_uav_typed", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "store_uav_typed", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld_raw", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "store_raw", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld_structured", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "store_structured", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_and", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_or", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_xor", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_cmp_store", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_iadd", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_imax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_imin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_umax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "atomic_umin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_alloc", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_consume", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_iadd", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_and", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_or", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_xor", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_exch", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_cmp_exch", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_imax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_imin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_umax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "imm_atomic_umin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sync", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dadd", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dmax", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dmin", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dmul", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "deq", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dge", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dlt", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dne", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dmov", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dmovc", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dtof", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ftod", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "eval_snapped", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "eval_sample_index", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "eval_centroid", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dcl_gsinstances", DXBC_LAYOUT_DWORDS, 1, true, false },
    { "abort", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "debug_break", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { nullptr, DXBC_LAYOUT_RAW, 0, false, false },
    { "ddiv", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dfma", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "drcp", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "msad", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dtoi", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "dtou", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "itod", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "utod", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { nullptr, DXBC_LAYOUT_RAW, 0, false, false },
    { "gather4_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4_c_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4_po_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "gather4_po_c_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ldms_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld_uav_typed_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld_raw_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "ld_structured_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_l_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_c_lz_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_cl_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_b_cl_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_d_cl_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "sample_c_cl_s", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { "check_access_fully_mapped", DXBC_LAYOUT_OPERANDS, 0, false, false },
    { nullptr, DXBC_LAYOUT_RAW, 0, false, false },
};

static const char* const OPERAND_PREFIXES[DXBC_OPERAND_TYPE_COUNT] = {
    "r", "v", "o", "x", "l", "d", "s", "t", "cb", "icb", "label", "vPrim", "oDepth", "null", "rasterizer", "oMask", "m", "fb", "ft",
    "fp", "fi", "fo", "vOutputControlPointID", "vForkInstanceID", "vJoinInstanceID", "vicp", "vocp", "vpc", "vDomain", "this", "u",
    "g", "vThreadID", "vThreadGroupID", "vThreadIDInGroup", "vCoverage", "vThreadIDInGroupFlattened", "vGSInstanceID", "oDepthGE",
    "oDepthLE", "vCycleCounter", "oStencilRef", "vInnerCoverage",
};

const dxbc_opcode_info_t* dxbc_opcode_info(uint32_t opcode)
{
    if (opcode >= DXBC_OPCODE_COUNT || !OPCODES[opcode].name)
        return nullptr;

    return &OPCODES[opcode];
}

const char* dxbc_opcode_name(uint32_t opcode)
{
    const dxbc_opcode_info_t* const info = dxbc_opcode_info(opcode);

    return info ? info->name : "unknown";
}

const char* dxbc_operand_prefix(uint32_t type)
{
    return type < DXBC_OPERAND_TYPE_COUNT ? OPERAND_PREFIXES[type] : "?";
}

static uint16_t read16(const uint8_t* at)
{
    uint16_t value;

    memcpy(&value, at, sizeof(value));

    return value;
}

static bool fits(uint32_t size, uint32_t offset, uint64_t length)
{
    return offset <= size && length <= (uint64_t)(size - offset);
}

static const char* chunk_string(const uint8_t* data, uint32_t size, uint32_t offset)
{
    if (offset >= size)
        return nullptr;

    return memchr(data + offset, 0, size - offset) ? (const char*)(data + offset) : nullptr;
}

bool dxbc_parse_container(const void* data, size_t size, dxbc_container_t* out)
{
    memset(out, 0, sizeof(*out));

    const uint8_t* const bytes = (const uint8_t*)data;

    if (!bytes || size < CONTAINER_HEADER || read_u32(bytes) != MAGIC_DXBC)
        return false;

    const uint32_t total = read_u32(bytes + 24);
    const uint32_t count = read_u32(bytes + 28);

    if (total < CONTAINER_HEADER || total > size || count > DXBC_CHUNKS_MAX || !fits(total, CONTAINER_HEADER, (uint64_t)count * 4))
        return false;

    for (uint32_t i = 0; i < count; ++i)
    {
        const uint32_t at = read_u32(bytes + CONTAINER_HEADER + 4 * i);

        if (!fits(total, at, CHUNK_HEADER))
            return false;

        const uint32_t length = read_u32(bytes + at + 4);

        if (!fits(total, at + CHUNK_HEADER, length))
            return false;

        out->chunks[i].tag = read_u32(bytes + at);
        out->chunks[i].data = bytes + at + CHUNK_HEADER;
        out->chunks[i].size = length;
    }

    out->data = bytes;
    out->size = total;
    out->chunk_count = count;

    return true;
}

const dxbc_chunk_t* dxbc_find_chunk(const dxbc_container_t* container, uint32_t tag)
{
    for (uint32_t i = 0; i < container->chunk_count; ++i)
        if (container->chunks[i].tag == tag)
            return &container->chunks[i];

    return nullptr;
}

const dxbc_chunk_t* dxbc_find_code(const dxbc_container_t* container)
{
    const dxbc_chunk_t* const extended = dxbc_find_chunk(container, DXBC_TAG_SHEX);

    return extended ? extended : dxbc_find_chunk(container, DXBC_TAG_SHDR);
}

bool dxbc_parse_signature(const dxbc_chunk_t* chunk, dxbc_signature_t* out)
{
    memset(out, 0, sizeof(*out));

    if (!chunk || chunk->size < 8)
        return false;

    uint32_t stride = 24;
    uint32_t base = 0;
    bool streams = false;
    bool precision = false;

    if (chunk->tag == DXBC_TAG_OSG5)
    {
        stride = 28;
        base = 4;
        streams = true;
    }
    else if (chunk->tag == DXBC_TAG_ISG1 || chunk->tag == DXBC_TAG_OSG1 || chunk->tag == DXBC_TAG_PSG1)
    {
        stride = 32;
        base = 4;
        streams = true;
        precision = true;
    }

    const uint32_t count = read_u32(chunk->data);
    const uint32_t first = read_u32(chunk->data + 4);

    if (count > DXBC_SIGNATURE_MAX || !fits(chunk->size, first, (uint64_t)count * stride))
        return false;

    for (uint32_t i = 0; i < count; ++i)
    {
        const uint8_t* const entry = chunk->data + first + stride * i;
        dxbc_signature_element_t* const element = &out->elements[i];

        element->stream = streams ? read_u32(entry) : 0;
        element->semantic = chunk_string(chunk->data, chunk->size, read_u32(entry + base));
        element->semantic_index = read_u32(entry + base + 4);
        element->system_value = read_u32(entry + base + 8);
        element->component_type = read_u32(entry + base + 12);
        element->register_index = read_u32(entry + base + 16);
        element->mask = entry[base + 20];
        element->used_mask = entry[base + 21];
        element->min_precision = precision ? read_u32(entry + base + 24) : 0;

        if (!element->semantic)
            return false;
    }

    out->count = count;

    return true;
}

bool dxbc_parse_stat(const dxbc_chunk_t* chunk, dxbc_stat_t* out)
{
    memset(out, 0, sizeof(*out));

    if (!chunk || chunk->size % 4)
        return false;

    const uint32_t count = chunk->size / 4;

    out->count = count < DXBC_STAT_MAX ? count : DXBC_STAT_MAX;

    for (uint32_t i = 0; i < out->count; ++i)
        out->values[i] = read_u32(chunk->data + 4 * i);

    return true;
}

bool dxbc_parse_rdef(const dxbc_chunk_t* chunk, dxbc_rdef_t* out)
{
    memset(out, 0, sizeof(*out));

    if (!chunk || chunk->size < 28)
        return false;

    const uint8_t* const data = chunk->data;
    const uint32_t version = read_u32(data + 16);

    out->data = data;
    out->size = chunk->size;
    out->buffer_count = read_u32(data);
    out->buffer_offset = read_u32(data + 4);
    out->binding_count = read_u32(data + 8);
    out->binding_offset = read_u32(data + 12);
    out->minor = (uint8_t)(version & 0xFF);
    out->major = (uint8_t)((version >> 8) & 0xFF);
    out->program_type = (uint16_t)(version >> 16);
    out->flags = read_u32(data + 20);
    out->creator = chunk_string(data, chunk->size, read_u32(data + 24));
    out->binding_stride = 32;
    out->variable_stride = out->major >= 5 ? 40 : 24;
    out->type_stride = out->major >= 5 ? 36 : 16;

    if (out->major >= 5 && chunk->size >= 56 && read_u32(data + 28) == MAGIC_RD11)
    {
        out->binding_stride = read_u32(data + 40);
        out->variable_stride = read_u32(data + 44);
        out->type_stride = read_u32(data + 48);
    }

    if (out->binding_stride < 32 || out->variable_stride < 24 || out->type_stride < 16)
        return false;

    return fits(chunk->size, out->buffer_offset, (uint64_t)out->buffer_count * 24) && fits(chunk->size, out->binding_offset, (uint64_t)out->binding_count * out->binding_stride);
}

bool dxbc_rdef_binding(const dxbc_rdef_t* rdef, uint32_t index, dxbc_binding_t* out)
{
    memset(out, 0, sizeof(*out));

    if (index >= rdef->binding_count)
        return false;

    const uint8_t* const entry = rdef->data + rdef->binding_offset + rdef->binding_stride * index;

    out->name = chunk_string(rdef->data, rdef->size, read_u32(entry));
    out->type = read_u32(entry + 4);
    out->return_type = read_u32(entry + 8);
    out->dimension = read_u32(entry + 12);
    out->samples = read_u32(entry + 16);
    out->bind_point = read_u32(entry + 20);
    out->bind_count = read_u32(entry + 24);
    out->flags = read_u32(entry + 28);

    if (rdef->binding_stride >= 40)
    {
        out->space = read_u32(entry + 32);
        out->id = read_u32(entry + 36);
    }

    return out->name != nullptr;
}

bool dxbc_rdef_cbuffer(const dxbc_rdef_t* rdef, uint32_t index, dxbc_cbuffer_t* out)
{
    memset(out, 0, sizeof(*out));

    if (index >= rdef->buffer_count)
        return false;

    const uint8_t* const entry = rdef->data + rdef->buffer_offset + 24 * index;

    out->name = chunk_string(rdef->data, rdef->size, read_u32(entry));
    out->variable_count = read_u32(entry + 4);
    out->variable_offset = read_u32(entry + 8);
    out->size = read_u32(entry + 12);
    out->flags = read_u32(entry + 16);
    out->type = read_u32(entry + 20);

    return out->name && fits(rdef->size, out->variable_offset, (uint64_t)out->variable_count * rdef->variable_stride);
}

bool dxbc_rdef_variable(const dxbc_rdef_t* rdef, const dxbc_cbuffer_t* buffer, uint32_t index, dxbc_variable_t* out)
{
    memset(out, 0, sizeof(*out));

    if (index >= buffer->variable_count)
        return false;

    const uint8_t* const entry = rdef->data + buffer->variable_offset + rdef->variable_stride * index;

    out->name = chunk_string(rdef->data, rdef->size, read_u32(entry));
    out->offset = read_u32(entry + 4);
    out->size = read_u32(entry + 8);
    out->flags = read_u32(entry + 12);
    out->type_offset = read_u32(entry + 16);
    out->default_offset = read_u32(entry + 20);

    return out->name != nullptr;
}

bool dxbc_rdef_type(const dxbc_rdef_t* rdef, uint32_t offset, dxbc_type_t* out)
{
    memset(out, 0, sizeof(*out));

    if (!fits(rdef->size, offset, rdef->type_stride))
        return false;

    const uint8_t* const entry = rdef->data + offset;

    out->type_class = read16(entry);
    out->type = read16(entry + 2);
    out->rows = read16(entry + 4);
    out->columns = read16(entry + 6);
    out->elements = read16(entry + 8);
    out->members = read16(entry + 10);
    out->member_offset = read_u32(entry + 12);

    if (rdef->type_stride >= 36)
    {
        const uint32_t name = read_u32(entry + 32);

        out->name = name ? chunk_string(rdef->data, rdef->size, name) : nullptr;
    }

    return !out->members || fits(rdef->size, out->member_offset, (uint64_t)out->members * 12u);
}

bool dxbc_rdef_member(const dxbc_rdef_t* rdef, const dxbc_type_t* type, uint32_t index, dxbc_member_t* out)
{
    memset(out, 0, sizeof(*out));

    if (index >= type->members)
        return false;

    const uint8_t* const entry = rdef->data + type->member_offset + 12 * index;

    out->name = chunk_string(rdef->data, rdef->size, read_u32(entry));
    out->type_offset = read_u32(entry + 4);
    out->offset = read_u32(entry + 8);

    return out->name != nullptr;
}

struct decoder_t
{
    dxbc_program_t* program;
    bool            fill;
    uint32_t        instructions;
    uint32_t        operands;
    uint32_t        relatives;
    const char*     error;
    uint32_t        error_offset;
};

static bool decode_fail(decoder_t* decoder, uint32_t offset, const char* reason)
{
    if (!decoder->error)
    {
        decoder->error = reason;
        decoder->error_offset = offset;
    }

    return false;
}

static bool decode_operand(decoder_t* decoder, uint32_t* at, uint32_t end, dxbc_operand_t* out, uint32_t depth);

static bool decode_index(decoder_t* decoder, uint32_t* at, uint32_t end, dxbc_operand_t* out, uint32_t dimension, uint32_t depth)
{
    const uint32_t* const tokens = decoder->program->tokens;
    const uint32_t repr = out->index_repr[dimension];
    uint64_t value = 0;

    if (repr == 0 || repr == 3)
    {
        if (*at + 1 > end)
            return decode_fail(decoder, *at, "an operand index runs past the instruction");

        value = tokens[(*at)++];
    }
    else if (repr == 1 || repr == 4)
    {
        if (*at + 2 > end)
            return decode_fail(decoder, *at, "an operand index runs past the instruction");

        value = ((uint64_t)tokens[*at] << 32) | tokens[*at + 1];
        *at += 2;
    }
    else if (repr != 2)
    {
        return decode_fail(decoder, *at, "an operand index has an unknown representation");
    }

    out->index[dimension] = value;
    out->relative[dimension] = DXBC_INDEX_NONE;

    if (repr == 2 || repr == 3 || repr == 4)
    {
        if (depth >= OPERAND_NESTING_MAX)
            return decode_fail(decoder, *at, "relative addressing is nested too deeply");

        dxbc_operand_t nested;

        if (!decode_operand(decoder, at, end, &nested, depth + 1))
            return false;

        const uint32_t slot = decoder->relatives++;

        if (decoder->fill)
            decoder->program->relatives[slot] = nested;

        out->relative[dimension] = slot;
    }

    return true;
}

static bool decode_operand(decoder_t* decoder, uint32_t* at, uint32_t end, dxbc_operand_t* out, uint32_t depth)
{
    const uint32_t* const tokens = decoder->program->tokens;

    memset(out, 0, sizeof(*out));
    out->relative[0] = out->relative[1] = out->relative[2] = DXBC_INDEX_NONE;

    if (*at >= end)
        return decode_fail(decoder, *at, "an operand runs past the instruction");

    const uint32_t token = tokens[(*at)++];
    const uint32_t count = token & 3;

    out->type = (uint8_t)((token >> 12) & 0xFF);
    out->dimension = (uint8_t)((token >> 20) & 3);
    out->swizzle[0] = 0;
    out->swizzle[1] = 1;
    out->swizzle[2] = 2;
    out->swizzle[3] = 3;

    if (count == 3)
        return decode_fail(decoder, *at - 1, "an operand has an N-component layout");

    if (count == 0)
    {
        out->components = 0;
        out->mask = 0;
    }
    else if (count == 1)
    {
        out->components = 1;
        out->selection = DXBC_SELECT_SCALAR;
        out->mask = 1;
        out->swizzle[1] = out->swizzle[2] = out->swizzle[3] = 0;
    }
    else
    {
        out->components = 4;
        out->selection = (uint8_t)((token >> 2) & 3);

        if (out->selection == DXBC_SELECT_MASK)
        {
            out->mask = (uint8_t)((token >> 4) & 0xF);
        }
        else if (out->selection == DXBC_SELECT_SWIZZLE)
        {
            out->mask = 0xF;

            for (uint32_t i = 0; i < 4; ++i)
                out->swizzle[i] = (uint8_t)((token >> (4 + 2 * i)) & 3);
        }
        else if (out->selection == DXBC_SELECT_SCALAR)
        {
            out->mask = 0xF;
            out->swizzle[0] = out->swizzle[1] = out->swizzle[2] = out->swizzle[3] = (uint8_t)((token >> 4) & 3);
        }
        else
        {
            return decode_fail(decoder, *at - 1, "an operand has an unknown selection mode");
        }
    }

    bool extended = (token & 0x80000000u) != 0;

    while (extended)
    {
        if (*at >= end)
            return decode_fail(decoder, *at, "an extended operand token runs past the instruction");

        const uint32_t ext = tokens[(*at)++];

        if ((ext & 0x3F) == EXTENDED_OPERAND_MODIFIER)
        {
            out->modifier = (uint8_t)((ext >> 6) & 0xFF);
            out->min_precision = (uint8_t)((ext >> 14) & 7);
            out->nonuniform = (uint8_t)((ext >> 17) & 1);
        }

        extended = (ext & 0x80000000u) != 0;
    }

    if (out->type == DXBC_OPERAND_IMMEDIATE32 || out->type == DXBC_OPERAND_IMMEDIATE64)
    {
        const uint32_t values = out->type == DXBC_OPERAND_IMMEDIATE32 ? (out->components == 4 ? 4u : 1u) : (out->components == 4 ? 4u : 2u);

        if (*at + values > end)
            return decode_fail(decoder, *at, "an immediate runs past the instruction");

        for (uint32_t i = 0; i < values; ++i)
            out->values[i] = tokens[*at + i];

        out->value_count = (uint8_t)values;
        *at += values;
    }

    if (out->dimension > OPERAND_INDEX_MAX)
        return decode_fail(decoder, *at, "an operand has too many indices");

    for (uint32_t d = 0; d < out->dimension; ++d)
    {
        out->index_repr[d] = (uint8_t)((token >> (22 + 3 * d)) & 7);

        if (!decode_index(decoder, at, end, out, d, depth))
            return false;
    }

    return true;
}

static void read_extended(dxbc_instruction_t* instruction, uint32_t ext)
{
    switch (ext & 0x3F)
    {
    case EXTENDED_SAMPLE_CONTROLS:
        instruction->has_offsets = 1;

        for (uint32_t c = 0; c < 3; ++c)
        {
            const uint32_t nibble = (ext >> (9 + 4 * c)) & 0xF;

            instruction->offsets[c] = (int8_t)(nibble >= 8 ? (int)nibble - 16 : (int)nibble);
        }
        break;
    case EXTENDED_RESOURCE_DIMENSION:
        instruction->has_resource_dimension = 1;
        instruction->resource_dimension = (uint8_t)((ext >> 6) & 0x1F);
        instruction->resource_stride = (uint16_t)((ext >> 11) & 0xFFF);
        break;
    case EXTENDED_RETURN_TYPE:
        instruction->has_return_type = 1;

        for (uint32_t c = 0; c < 4; ++c)
            instruction->return_type[c] = (uint8_t)((ext >> (6 + 4 * c)) & 0xF);
        break;
    default:
        break;
    }
}

static bool decode_operands(decoder_t* decoder, uint32_t* at, uint32_t end, dxbc_instruction_t* instruction, uint32_t limit)
{
    while (*at < end && instruction->operand_count < limit)
    {
        if (decoder->program->tokens[*at] == 0 && *at + 1 == end && instruction->operand_count)
        {
            ++*at;
            break;
        }

        dxbc_operand_t operand;

        if (!decode_operand(decoder, at, end, &operand, 0))
            return false;

        const uint32_t slot = decoder->operands++;

        if (decoder->fill)
            decoder->program->operands[slot] = operand;

        if (instruction->operand_count == 0)
            instruction->operand_first = slot;

        if (instruction->operand_count == 0xFF)
            return decode_fail(decoder, *at, "an instruction has too many operands");

        ++instruction->operand_count;
    }

    return true;
}

static bool decode_extra(decoder_t* decoder, uint32_t* at, uint32_t end, dxbc_instruction_t* instruction, uint32_t count)
{
    const uint32_t* const tokens = decoder->program->tokens;

    if (*at + count > end || count > 4)
        return decode_fail(decoder, *at, "a declaration is shorter than its layout");

    for (uint32_t i = 0; i < count; ++i)
        instruction->extra[i] = tokens[*at + i];

    instruction->extra_count = (uint8_t)count;
    *at += count;

    return true;
}

static bool decode_instruction(decoder_t* decoder, uint32_t* position, dxbc_instruction_t* instruction)
{
    const dxbc_program_t* const program = decoder->program;
    const uint32_t* const tokens = program->tokens;
    const uint32_t start = *position;
    const uint32_t token = tokens[start];
    const uint32_t opcode = token & 0x7FF;
    const dxbc_opcode_info_t* const info = dxbc_opcode_info(opcode);

    memset(instruction, 0, sizeof(*instruction));
    instruction->opcode = (uint16_t)opcode;
    instruction->token_offset = start;
    instruction->controls = (token >> 11) & 0x1FFF;

    if (!info)
        return decode_fail(decoder, start, "unknown opcode");

    uint32_t length = (token >> 24) & 0x7F;

    if (info->layout == DXBC_LAYOUT_CUSTOMDATA || (length == 0 && info->layout == DXBC_LAYOUT_RAW))
    {
        if (start + 2 > program->token_count)
            return decode_fail(decoder, start, "a block length runs past the program");

        length = tokens[start + 1];

        if (length < 2 || length > program->token_count - start)
            return decode_fail(decoder, start, "a block has a bad length");

        instruction->length = length;
        instruction->controls = token >> 11;
        instruction->data = tokens + start + 2;
        instruction->data_count = length - 2;
        *position = start + length;

        return true;
    }

    if (length == 0 || length > program->token_count - start)
        return decode_fail(decoder, start, "an instruction has a bad length");

    const uint32_t end = start + length;
    uint32_t at = start + 1;

    instruction->length = length;

    if (!info->declaration)
    {
        instruction->saturate = (uint8_t)((token >> 13) & 1);
        instruction->test_nonzero = (uint8_t)((token >> 18) & 1);
        instruction->precise_mask = (uint8_t)((token >> 19) & 0xF);
    }

    bool extended = (token & 0x80000000u) != 0;

    while (extended)
    {
        if (at >= end)
            return decode_fail(decoder, at, "an extended opcode token runs past the instruction");

        const uint32_t ext = tokens[at++];

        read_extended(instruction, ext);
        extended = (ext & 0x80000000u) != 0;
    }

    bool ok = true;

    switch (info->layout)
    {
    case DXBC_LAYOUT_OPERANDS:
        ok = decode_operands(decoder, &at, end, instruction, 0xFF);
        break;
    case DXBC_LAYOUT_CONTROLS:
        break;
    case DXBC_LAYOUT_DWORDS:
        ok = decode_extra(decoder, &at, end, instruction, info->extra);
        break;
    case DXBC_LAYOUT_OPERAND:
        ok = decode_operands(decoder, &at, end, instruction, 1);
        break;
    case DXBC_LAYOUT_OPERAND_DWORDS:
        ok = decode_operands(decoder, &at, end, instruction, 1) && decode_extra(decoder, &at, end, instruction, info->extra);
        break;
    case DXBC_LAYOUT_DWORD_OPERANDS:
        ok = decode_extra(decoder, &at, end, instruction, info->extra) && decode_operands(decoder, &at, end, instruction, 0xFF);
        break;
    case DXBC_LAYOUT_RAW:
        instruction->data = tokens + at;
        instruction->data_count = end - at;
        at = end;
        break;
    default:
        ok = decode_fail(decoder, start, "unknown layout");
        break;
    }

    if (!ok)
        return false;

    if (at != end)
        return decode_fail(decoder, at, "an instruction has trailing tokens");

    *position = end;

    return true;
}

static bool decode_pass(decoder_t* decoder)
{
    const dxbc_program_t* const program = decoder->program;
    uint32_t position = 2;

    decoder->instructions = 0;
    decoder->operands = 0;
    decoder->relatives = 0;

    while (position < program->token_count)
    {
        dxbc_instruction_t instruction;

        if (!decode_instruction(decoder, &position, &instruction))
            return false;

        if (decoder->fill)
            decoder->program->instructions[decoder->instructions] = instruction;

        ++decoder->instructions;
    }

    return true;
}

bool dxbc_decode_program(const dxbc_chunk_t* chunk, dxbc_program_t* out)
{
    memset(out, 0, sizeof(*out));
    out->error_offset = DXBC_INDEX_NONE;

    if (!chunk || chunk->size < 8 || chunk->size % 4 || ((uintptr_t)chunk->data & 3))
    {
        out->error = "the code chunk is too short or misaligned";
        return false;
    }

    const uint32_t* const tokens = (const uint32_t*)chunk->data;
    const uint32_t version = tokens[0];
    const uint32_t declared = tokens[1];

    if (declared < 2 || declared > chunk->size / 4)
    {
        out->error = "the code chunk has a bad length";
        return false;
    }

    out->stage = (uint8_t)(version >> 16);
    out->major = (uint8_t)((version >> 4) & 0xF);
    out->minor = (uint8_t)(version & 0xF);
    out->tokens = tokens;
    out->token_count = declared;

    decoder_t decoder;

    memset(&decoder, 0, sizeof(decoder));
    decoder.program = out;

    if (!decode_pass(&decoder))
    {
        out->error = decoder.error;
        out->error_offset = decoder.error_offset;
        return false;
    }

    out->instructions = (dxbc_instruction_t*)codx_calloc(decoder.instructions ? decoder.instructions : 1, sizeof(dxbc_instruction_t));
    out->operands = (dxbc_operand_t*)codx_calloc(decoder.operands ? decoder.operands : 1, sizeof(dxbc_operand_t));
    out->relatives = (dxbc_operand_t*)codx_calloc(decoder.relatives ? decoder.relatives : 1, sizeof(dxbc_operand_t));

    if (!out->instructions || !out->operands || !out->relatives)
    {
        dxbc_free_program(out);
        out->error = "out of memory";
        return false;
    }

    decoder.fill = true;

    if (!decode_pass(&decoder))
    {
        dxbc_free_program(out);
        out->error = decoder.error;
        out->error_offset = decoder.error_offset;
        return false;
    }

    out->instruction_count = decoder.instructions;
    out->operand_count = decoder.operands;
    out->relative_count = decoder.relatives;

    return true;
}

void dxbc_free_program(dxbc_program_t* program)
{
    codx_free(program->instructions);
    codx_free(program->operands);
    codx_free(program->relatives);

    program->instructions = nullptr;
    program->operands = nullptr;
    program->relatives = nullptr;
    program->instruction_count = 0;
    program->operand_count = 0;
    program->relative_count = 0;
}

const dxbc_operand_t* dxbc_instruction_operand(const dxbc_program_t* program, const dxbc_instruction_t* instruction, uint32_t index)
{
    if (index >= instruction->operand_count)
        return nullptr;

    return &program->operands[instruction->operand_first + index];
}
