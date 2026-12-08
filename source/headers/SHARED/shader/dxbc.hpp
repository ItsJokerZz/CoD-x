#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr uint32_t DXBC_CHUNKS_MAX = 32;
inline constexpr uint32_t DXBC_SIGNATURE_MAX = 64;
inline constexpr uint32_t DXBC_STAT_MAX = 64;
inline constexpr uint32_t DXBC_OPCODE_COUNT = 236;
inline constexpr uint32_t DXBC_INDEX_NONE = 0xFFFFFFFFu;

constexpr uint32_t dxbc_tag(const char (&text)[5])
{
    return (uint32_t)(uint8_t)text[0] | ((uint32_t)(uint8_t)text[1] << 8) | ((uint32_t)(uint8_t)text[2] << 16) | ((uint32_t)(uint8_t)text[3] << 24);
}

inline constexpr uint32_t DXBC_TAG_RDEF = dxbc_tag("RDEF");
inline constexpr uint32_t DXBC_TAG_ISGN = dxbc_tag("ISGN");
inline constexpr uint32_t DXBC_TAG_ISG1 = dxbc_tag("ISG1");
inline constexpr uint32_t DXBC_TAG_OSGN = dxbc_tag("OSGN");
inline constexpr uint32_t DXBC_TAG_OSG5 = dxbc_tag("OSG5");
inline constexpr uint32_t DXBC_TAG_OSG1 = dxbc_tag("OSG1");
inline constexpr uint32_t DXBC_TAG_PCSG = dxbc_tag("PCSG");
inline constexpr uint32_t DXBC_TAG_PSG1 = dxbc_tag("PSG1");
inline constexpr uint32_t DXBC_TAG_SHDR = dxbc_tag("SHDR");
inline constexpr uint32_t DXBC_TAG_SHEX = dxbc_tag("SHEX");
inline constexpr uint32_t DXBC_TAG_STAT = dxbc_tag("STAT");

enum dxbc_stage_t : uint8_t
{
    DXBC_STAGE_PS = 0,
    DXBC_STAGE_VS = 1,
    DXBC_STAGE_GS = 2,
    DXBC_STAGE_HS = 3,
    DXBC_STAGE_DS = 4,
    DXBC_STAGE_CS = 5
};

enum dxbc_opcode_t : uint16_t
{
    DXBC_OP_ADD = 0,
    DXBC_OP_AND = 1,
    DXBC_OP_BREAK = 2,
    DXBC_OP_BREAKC = 3,
    DXBC_OP_CALL = 4,
    DXBC_OP_CALLC = 5,
    DXBC_OP_CASE = 6,
    DXBC_OP_CONTINUE = 7,
    DXBC_OP_CONTINUEC = 8,
    DXBC_OP_CUT = 9,
    DXBC_OP_DEFAULT = 10,
    DXBC_OP_DERIV_RTX = 11,
    DXBC_OP_DERIV_RTY = 12,
    DXBC_OP_DISCARD = 13,
    DXBC_OP_DIV = 14,
    DXBC_OP_DP2 = 15,
    DXBC_OP_DP3 = 16,
    DXBC_OP_DP4 = 17,
    DXBC_OP_ELSE = 18,
    DXBC_OP_EMIT = 19,
    DXBC_OP_EMITTHENCUT = 20,
    DXBC_OP_ENDIF = 21,
    DXBC_OP_ENDLOOP = 22,
    DXBC_OP_ENDSWITCH = 23,
    DXBC_OP_EQ = 24,
    DXBC_OP_EXP = 25,
    DXBC_OP_FRC = 26,
    DXBC_OP_FTOI = 27,
    DXBC_OP_FTOU = 28,
    DXBC_OP_GE = 29,
    DXBC_OP_IADD = 30,
    DXBC_OP_IF = 31,
    DXBC_OP_IEQ = 32,
    DXBC_OP_IGE = 33,
    DXBC_OP_ILT = 34,
    DXBC_OP_IMAD = 35,
    DXBC_OP_IMAX = 36,
    DXBC_OP_IMIN = 37,
    DXBC_OP_IMUL = 38,
    DXBC_OP_INE = 39,
    DXBC_OP_INEG = 40,
    DXBC_OP_ISHL = 41,
    DXBC_OP_ISHR = 42,
    DXBC_OP_ITOF = 43,
    DXBC_OP_LABEL = 44,
    DXBC_OP_LD = 45,
    DXBC_OP_LD_MS = 46,
    DXBC_OP_LOG = 47,
    DXBC_OP_LOOP = 48,
    DXBC_OP_LT = 49,
    DXBC_OP_MAD = 50,
    DXBC_OP_MIN = 51,
    DXBC_OP_MAX = 52,
    DXBC_OP_CUSTOMDATA = 53,
    DXBC_OP_MOV = 54,
    DXBC_OP_MOVC = 55,
    DXBC_OP_MUL = 56,
    DXBC_OP_NE = 57,
    DXBC_OP_NOP = 58,
    DXBC_OP_NOT = 59,
    DXBC_OP_OR = 60,
    DXBC_OP_RESINFO = 61,
    DXBC_OP_RET = 62,
    DXBC_OP_RETC = 63,
    DXBC_OP_ROUND_NE = 64,
    DXBC_OP_ROUND_NI = 65,
    DXBC_OP_ROUND_PI = 66,
    DXBC_OP_ROUND_Z = 67,
    DXBC_OP_RSQ = 68,
    DXBC_OP_SAMPLE = 69,
    DXBC_OP_SAMPLE_C = 70,
    DXBC_OP_SAMPLE_C_LZ = 71,
    DXBC_OP_SAMPLE_L = 72,
    DXBC_OP_SAMPLE_D = 73,
    DXBC_OP_SAMPLE_B = 74,
    DXBC_OP_SQRT = 75,
    DXBC_OP_SWITCH = 76,
    DXBC_OP_SINCOS = 77,
    DXBC_OP_UDIV = 78,
    DXBC_OP_ULT = 79,
    DXBC_OP_UGE = 80,
    DXBC_OP_UMUL = 81,
    DXBC_OP_UMAD = 82,
    DXBC_OP_UMAX = 83,
    DXBC_OP_UMIN = 84,
    DXBC_OP_USHR = 85,
    DXBC_OP_UTOF = 86,
    DXBC_OP_XOR = 87,
    DXBC_OP_DCL_RESOURCE = 88,
    DXBC_OP_DCL_CONSTANT_BUFFER = 89,
    DXBC_OP_DCL_SAMPLER = 90,
    DXBC_OP_DCL_INDEX_RANGE = 91,
    DXBC_OP_DCL_GS_OUTPUT_TOPOLOGY = 92,
    DXBC_OP_DCL_GS_INPUT_PRIMITIVE = 93,
    DXBC_OP_DCL_MAX_OUTPUT_VERTEX_COUNT = 94,
    DXBC_OP_DCL_INPUT = 95,
    DXBC_OP_DCL_INPUT_SGV = 96,
    DXBC_OP_DCL_INPUT_SIV = 97,
    DXBC_OP_DCL_INPUT_PS = 98,
    DXBC_OP_DCL_INPUT_PS_SGV = 99,
    DXBC_OP_DCL_INPUT_PS_SIV = 100,
    DXBC_OP_DCL_OUTPUT = 101,
    DXBC_OP_DCL_OUTPUT_SGV = 102,
    DXBC_OP_DCL_OUTPUT_SIV = 103,
    DXBC_OP_DCL_TEMPS = 104,
    DXBC_OP_DCL_INDEXABLE_TEMP = 105,
    DXBC_OP_DCL_GLOBAL_FLAGS = 106,
    DXBC_OP_LOD = 108,
    DXBC_OP_GATHER4 = 109,
    DXBC_OP_SAMPLE_POS = 110,
    DXBC_OP_SAMPLE_INFO = 111,
    DXBC_OP_HS_DECLS = 113,
    DXBC_OP_HS_CONTROL_POINT_PHASE = 114,
    DXBC_OP_HS_FORK_PHASE = 115,
    DXBC_OP_HS_JOIN_PHASE = 116,
    DXBC_OP_EMIT_STREAM = 117,
    DXBC_OP_CUT_STREAM = 118,
    DXBC_OP_EMITTHENCUT_STREAM = 119,
    DXBC_OP_INTERFACE_CALL = 120,
    DXBC_OP_BUFINFO = 121,
    DXBC_OP_DERIV_RTX_COARSE = 122,
    DXBC_OP_DERIV_RTX_FINE = 123,
    DXBC_OP_DERIV_RTY_COARSE = 124,
    DXBC_OP_DERIV_RTY_FINE = 125,
    DXBC_OP_GATHER4_C = 126,
    DXBC_OP_GATHER4_PO = 127,
    DXBC_OP_GATHER4_PO_C = 128,
    DXBC_OP_RCP = 129,
    DXBC_OP_F32TOF16 = 130,
    DXBC_OP_F16TOF32 = 131,
    DXBC_OP_UADDC = 132,
    DXBC_OP_USUBB = 133,
    DXBC_OP_COUNTBITS = 134,
    DXBC_OP_FIRSTBIT_HI = 135,
    DXBC_OP_FIRSTBIT_LO = 136,
    DXBC_OP_FIRSTBIT_SHI = 137,
    DXBC_OP_UBFE = 138,
    DXBC_OP_IBFE = 139,
    DXBC_OP_BFI = 140,
    DXBC_OP_BFREV = 141,
    DXBC_OP_SWAPC = 142,
    DXBC_OP_DCL_STREAM = 143,
    DXBC_OP_DCL_FUNCTION_BODY = 144,
    DXBC_OP_DCL_FUNCTION_TABLE = 145,
    DXBC_OP_DCL_INTERFACE = 146,
    DXBC_OP_DCL_INPUT_CONTROL_POINT_COUNT = 147,
    DXBC_OP_DCL_OUTPUT_CONTROL_POINT_COUNT = 148,
    DXBC_OP_DCL_TESS_DOMAIN = 149,
    DXBC_OP_DCL_TESS_PARTITIONING = 150,
    DXBC_OP_DCL_TESS_OUTPUT_PRIMITIVE = 151,
    DXBC_OP_DCL_HS_MAX_TESSFACTOR = 152,
    DXBC_OP_DCL_HS_FORK_PHASE_INSTANCE_COUNT = 153,
    DXBC_OP_DCL_HS_JOIN_PHASE_INSTANCE_COUNT = 154,
    DXBC_OP_DCL_THREAD_GROUP = 155,
    DXBC_OP_DCL_UAV_TYPED = 156,
    DXBC_OP_DCL_UAV_RAW = 157,
    DXBC_OP_DCL_UAV_STRUCTURED = 158,
    DXBC_OP_DCL_TGSM_RAW = 159,
    DXBC_OP_DCL_TGSM_STRUCTURED = 160,
    DXBC_OP_DCL_RESOURCE_RAW = 161,
    DXBC_OP_DCL_RESOURCE_STRUCTURED = 162,
    DXBC_OP_LD_UAV_TYPED = 163,
    DXBC_OP_STORE_UAV_TYPED = 164,
    DXBC_OP_LD_RAW = 165,
    DXBC_OP_STORE_RAW = 166,
    DXBC_OP_LD_STRUCTURED = 167,
    DXBC_OP_STORE_STRUCTURED = 168,
    DXBC_OP_ATOMIC_AND = 169,
    DXBC_OP_ATOMIC_OR = 170,
    DXBC_OP_ATOMIC_XOR = 171,
    DXBC_OP_ATOMIC_CMP_STORE = 172,
    DXBC_OP_ATOMIC_IADD = 173,
    DXBC_OP_ATOMIC_IMAX = 174,
    DXBC_OP_ATOMIC_IMIN = 175,
    DXBC_OP_ATOMIC_UMAX = 176,
    DXBC_OP_ATOMIC_UMIN = 177,
    DXBC_OP_IMM_ATOMIC_ALLOC = 178,
    DXBC_OP_IMM_ATOMIC_CONSUME = 179,
    DXBC_OP_IMM_ATOMIC_IADD = 180,
    DXBC_OP_IMM_ATOMIC_AND = 181,
    DXBC_OP_IMM_ATOMIC_OR = 182,
    DXBC_OP_IMM_ATOMIC_XOR = 183,
    DXBC_OP_IMM_ATOMIC_EXCH = 184,
    DXBC_OP_IMM_ATOMIC_CMP_EXCH = 185,
    DXBC_OP_IMM_ATOMIC_IMAX = 186,
    DXBC_OP_IMM_ATOMIC_IMIN = 187,
    DXBC_OP_IMM_ATOMIC_UMAX = 188,
    DXBC_OP_IMM_ATOMIC_UMIN = 189,
    DXBC_OP_SYNC = 190,
    DXBC_OP_DADD = 191,
    DXBC_OP_DMAX = 192,
    DXBC_OP_DMIN = 193,
    DXBC_OP_DMUL = 194,
    DXBC_OP_DEQ = 195,
    DXBC_OP_DGE = 196,
    DXBC_OP_DLT = 197,
    DXBC_OP_DNE = 198,
    DXBC_OP_DMOV = 199,
    DXBC_OP_DMOVC = 200,
    DXBC_OP_DTOF = 201,
    DXBC_OP_FTOD = 202,
    DXBC_OP_EVAL_SNAPPED = 203,
    DXBC_OP_EVAL_SAMPLE_INDEX = 204,
    DXBC_OP_EVAL_CENTROID = 205,
    DXBC_OP_DCL_GS_INSTANCE_COUNT = 206,
    DXBC_OP_ABORT = 207,
    DXBC_OP_DEBUG_BREAK = 208,
    DXBC_OP_DDIV = 210,
    DXBC_OP_DFMA = 211,
    DXBC_OP_DRCP = 212,
    DXBC_OP_MSAD = 213,
    DXBC_OP_DTOI = 214,
    DXBC_OP_DTOU = 215,
    DXBC_OP_ITOD = 216,
    DXBC_OP_UTOD = 217,
    DXBC_OP_GATHER4_FEEDBACK = 219,
    DXBC_OP_GATHER4_C_FEEDBACK = 220,
    DXBC_OP_GATHER4_PO_FEEDBACK = 221,
    DXBC_OP_GATHER4_PO_C_FEEDBACK = 222,
    DXBC_OP_LD_FEEDBACK = 223,
    DXBC_OP_LD_MS_FEEDBACK = 224,
    DXBC_OP_LD_UAV_TYPED_FEEDBACK = 225,
    DXBC_OP_LD_RAW_FEEDBACK = 226,
    DXBC_OP_LD_STRUCTURED_FEEDBACK = 227,
    DXBC_OP_SAMPLE_L_FEEDBACK = 228,
    DXBC_OP_SAMPLE_C_LZ_FEEDBACK = 229,
    DXBC_OP_SAMPLE_CLAMP_FEEDBACK = 230,
    DXBC_OP_SAMPLE_B_CLAMP_FEEDBACK = 231,
    DXBC_OP_SAMPLE_D_CLAMP_FEEDBACK = 232,
    DXBC_OP_SAMPLE_C_CLAMP_FEEDBACK = 233,
    DXBC_OP_CHECK_ACCESS_FULLY_MAPPED = 234
};

enum dxbc_operand_type_t : uint8_t
{
    DXBC_OPERAND_TEMP = 0,
    DXBC_OPERAND_INPUT = 1,
    DXBC_OPERAND_OUTPUT = 2,
    DXBC_OPERAND_INDEXABLE_TEMP = 3,
    DXBC_OPERAND_IMMEDIATE32 = 4,
    DXBC_OPERAND_IMMEDIATE64 = 5,
    DXBC_OPERAND_SAMPLER = 6,
    DXBC_OPERAND_RESOURCE = 7,
    DXBC_OPERAND_CONSTANT_BUFFER = 8,
    DXBC_OPERAND_IMMEDIATE_CONSTANT_BUFFER = 9,
    DXBC_OPERAND_LABEL = 10,
    DXBC_OPERAND_INPUT_PRIMITIVE_ID = 11,
    DXBC_OPERAND_OUTPUT_DEPTH = 12,
    DXBC_OPERAND_NULL = 13,
    DXBC_OPERAND_RASTERIZER = 14,
    DXBC_OPERAND_OUTPUT_COVERAGE_MASK = 15,
    DXBC_OPERAND_STREAM = 16,
    DXBC_OPERAND_FUNCTION_BODY = 17,
    DXBC_OPERAND_FUNCTION_TABLE = 18,
    DXBC_OPERAND_INTERFACE = 19,
    DXBC_OPERAND_FUNCTION_INPUT = 20,
    DXBC_OPERAND_FUNCTION_OUTPUT = 21,
    DXBC_OPERAND_OUTPUT_CONTROL_POINT_ID = 22,
    DXBC_OPERAND_INPUT_FORK_INSTANCE_ID = 23,
    DXBC_OPERAND_INPUT_JOIN_INSTANCE_ID = 24,
    DXBC_OPERAND_INPUT_CONTROL_POINT = 25,
    DXBC_OPERAND_OUTPUT_CONTROL_POINT = 26,
    DXBC_OPERAND_INPUT_PATCH_CONSTANT = 27,
    DXBC_OPERAND_INPUT_DOMAIN_POINT = 28,
    DXBC_OPERAND_THIS_POINTER = 29,
    DXBC_OPERAND_UAV = 30,
    DXBC_OPERAND_TGSM = 31,
    DXBC_OPERAND_INPUT_THREAD_ID = 32,
    DXBC_OPERAND_INPUT_THREAD_GROUP_ID = 33,
    DXBC_OPERAND_INPUT_THREAD_ID_IN_GROUP = 34,
    DXBC_OPERAND_INPUT_COVERAGE_MASK = 35,
    DXBC_OPERAND_INPUT_THREAD_ID_IN_GROUP_FLATTENED = 36,
    DXBC_OPERAND_INPUT_GS_INSTANCE_ID = 37,
    DXBC_OPERAND_OUTPUT_DEPTH_GREATER_EQUAL = 38,
    DXBC_OPERAND_OUTPUT_DEPTH_LESS_EQUAL = 39,
    DXBC_OPERAND_CYCLE_COUNTER = 40,
    DXBC_OPERAND_OUTPUT_STENCIL_REF = 41,
    DXBC_OPERAND_INNER_COVERAGE = 42,
    DXBC_OPERAND_TYPE_COUNT = 43
};

enum dxbc_selection_t : uint8_t
{
    DXBC_SELECT_MASK = 0,
    DXBC_SELECT_SWIZZLE = 1,
    DXBC_SELECT_SCALAR = 2
};

enum dxbc_modifier_t : uint8_t
{
    DXBC_MODIFIER_NONE = 0,
    DXBC_MODIFIER_NEG = 1,
    DXBC_MODIFIER_ABS = 2,
    DXBC_MODIFIER_ABS_NEG = 3
};

enum dxbc_resource_dimension_t : uint8_t
{
    DXBC_RESOURCE_UNKNOWN = 0,
    DXBC_RESOURCE_BUFFER = 1,
    DXBC_RESOURCE_TEXTURE1D = 2,
    DXBC_RESOURCE_TEXTURE2D = 3,
    DXBC_RESOURCE_TEXTURE2DMS = 4,
    DXBC_RESOURCE_TEXTURE3D = 5,
    DXBC_RESOURCE_TEXTURECUBE = 6,
    DXBC_RESOURCE_TEXTURE1DARRAY = 7,
    DXBC_RESOURCE_TEXTURE2DARRAY = 8,
    DXBC_RESOURCE_TEXTURE2DMSARRAY = 9,
    DXBC_RESOURCE_TEXTURECUBEARRAY = 10,
    DXBC_RESOURCE_RAW_BUFFER = 11,
    DXBC_RESOURCE_STRUCTURED_BUFFER = 12
};

enum dxbc_return_type_t : uint8_t
{
    DXBC_RETURN_UNORM = 1,
    DXBC_RETURN_SNORM = 2,
    DXBC_RETURN_SINT = 3,
    DXBC_RETURN_UINT = 4,
    DXBC_RETURN_FLOAT = 5,
    DXBC_RETURN_MIXED = 6,
    DXBC_RETURN_DOUBLE = 7,
    DXBC_RETURN_CONTINUED = 8,
    DXBC_RETURN_UNUSED = 9
};

enum dxbc_interpolation_t : uint8_t
{
    DXBC_INTERP_UNDEFINED = 0,
    DXBC_INTERP_CONSTANT = 1,
    DXBC_INTERP_LINEAR = 2,
    DXBC_INTERP_LINEAR_CENTROID = 3,
    DXBC_INTERP_LINEAR_NOPERSPECTIVE = 4,
    DXBC_INTERP_LINEAR_NOPERSPECTIVE_CENTROID = 5,
    DXBC_INTERP_LINEAR_SAMPLE = 6,
    DXBC_INTERP_LINEAR_NOPERSPECTIVE_SAMPLE = 7
};

enum dxbc_system_value_t : uint16_t
{
    DXBC_SV_UNDEFINED = 0,
    DXBC_SV_POSITION = 1,
    DXBC_SV_CLIP_DISTANCE = 2,
    DXBC_SV_CULL_DISTANCE = 3,
    DXBC_SV_RENDER_TARGET_ARRAY_INDEX = 4,
    DXBC_SV_VIEWPORT_ARRAY_INDEX = 5,
    DXBC_SV_VERTEX_ID = 6,
    DXBC_SV_PRIMITIVE_ID = 7,
    DXBC_SV_INSTANCE_ID = 8,
    DXBC_SV_IS_FRONT_FACE = 9,
    DXBC_SV_SAMPLE_INDEX = 10,
    DXBC_SV_TARGET = 64,
    DXBC_SV_DEPTH = 65,
    DXBC_SV_COVERAGE = 66,
    DXBC_SV_DEPTH_GREATER_EQUAL = 67,
    DXBC_SV_DEPTH_LESS_EQUAL = 68,
    DXBC_SV_STENCIL_REF = 69,
    DXBC_SV_INNER_COVERAGE = 70
};

enum dxbc_component_type_t : uint8_t
{
    DXBC_COMPONENT_UNKNOWN = 0,
    DXBC_COMPONENT_UINT32 = 1,
    DXBC_COMPONENT_SINT32 = 2,
    DXBC_COMPONENT_FLOAT32 = 3
};

enum dxbc_layout_t : uint8_t
{
    DXBC_LAYOUT_OPERANDS,
    DXBC_LAYOUT_CONTROLS,
    DXBC_LAYOUT_DWORDS,
    DXBC_LAYOUT_OPERAND,
    DXBC_LAYOUT_OPERAND_DWORDS,
    DXBC_LAYOUT_DWORD_OPERANDS,
    DXBC_LAYOUT_RAW,
    DXBC_LAYOUT_CUSTOMDATA
};

struct dxbc_opcode_info_t
{
    const char*   name;
    dxbc_layout_t layout;
    uint8_t       extra;
    bool          declaration;
    bool          conditional;
};

struct dxbc_chunk_t
{
    uint32_t       tag;
    const uint8_t* data;
    uint32_t       size;
};

struct dxbc_container_t
{
    const uint8_t* data;
    uint32_t       size;
    uint32_t       chunk_count;
    dxbc_chunk_t   chunks[DXBC_CHUNKS_MAX];
};

struct dxbc_signature_element_t
{
    const char* semantic;
    uint32_t    semantic_index;
    uint32_t    system_value;
    uint32_t    component_type;
    uint32_t    register_index;
    uint8_t     mask;
    uint8_t     used_mask;
    uint32_t    stream;
    uint32_t    min_precision;
};

struct dxbc_signature_t
{
    uint32_t                 count;
    dxbc_signature_element_t elements[DXBC_SIGNATURE_MAX];
};

struct dxbc_rdef_t
{
    const uint8_t* data;
    uint32_t       size;
    uint32_t       buffer_count;
    uint32_t       buffer_offset;
    uint32_t       binding_count;
    uint32_t       binding_offset;
    uint32_t       binding_stride;
    uint32_t       variable_stride;
    uint32_t       type_stride;
    uint8_t        major;
    uint8_t        minor;
    uint16_t       program_type;
    uint32_t       flags;
    const char*    creator;
};

struct dxbc_binding_t
{
    const char* name;
    uint32_t    type;
    uint32_t    return_type;
    uint32_t    dimension;
    uint32_t    samples;
    uint32_t    bind_point;
    uint32_t    bind_count;
    uint32_t    flags;
    uint32_t    space;
    uint32_t    id;
};

struct dxbc_cbuffer_t
{
    const char* name;
    uint32_t    variable_count;
    uint32_t    variable_offset;
    uint32_t    size;
    uint32_t    flags;
    uint32_t    type;
};

struct dxbc_variable_t
{
    const char* name;
    uint32_t    offset;
    uint32_t    size;
    uint32_t    flags;
    uint32_t    type_offset;
    uint32_t    default_offset;
};

struct dxbc_type_t
{
    uint16_t    type_class;
    uint16_t    type;
    uint16_t    rows;
    uint16_t    columns;
    uint16_t    elements;
    uint16_t    members;
    uint32_t    member_offset;
    const char* name;
};

struct dxbc_member_t
{
    const char* name;
    uint32_t    type_offset;
    uint32_t    offset;
};

struct dxbc_stat_t
{
    uint32_t count;
    uint32_t values[DXBC_STAT_MAX];
};

struct dxbc_operand_t
{
    uint8_t  type;
    uint8_t  components;
    uint8_t  selection;
    uint8_t  mask;
    uint8_t  swizzle[4];
    uint8_t  modifier;
    uint8_t  min_precision;
    uint8_t  nonuniform;
    uint8_t  dimension;
    uint8_t  index_repr[3];
    uint8_t  value_count;
    uint32_t relative[3];
    uint64_t index[3];
    uint32_t values[4];
};

struct dxbc_instruction_t
{
    uint16_t        opcode;
    uint8_t         saturate;
    uint8_t         test_nonzero;
    uint8_t         precise_mask;
    uint8_t         has_offsets;
    uint8_t         has_resource_dimension;
    uint8_t         has_return_type;
    int8_t          offsets[3];
    uint8_t         resource_dimension;
    uint16_t        resource_stride;
    uint8_t         return_type[4];
    uint8_t         operand_count;
    uint8_t         extra_count;
    uint32_t        controls;
    uint32_t        token_offset;
    uint32_t        length;
    uint32_t        operand_first;
    uint32_t        extra[4];
    const uint32_t* data;
    uint32_t        data_count;
};

struct dxbc_program_t
{
    uint8_t             stage;
    uint8_t             major;
    uint8_t             minor;
    const uint32_t*     tokens;
    uint32_t            token_count;
    dxbc_instruction_t* instructions;
    uint32_t            instruction_count;
    dxbc_operand_t*     operands;
    uint32_t            operand_count;
    dxbc_operand_t*     relatives;
    uint32_t            relative_count;
    uint32_t            error_offset;
    const char*         error;
};

const dxbc_opcode_info_t* dxbc_opcode_info(uint32_t opcode);
const char* dxbc_opcode_name(uint32_t opcode);
const char* dxbc_operand_prefix(uint32_t type);

bool dxbc_parse_container(const void* data, size_t size, dxbc_container_t* out);
const dxbc_chunk_t* dxbc_find_chunk(const dxbc_container_t* container, uint32_t tag);
const dxbc_chunk_t* dxbc_find_code(const dxbc_container_t* container);

bool dxbc_parse_signature(const dxbc_chunk_t* chunk, dxbc_signature_t* out);
bool dxbc_parse_stat(const dxbc_chunk_t* chunk, dxbc_stat_t* out);

bool dxbc_parse_rdef(const dxbc_chunk_t* chunk, dxbc_rdef_t* out);
bool dxbc_rdef_binding(const dxbc_rdef_t* rdef, uint32_t index, dxbc_binding_t* out);
bool dxbc_rdef_cbuffer(const dxbc_rdef_t* rdef, uint32_t index, dxbc_cbuffer_t* out);
bool dxbc_rdef_variable(const dxbc_rdef_t* rdef, const dxbc_cbuffer_t* buffer, uint32_t index, dxbc_variable_t* out);
bool dxbc_rdef_type(const dxbc_rdef_t* rdef, uint32_t offset, dxbc_type_t* out);
bool dxbc_rdef_member(const dxbc_rdef_t* rdef, const dxbc_type_t* type, uint32_t index, dxbc_member_t* out);

bool dxbc_decode_program(const dxbc_chunk_t* chunk, dxbc_program_t* out);
void dxbc_free_program(dxbc_program_t* program);

const dxbc_operand_t* dxbc_instruction_operand(const dxbc_program_t* program, const dxbc_instruction_t* instruction, uint32_t index);

size_t dxbc_format_operand(const dxbc_program_t* program, const dxbc_operand_t* operand, char* out, size_t size);
size_t dxbc_format_instruction(const dxbc_program_t* program, const dxbc_instruction_t* instruction, char* out, size_t size);
