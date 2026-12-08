#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr uint16_t GCN_SGPR_COUNT = 104;
inline constexpr uint16_t GCN_VCC_LO = 106;
inline constexpr uint16_t GCN_VCC_HI = 107;
inline constexpr uint16_t GCN_TBA_LO = 108;
inline constexpr uint16_t GCN_TBA_HI = 109;
inline constexpr uint16_t GCN_TMA_LO = 110;
inline constexpr uint16_t GCN_TMA_HI = 111;
inline constexpr uint16_t GCN_TTMP0 = 112;
inline constexpr uint16_t GCN_M0 = 124;
inline constexpr uint16_t GCN_EXEC_LO = 126;
inline constexpr uint16_t GCN_EXEC_HI = 127;
inline constexpr uint16_t GCN_ZERO = 128;
inline constexpr uint16_t GCN_FLOAT_HALF = 240;
inline constexpr uint16_t GCN_FLOAT_NEG_HALF = 241;
inline constexpr uint16_t GCN_FLOAT_ONE = 242;
inline constexpr uint16_t GCN_FLOAT_NEG_ONE = 243;
inline constexpr uint16_t GCN_FLOAT_TWO = 244;
inline constexpr uint16_t GCN_FLOAT_NEG_TWO = 245;
inline constexpr uint16_t GCN_FLOAT_FOUR = 246;
inline constexpr uint16_t GCN_FLOAT_NEG_FOUR = 247;
inline constexpr uint16_t GCN_VCCZ = 251;
inline constexpr uint16_t GCN_EXECZ = 252;
inline constexpr uint16_t GCN_SCC = 253;
inline constexpr uint16_t GCN_LDS_DIRECT = 254;
inline constexpr uint16_t GCN_LITERAL = 255;
inline constexpr uint16_t GCN_VGPR_BASE = 256;
inline constexpr uint16_t GCN_VGPR_COUNT = 256;

inline constexpr uint8_t GCN_EXP_MRTZ = 8;
inline constexpr uint8_t GCN_EXP_NULL = 9;
inline constexpr uint8_t GCN_EXP_POS0 = 12;
inline constexpr uint8_t GCN_EXP_PARAM0 = 32;

inline constexpr uint16_t GCN_VOP3_FROM_VOPC = 0;
inline constexpr uint16_t GCN_VOP3_FROM_VOP2 = 256;
inline constexpr uint16_t GCN_VOP3_FROM_VOP1 = 384;

constexpr uint16_t gcn_s(uint32_t index)
{
    return (uint16_t)index;
}

constexpr uint16_t gcn_v(uint32_t index)
{
    return (uint16_t)(GCN_VGPR_BASE + index);
}

constexpr uint16_t gcn_int(int32_t value)
{
    return value >= 0 && value <= 64 ? (uint16_t)(GCN_ZERO + value) : (value < 0 && value >= -16 ? (uint16_t)(192 - value) : GCN_LITERAL);
}

constexpr uint8_t gcn_exp_mrt(uint32_t index)
{
    return (uint8_t)index;
}

constexpr uint8_t gcn_exp_pos(uint32_t index)
{
    return (uint8_t)(GCN_EXP_POS0 + index);
}

constexpr uint8_t gcn_exp_param(uint32_t index)
{
    return (uint8_t)(GCN_EXP_PARAM0 + index);
}

constexpr uint16_t gcn_waitcnt(uint32_t vmcnt, uint32_t expcnt, uint32_t lgkmcnt)
{
    return (uint16_t)((vmcnt & 0xF) | ((expcnt & 7) << 4) | ((lgkmcnt & 0xF) << 8));
}

inline constexpr uint32_t GCN_WAIT_NONE_VM = 0xF;
inline constexpr uint32_t GCN_WAIT_NONE_EXP = 7;
inline constexpr uint32_t GCN_WAIT_NONE_LGKM = 0xF;

enum gcn_format_t : uint8_t
{
    GCN_FORMAT_SOP1,
    GCN_FORMAT_SOP2,
    GCN_FORMAT_SOPC,
    GCN_FORMAT_SOPK,
    GCN_FORMAT_SOPP,
    GCN_FORMAT_SMRD,
    GCN_FORMAT_VOP1,
    GCN_FORMAT_VOP2,
    GCN_FORMAT_VOPC,
    GCN_FORMAT_VOP3,
    GCN_FORMAT_VINTRP,
    GCN_FORMAT_DS,
    GCN_FORMAT_MUBUF,
    GCN_FORMAT_MTBUF,
    GCN_FORMAT_MIMG,
    GCN_FORMAT_EXP,
    GCN_FORMAT_COUNT
};

enum gcn_sop1_t : uint8_t
{
    GCN_S_MOV_B32 = 3,
    GCN_S_MOV_B64 = 4,
    GCN_S_CMOV_B32 = 5,
    GCN_S_CMOV_B64 = 6,
    GCN_S_NOT_B32 = 7,
    GCN_S_NOT_B64 = 8,
    GCN_S_WQM_B32 = 9,
    GCN_S_WQM_B64 = 10,
    GCN_S_BREV_B32 = 11,
    GCN_S_BREV_B64 = 12,
    GCN_S_BCNT0_I32_B32 = 13,
    GCN_S_BCNT0_I32_B64 = 14,
    GCN_S_BCNT1_I32_B32 = 15,
    GCN_S_BCNT1_I32_B64 = 16,
    GCN_S_FF0_I32_B32 = 17,
    GCN_S_FF0_I32_B64 = 18,
    GCN_S_FF1_I32_B32 = 19,
    GCN_S_FF1_I32_B64 = 20,
    GCN_S_FLBIT_I32_B32 = 21,
    GCN_S_FLBIT_I32_B64 = 22,
    GCN_S_FLBIT_I32 = 23,
    GCN_S_FLBIT_I32_I64 = 24,
    GCN_S_SEXT_I32_I8 = 25,
    GCN_S_SEXT_I32_I16 = 26,
    GCN_S_BITSET0_B32 = 27,
    GCN_S_BITSET0_B64 = 28,
    GCN_S_BITSET1_B32 = 29,
    GCN_S_BITSET1_B64 = 30,
    GCN_S_GETPC_B64 = 31,
    GCN_S_SETPC_B64 = 32,
    GCN_S_SWAPPC_B64 = 33,
    GCN_S_RFE_B64 = 34,
    GCN_S_AND_SAVEEXEC_B64 = 36,
    GCN_S_OR_SAVEEXEC_B64 = 37,
    GCN_S_XOR_SAVEEXEC_B64 = 38,
    GCN_S_ANDN2_SAVEEXEC_B64 = 39,
    GCN_S_ORN2_SAVEEXEC_B64 = 40,
    GCN_S_NAND_SAVEEXEC_B64 = 41,
    GCN_S_NOR_SAVEEXEC_B64 = 42,
    GCN_S_XNOR_SAVEEXEC_B64 = 43,
    GCN_S_QUADMASK_B32 = 44,
    GCN_S_QUADMASK_B64 = 45,
    GCN_S_MOVRELS_B32 = 46,
    GCN_S_MOVRELS_B64 = 47,
    GCN_S_MOVRELD_B32 = 48,
    GCN_S_MOVRELD_B64 = 49,
    GCN_S_CBRANCH_JOIN = 50,
    GCN_S_ABS_I32 = 52,
    GCN_S_MOV_FED_B32 = 53
};

enum gcn_sop2_t : uint8_t
{
    GCN_S_ADD_U32 = 0,
    GCN_S_SUB_U32 = 1,
    GCN_S_ADD_I32 = 2,
    GCN_S_SUB_I32 = 3,
    GCN_S_ADDC_U32 = 4,
    GCN_S_SUBB_U32 = 5,
    GCN_S_MIN_I32 = 6,
    GCN_S_MIN_U32 = 7,
    GCN_S_MAX_I32 = 8,
    GCN_S_MAX_U32 = 9,
    GCN_S_CSELECT_B32 = 10,
    GCN_S_CSELECT_B64 = 11,
    GCN_S_AND_B32 = 14,
    GCN_S_AND_B64 = 15,
    GCN_S_OR_B32 = 16,
    GCN_S_OR_B64 = 17,
    GCN_S_XOR_B32 = 18,
    GCN_S_XOR_B64 = 19,
    GCN_S_ANDN2_B32 = 20,
    GCN_S_ANDN2_B64 = 21,
    GCN_S_ORN2_B32 = 22,
    GCN_S_ORN2_B64 = 23,
    GCN_S_NAND_B32 = 24,
    GCN_S_NAND_B64 = 25,
    GCN_S_NOR_B32 = 26,
    GCN_S_NOR_B64 = 27,
    GCN_S_XNOR_B32 = 28,
    GCN_S_XNOR_B64 = 29,
    GCN_S_LSHL_B32 = 30,
    GCN_S_LSHL_B64 = 31,
    GCN_S_LSHR_B32 = 32,
    GCN_S_LSHR_B64 = 33,
    GCN_S_ASHR_I32 = 34,
    GCN_S_ASHR_I64 = 35,
    GCN_S_BFM_B32 = 36,
    GCN_S_BFM_B64 = 37,
    GCN_S_MUL_I32 = 38,
    GCN_S_BFE_U32 = 39,
    GCN_S_BFE_I32 = 40,
    GCN_S_BFE_U64 = 41,
    GCN_S_BFE_I64 = 42,
    GCN_S_CBRANCH_G_FORK = 43,
    GCN_S_ABSDIFF_I32 = 44
};

enum gcn_sopc_t : uint8_t
{
    GCN_S_CMP_EQ_I32 = 0,
    GCN_S_CMP_LG_I32 = 1,
    GCN_S_CMP_GT_I32 = 2,
    GCN_S_CMP_GE_I32 = 3,
    GCN_S_CMP_LT_I32 = 4,
    GCN_S_CMP_LE_I32 = 5,
    GCN_S_CMP_EQ_U32 = 6,
    GCN_S_CMP_LG_U32 = 7,
    GCN_S_CMP_GT_U32 = 8,
    GCN_S_CMP_GE_U32 = 9,
    GCN_S_CMP_LT_U32 = 10,
    GCN_S_CMP_LE_U32 = 11,
    GCN_S_BITCMP0_B32 = 12,
    GCN_S_BITCMP1_B32 = 13,
    GCN_S_BITCMP0_B64 = 14,
    GCN_S_BITCMP1_B64 = 15,
    GCN_S_SETVSKIP = 16
};

enum gcn_sopk_t : uint8_t
{
    GCN_S_MOVK_I32 = 0,
    GCN_S_CMOVK_I32 = 2,
    GCN_S_CMPK_EQ_I32 = 3,
    GCN_S_CMPK_LG_I32 = 4,
    GCN_S_CMPK_GT_I32 = 5,
    GCN_S_CMPK_GE_I32 = 6,
    GCN_S_CMPK_LT_I32 = 7,
    GCN_S_CMPK_LE_I32 = 8,
    GCN_S_CMPK_EQ_U32 = 9,
    GCN_S_CMPK_LG_U32 = 10,
    GCN_S_CMPK_GT_U32 = 11,
    GCN_S_CMPK_GE_U32 = 12,
    GCN_S_CMPK_LT_U32 = 13,
    GCN_S_CMPK_LE_U32 = 14,
    GCN_S_ADDK_I32 = 15,
    GCN_S_MULK_I32 = 16,
    GCN_S_CBRANCH_I_FORK = 17,
    GCN_S_GETREG_B32 = 18,
    GCN_S_SETREG_B32 = 19,
    GCN_S_SETREG_IMM32_B32 = 21
};

enum gcn_sopp_t : uint8_t
{
    GCN_S_NOP = 0,
    GCN_S_ENDPGM = 1,
    GCN_S_BRANCH = 2,
    GCN_S_CBRANCH_SCC0 = 4,
    GCN_S_CBRANCH_SCC1 = 5,
    GCN_S_CBRANCH_VCCZ = 6,
    GCN_S_CBRANCH_VCCNZ = 7,
    GCN_S_CBRANCH_EXECZ = 8,
    GCN_S_CBRANCH_EXECNZ = 9,
    GCN_S_BARRIER = 10,
    GCN_S_WAITCNT = 12,
    GCN_S_SETHALT = 13,
    GCN_S_SLEEP = 14,
    GCN_S_SETPRIO = 15,
    GCN_S_SENDMSG = 16,
    GCN_S_SENDMSGHALT = 17,
    GCN_S_TRAP = 18,
    GCN_S_ICACHE_INV = 19,
    GCN_S_INCPERFLEVEL = 20,
    GCN_S_DECPERFLEVEL = 21,
    GCN_S_TTRACEDATA = 22,
    GCN_S_CBRANCH_CDBGSYS = 23,
    GCN_S_CBRANCH_CDBGUSER = 24,
    GCN_S_CBRANCH_CDBGSYS_OR_USER = 25,
    GCN_S_CBRANCH_CDBGSYS_AND_USER = 26
};

enum gcn_smrd_t : uint8_t
{
    GCN_S_LOAD_DWORD = 0,
    GCN_S_LOAD_DWORDX2 = 1,
    GCN_S_LOAD_DWORDX4 = 2,
    GCN_S_LOAD_DWORDX8 = 3,
    GCN_S_LOAD_DWORDX16 = 4,
    GCN_S_BUFFER_LOAD_DWORD = 8,
    GCN_S_BUFFER_LOAD_DWORDX2 = 9,
    GCN_S_BUFFER_LOAD_DWORDX4 = 10,
    GCN_S_BUFFER_LOAD_DWORDX8 = 11,
    GCN_S_BUFFER_LOAD_DWORDX16 = 12,
    GCN_S_DCACHE_INV_VOL = 29,
    GCN_S_MEMTIME = 30,
    GCN_S_DCACHE_INV = 31
};

enum gcn_vop1_t : uint8_t
{
    GCN_V_NOP = 0,
    GCN_V_MOV_B32 = 1,
    GCN_V_READFIRSTLANE_B32 = 2,
    GCN_V_CVT_I32_F64 = 3,
    GCN_V_CVT_F64_I32 = 4,
    GCN_V_CVT_F32_I32 = 5,
    GCN_V_CVT_F32_U32 = 6,
    GCN_V_CVT_U32_F32 = 7,
    GCN_V_CVT_I32_F32 = 8,
    GCN_V_MOV_FED_B32 = 9,
    GCN_V_CVT_F16_F32 = 10,
    GCN_V_CVT_F32_F16 = 11,
    GCN_V_CVT_RPI_I32_F32 = 12,
    GCN_V_CVT_FLR_I32_F32 = 13,
    GCN_V_CVT_OFF_F32_I4 = 14,
    GCN_V_CVT_F32_F64 = 15,
    GCN_V_CVT_F64_F32 = 16,
    GCN_V_CVT_F32_UBYTE0 = 17,
    GCN_V_CVT_F32_UBYTE1 = 18,
    GCN_V_CVT_F32_UBYTE2 = 19,
    GCN_V_CVT_F32_UBYTE3 = 20,
    GCN_V_CVT_U32_F64 = 21,
    GCN_V_CVT_F64_U32 = 22,
    GCN_V_TRUNC_F64 = 23,
    GCN_V_CEIL_F64 = 24,
    GCN_V_RNDNE_F64 = 25,
    GCN_V_FLOOR_F64 = 26,
    GCN_V_FRACT_F32 = 32,
    GCN_V_TRUNC_F32 = 33,
    GCN_V_CEIL_F32 = 34,
    GCN_V_RNDNE_F32 = 35,
    GCN_V_FLOOR_F32 = 36,
    GCN_V_EXP_F32 = 37,
    GCN_V_LOG_CLAMP_F32 = 38,
    GCN_V_LOG_F32 = 39,
    GCN_V_RCP_CLAMP_F32 = 40,
    GCN_V_RCP_LEGACY_F32 = 41,
    GCN_V_RCP_F32 = 42,
    GCN_V_RCP_IFLAG_F32 = 43,
    GCN_V_RSQ_CLAMP_F32 = 44,
    GCN_V_RSQ_LEGACY_F32 = 45,
    GCN_V_RSQ_F32 = 46,
    GCN_V_RCP_F64 = 47,
    GCN_V_RCP_CLAMP_F64 = 48,
    GCN_V_RSQ_F64 = 49,
    GCN_V_RSQ_CLAMP_F64 = 50,
    GCN_V_SQRT_F32 = 51,
    GCN_V_SQRT_F64 = 52,
    GCN_V_SIN_F32 = 53,
    GCN_V_COS_F32 = 54,
    GCN_V_NOT_B32 = 55,
    GCN_V_BFREV_B32 = 56,
    GCN_V_FFBH_U32 = 57,
    GCN_V_FFBL_B32 = 58,
    GCN_V_FFBH_I32 = 59,
    GCN_V_FREXP_EXP_I32_F64 = 60,
    GCN_V_FREXP_MANT_F64 = 61,
    GCN_V_FRACT_F64 = 62,
    GCN_V_FREXP_EXP_I32_F32 = 63,
    GCN_V_FREXP_MANT_F32 = 64,
    GCN_V_CLREXCP = 65,
    GCN_V_MOVRELD_B32 = 66,
    GCN_V_MOVRELS_B32 = 67,
    GCN_V_MOVRELSD_B32 = 68,
    GCN_V_LOG_LEGACY_F32 = 69,
    GCN_V_EXP_LEGACY_F32 = 70
};

enum gcn_vop2_t : uint8_t
{
    GCN_V_CNDMASK_B32 = 0,
    GCN_V_READLANE_B32 = 1,
    GCN_V_WRITELANE_B32 = 2,
    GCN_V_ADD_F32 = 3,
    GCN_V_SUB_F32 = 4,
    GCN_V_SUBREV_F32 = 5,
    GCN_V_MAC_LEGACY_F32 = 6,
    GCN_V_MUL_LEGACY_F32 = 7,
    GCN_V_MUL_F32 = 8,
    GCN_V_MUL_I32_I24 = 9,
    GCN_V_MUL_HI_I32_I24 = 10,
    GCN_V_MUL_U32_U24 = 11,
    GCN_V_MUL_HI_U32_U24 = 12,
    GCN_V_MIN_LEGACY_F32 = 13,
    GCN_V_MAX_LEGACY_F32 = 14,
    GCN_V_MIN_F32 = 15,
    GCN_V_MAX_F32 = 16,
    GCN_V_MIN_I32 = 17,
    GCN_V_MAX_I32 = 18,
    GCN_V_MIN_U32 = 19,
    GCN_V_MAX_U32 = 20,
    GCN_V_LSHR_B32 = 21,
    GCN_V_LSHRREV_B32 = 22,
    GCN_V_ASHR_I32 = 23,
    GCN_V_ASHRREV_I32 = 24,
    GCN_V_LSHL_B32 = 25,
    GCN_V_LSHLREV_B32 = 26,
    GCN_V_AND_B32 = 27,
    GCN_V_OR_B32 = 28,
    GCN_V_XOR_B32 = 29,
    GCN_V_BFM_B32 = 30,
    GCN_V_MAC_F32 = 31,
    GCN_V_MADMK_F32 = 32,
    GCN_V_MADAK_F32 = 33,
    GCN_V_BCNT_U32_B32 = 34,
    GCN_V_MBCNT_LO_U32_B32 = 35,
    GCN_V_MBCNT_HI_U32_B32 = 36,
    GCN_V_ADD_I32 = 37,
    GCN_V_SUB_I32 = 38,
    GCN_V_SUBREV_I32 = 39,
    GCN_V_ADDC_U32 = 40,
    GCN_V_SUBB_U32 = 41,
    GCN_V_SUBBREV_U32 = 42,
    GCN_V_LDEXP_F32 = 43,
    GCN_V_CVT_PKACCUM_U8_F32 = 44,
    GCN_V_CVT_PKNORM_I16_F32 = 45,
    GCN_V_CVT_PKNORM_U16_F32 = 46,
    GCN_V_CVT_PKRTZ_F16_F32 = 47,
    GCN_V_CVT_PK_U16_U32 = 48,
    GCN_V_CVT_PK_I16_I32 = 49
};

enum gcn_vopc_type_t : uint8_t
{
    GCN_CMP_F32 = 0x00,
    GCN_CMPX_F32 = 0x10,
    GCN_CMP_F64 = 0x20,
    GCN_CMPX_F64 = 0x30,
    GCN_CMPS_F32 = 0x40,
    GCN_CMPSX_F32 = 0x50,
    GCN_CMPS_F64 = 0x60,
    GCN_CMPSX_F64 = 0x70,
    GCN_CMP_I32 = 0x80,
    GCN_CMPX_I32 = 0x90,
    GCN_CMP_I64 = 0xA0,
    GCN_CMPX_I64 = 0xB0,
    GCN_CMP_U32 = 0xC0,
    GCN_CMPX_U32 = 0xD0,
    GCN_CMP_U64 = 0xE0,
    GCN_CMPX_U64 = 0xF0
};

enum gcn_float_condition_t : uint8_t
{
    GCN_FCMP_F = 0,
    GCN_FCMP_LT = 1,
    GCN_FCMP_EQ = 2,
    GCN_FCMP_LE = 3,
    GCN_FCMP_GT = 4,
    GCN_FCMP_LG = 5,
    GCN_FCMP_GE = 6,
    GCN_FCMP_O = 7,
    GCN_FCMP_U = 8,
    GCN_FCMP_NGE = 9,
    GCN_FCMP_NLG = 10,
    GCN_FCMP_NGT = 11,
    GCN_FCMP_NLE = 12,
    GCN_FCMP_NEQ = 13,
    GCN_FCMP_NLT = 14,
    GCN_FCMP_TRU = 15
};

enum gcn_int_condition_t : uint8_t
{
    GCN_ICMP_F = 0,
    GCN_ICMP_LT = 1,
    GCN_ICMP_EQ = 2,
    GCN_ICMP_LE = 3,
    GCN_ICMP_GT = 4,
    GCN_ICMP_NE = 5,
    GCN_ICMP_GE = 6,
    GCN_ICMP_T = 7
};

inline constexpr uint8_t GCN_V_CMP_CLASS_F32 = 0x88;
inline constexpr uint8_t GCN_V_CMPX_CLASS_F32 = 0x98;
inline constexpr uint8_t GCN_V_CMP_CLASS_F64 = 0xA8;
inline constexpr uint8_t GCN_V_CMPX_CLASS_F64 = 0xB8;

constexpr uint8_t gcn_vopc(gcn_vopc_type_t type, uint32_t condition)
{
    return (uint8_t)(type + (condition & ((type & 0x80) ? 7u : 15u)));
}

enum gcn_vop3_t : uint16_t
{
    GCN_V_MAD_LEGACY_F32 = 0x140,
    GCN_V_MAD_F32 = 0x141,
    GCN_V_MAD_I32_I24 = 0x142,
    GCN_V_MAD_U32_U24 = 0x143,
    GCN_V_CUBEID_F32 = 0x144,
    GCN_V_CUBESC_F32 = 0x145,
    GCN_V_CUBETC_F32 = 0x146,
    GCN_V_CUBEMA_F32 = 0x147,
    GCN_V_BFE_U32 = 0x148,
    GCN_V_BFE_I32 = 0x149,
    GCN_V_BFI_B32 = 0x14A,
    GCN_V_FMA_F32 = 0x14B,
    GCN_V_FMA_F64 = 0x14C,
    GCN_V_LERP_U8 = 0x14D,
    GCN_V_ALIGNBIT_B32 = 0x14E,
    GCN_V_ALIGNBYTE_B32 = 0x14F,
    GCN_V_MULLIT_F32 = 0x150,
    GCN_V_MIN3_F32 = 0x151,
    GCN_V_MIN3_I32 = 0x152,
    GCN_V_MIN3_U32 = 0x153,
    GCN_V_MAX3_F32 = 0x154,
    GCN_V_MAX3_I32 = 0x155,
    GCN_V_MAX3_U32 = 0x156,
    GCN_V_MED3_F32 = 0x157,
    GCN_V_MED3_I32 = 0x158,
    GCN_V_MED3_U32 = 0x159,
    GCN_V_SAD_U8 = 0x15A,
    GCN_V_SAD_HI_U8 = 0x15B,
    GCN_V_SAD_U16 = 0x15C,
    GCN_V_SAD_U32 = 0x15D,
    GCN_V_CVT_PK_U8_F32 = 0x15E,
    GCN_V_DIV_FIXUP_F32 = 0x15F,
    GCN_V_DIV_FIXUP_F64 = 0x160,
    GCN_V_LSHL_B64 = 0x161,
    GCN_V_LSHR_B64 = 0x162,
    GCN_V_ASHR_I64 = 0x163,
    GCN_V_ADD_F64 = 0x164,
    GCN_V_MUL_F64 = 0x165,
    GCN_V_MIN_F64 = 0x166,
    GCN_V_MAX_F64 = 0x167,
    GCN_V_LDEXP_F64 = 0x168,
    GCN_V_MUL_LO_U32 = 0x169,
    GCN_V_MUL_HI_U32 = 0x16A,
    GCN_V_MUL_LO_I32 = 0x16B,
    GCN_V_MUL_HI_I32 = 0x16C,
    GCN_V_DIV_SCALE_F32 = 0x16D,
    GCN_V_DIV_SCALE_F64 = 0x16E,
    GCN_V_DIV_FMAS_F32 = 0x16F,
    GCN_V_DIV_FMAS_F64 = 0x170,
    GCN_V_MSAD_U8 = 0x171,
    GCN_V_QSAD_PK_U16_U8 = 0x172,
    GCN_V_MQSAD_PK_U16_U8 = 0x173,
    GCN_V_TRIG_PREOP_F64 = 0x174,
    GCN_V_MQSAD_U32_U8 = 0x175,
    GCN_V_MAD_U64_U32 = 0x176,
    GCN_V_MAD_I64_I32 = 0x177
};

enum gcn_vintrp_t : uint8_t
{
    GCN_V_INTERP_P1_F32 = 0,
    GCN_V_INTERP_P2_F32 = 1,
    GCN_V_INTERP_MOV_F32 = 2
};

enum gcn_interp_source_t : uint8_t
{
    GCN_INTERP_P10 = 0,
    GCN_INTERP_P20 = 1,
    GCN_INTERP_P0 = 2
};

enum gcn_ds_t : uint8_t
{
    GCN_DS_ADD_U32 = 0,
    GCN_DS_SUB_U32 = 1,
    GCN_DS_RSUB_U32 = 2,
    GCN_DS_INC_U32 = 3,
    GCN_DS_DEC_U32 = 4,
    GCN_DS_MIN_I32 = 5,
    GCN_DS_MAX_I32 = 6,
    GCN_DS_MIN_U32 = 7,
    GCN_DS_MAX_U32 = 8,
    GCN_DS_AND_B32 = 9,
    GCN_DS_OR_B32 = 10,
    GCN_DS_XOR_B32 = 11,
    GCN_DS_MSKOR_B32 = 12,
    GCN_DS_WRITE_B32 = 13,
    GCN_DS_WRITE2_B32 = 14,
    GCN_DS_WRITE2ST64_B32 = 15,
    GCN_DS_CMPST_B32 = 16,
    GCN_DS_CMPST_F32 = 17,
    GCN_DS_MIN_F32 = 18,
    GCN_DS_MAX_F32 = 19,
    GCN_DS_NOP = 20,
    GCN_DS_WRITE_B8 = 30,
    GCN_DS_WRITE_B16 = 31,
    GCN_DS_ADD_RTN_U32 = 32,
    GCN_DS_SUB_RTN_U32 = 33,
    GCN_DS_RSUB_RTN_U32 = 34,
    GCN_DS_INC_RTN_U32 = 35,
    GCN_DS_DEC_RTN_U32 = 36,
    GCN_DS_MIN_RTN_I32 = 37,
    GCN_DS_MAX_RTN_I32 = 38,
    GCN_DS_MIN_RTN_U32 = 39,
    GCN_DS_MAX_RTN_U32 = 40,
    GCN_DS_AND_RTN_B32 = 41,
    GCN_DS_OR_RTN_B32 = 42,
    GCN_DS_XOR_RTN_B32 = 43,
    GCN_DS_MSKOR_RTN_B32 = 44,
    GCN_DS_WRXCHG_RTN_B32 = 45,
    GCN_DS_WRXCHG2_RTN_B32 = 46,
    GCN_DS_WRXCHG2ST64_RTN_B32 = 47,
    GCN_DS_CMPST_RTN_B32 = 48,
    GCN_DS_CMPST_RTN_F32 = 49,
    GCN_DS_MIN_RTN_F32 = 50,
    GCN_DS_MAX_RTN_F32 = 51,
    GCN_DS_WRAP_RTN_B32 = 52,
    GCN_DS_SWIZZLE_B32 = 53,
    GCN_DS_READ_B32 = 54,
    GCN_DS_READ2_B32 = 55,
    GCN_DS_READ2ST64_B32 = 56,
    GCN_DS_READ_I8 = 57,
    GCN_DS_READ_U8 = 58,
    GCN_DS_READ_I16 = 59,
    GCN_DS_READ_U16 = 60,
    GCN_DS_CONSUME = 61,
    GCN_DS_APPEND = 62,
    GCN_DS_ADD_U64 = 64,
    GCN_DS_SUB_U64 = 65,
    GCN_DS_RSUB_U64 = 66,
    GCN_DS_INC_U64 = 67,
    GCN_DS_DEC_U64 = 68,
    GCN_DS_MIN_I64 = 69,
    GCN_DS_MAX_I64 = 70,
    GCN_DS_MIN_U64 = 71,
    GCN_DS_MAX_U64 = 72,
    GCN_DS_AND_B64 = 73,
    GCN_DS_OR_B64 = 74,
    GCN_DS_XOR_B64 = 75,
    GCN_DS_MSKOR_B64 = 76,
    GCN_DS_WRITE_B64 = 77,
    GCN_DS_WRITE2_B64 = 78,
    GCN_DS_WRITE2ST64_B64 = 79,
    GCN_DS_CMPST_B64 = 80,
    GCN_DS_CMPST_F64 = 81,
    GCN_DS_MIN_F64 = 82,
    GCN_DS_MAX_F64 = 83,
    GCN_DS_ADD_RTN_U64 = 96,
    GCN_DS_SUB_RTN_U64 = 97,
    GCN_DS_RSUB_RTN_U64 = 98,
    GCN_DS_INC_RTN_U64 = 99,
    GCN_DS_DEC_RTN_U64 = 100,
    GCN_DS_MIN_RTN_I64 = 101,
    GCN_DS_MAX_RTN_I64 = 102,
    GCN_DS_MIN_RTN_U64 = 103,
    GCN_DS_MAX_RTN_U64 = 104,
    GCN_DS_AND_RTN_B64 = 105,
    GCN_DS_OR_RTN_B64 = 106,
    GCN_DS_XOR_RTN_B64 = 107,
    GCN_DS_MSKOR_RTN_B64 = 108,
    GCN_DS_WRXCHG_RTN_B64 = 109,
    GCN_DS_WRXCHG2_RTN_B64 = 110,
    GCN_DS_WRXCHG2ST64_RTN_B64 = 111,
    GCN_DS_CMPST_RTN_B64 = 112,
    GCN_DS_CMPST_RTN_F64 = 113,
    GCN_DS_MIN_RTN_F64 = 114,
    GCN_DS_MAX_RTN_F64 = 115,
    GCN_DS_READ_B64 = 118,
    GCN_DS_READ2_B64 = 119,
    GCN_DS_READ2ST64_B64 = 120,
    GCN_DS_CONDXCHG32_RTN_B64 = 126,
    GCN_DS_ADD_SRC2_U32 = 128,
    GCN_DS_SUB_SRC2_U32 = 129,
    GCN_DS_RSUB_SRC2_U32 = 130,
    GCN_DS_INC_SRC2_U32 = 131,
    GCN_DS_DEC_SRC2_U32 = 132,
    GCN_DS_MIN_SRC2_I32 = 133,
    GCN_DS_MAX_SRC2_I32 = 134,
    GCN_DS_MIN_SRC2_U32 = 135,
    GCN_DS_MAX_SRC2_U32 = 136,
    GCN_DS_AND_SRC2_B32 = 137,
    GCN_DS_OR_SRC2_B32 = 138,
    GCN_DS_XOR_SRC2_B32 = 139,
    GCN_DS_WRITE_SRC2_B32 = 141,
    GCN_DS_MIN_SRC2_F32 = 146,
    GCN_DS_MAX_SRC2_F32 = 147,
    GCN_DS_ADD_SRC2_U64 = 192,
    GCN_DS_SUB_SRC2_U64 = 193,
    GCN_DS_RSUB_SRC2_U64 = 194,
    GCN_DS_INC_SRC2_U64 = 195,
    GCN_DS_DEC_SRC2_U64 = 196,
    GCN_DS_MIN_SRC2_I64 = 197,
    GCN_DS_MAX_SRC2_I64 = 198,
    GCN_DS_MIN_SRC2_U64 = 199,
    GCN_DS_MAX_SRC2_U64 = 200,
    GCN_DS_AND_SRC2_B64 = 201,
    GCN_DS_OR_SRC2_B64 = 202,
    GCN_DS_XOR_SRC2_B64 = 203,
    GCN_DS_WRITE_SRC2_B64 = 205,
    GCN_DS_MIN_SRC2_F64 = 210,
    GCN_DS_MAX_SRC2_F64 = 211,
    GCN_DS_WRITE_B96 = 222,
    GCN_DS_WRITE_B128 = 223,
    GCN_DS_CONDXCHG32_RTN_B128 = 253,
    GCN_DS_READ_B96 = 254,
    GCN_DS_READ_B128 = 255
};

enum gcn_mubuf_t : uint8_t
{
    GCN_BUFFER_LOAD_FORMAT_X = 0,
    GCN_BUFFER_LOAD_FORMAT_XY = 1,
    GCN_BUFFER_LOAD_FORMAT_XYZ = 2,
    GCN_BUFFER_LOAD_FORMAT_XYZW = 3,
    GCN_BUFFER_STORE_FORMAT_X = 4,
    GCN_BUFFER_STORE_FORMAT_XY = 5,
    GCN_BUFFER_STORE_FORMAT_XYZ = 6,
    GCN_BUFFER_STORE_FORMAT_XYZW = 7,
    GCN_BUFFER_LOAD_UBYTE = 8,
    GCN_BUFFER_LOAD_SBYTE = 9,
    GCN_BUFFER_LOAD_USHORT = 10,
    GCN_BUFFER_LOAD_SSHORT = 11,
    GCN_BUFFER_LOAD_DWORD = 12,
    GCN_BUFFER_LOAD_DWORDX2 = 13,
    GCN_BUFFER_LOAD_DWORDX4 = 14,
    GCN_BUFFER_LOAD_DWORDX3 = 15,
    GCN_BUFFER_STORE_BYTE = 24,
    GCN_BUFFER_STORE_SHORT = 26,
    GCN_BUFFER_STORE_DWORD = 28,
    GCN_BUFFER_STORE_DWORDX2 = 29,
    GCN_BUFFER_STORE_DWORDX4 = 30,
    GCN_BUFFER_STORE_DWORDX3 = 31,
    GCN_BUFFER_ATOMIC_SWAP = 48,
    GCN_BUFFER_ATOMIC_CMPSWAP = 49,
    GCN_BUFFER_ATOMIC_ADD = 50,
    GCN_BUFFER_ATOMIC_SUB = 51,
    GCN_BUFFER_ATOMIC_SMIN = 53,
    GCN_BUFFER_ATOMIC_UMIN = 54,
    GCN_BUFFER_ATOMIC_SMAX = 55,
    GCN_BUFFER_ATOMIC_UMAX = 56,
    GCN_BUFFER_ATOMIC_AND = 57,
    GCN_BUFFER_ATOMIC_OR = 58,
    GCN_BUFFER_ATOMIC_XOR = 59,
    GCN_BUFFER_ATOMIC_INC = 60,
    GCN_BUFFER_ATOMIC_DEC = 61,
    GCN_BUFFER_ATOMIC_FCMPSWAP = 62,
    GCN_BUFFER_ATOMIC_FMIN = 63,
    GCN_BUFFER_ATOMIC_FMAX = 64,
    GCN_BUFFER_ATOMIC_SWAP_X2 = 80,
    GCN_BUFFER_ATOMIC_CMPSWAP_X2 = 81,
    GCN_BUFFER_ATOMIC_ADD_X2 = 82,
    GCN_BUFFER_ATOMIC_SUB_X2 = 83,
    GCN_BUFFER_ATOMIC_SMIN_X2 = 85,
    GCN_BUFFER_ATOMIC_UMIN_X2 = 86,
    GCN_BUFFER_ATOMIC_SMAX_X2 = 87,
    GCN_BUFFER_ATOMIC_UMAX_X2 = 88,
    GCN_BUFFER_ATOMIC_AND_X2 = 89,
    GCN_BUFFER_ATOMIC_OR_X2 = 90,
    GCN_BUFFER_ATOMIC_XOR_X2 = 91,
    GCN_BUFFER_ATOMIC_INC_X2 = 92,
    GCN_BUFFER_ATOMIC_DEC_X2 = 93,
    GCN_BUFFER_ATOMIC_FCMPSWAP_X2 = 94,
    GCN_BUFFER_ATOMIC_FMIN_X2 = 95,
    GCN_BUFFER_ATOMIC_FMAX_X2 = 96,
    GCN_BUFFER_WBINVL1_VOL = 112,
    GCN_BUFFER_WBINVL1 = 113
};

enum gcn_mtbuf_t : uint8_t
{
    GCN_TBUFFER_LOAD_FORMAT_X = 0,
    GCN_TBUFFER_LOAD_FORMAT_XY = 1,
    GCN_TBUFFER_LOAD_FORMAT_XYZ = 2,
    GCN_TBUFFER_LOAD_FORMAT_XYZW = 3,
    GCN_TBUFFER_STORE_FORMAT_X = 4,
    GCN_TBUFFER_STORE_FORMAT_XY = 5,
    GCN_TBUFFER_STORE_FORMAT_XYZ = 6,
    GCN_TBUFFER_STORE_FORMAT_XYZW = 7
};

enum gcn_mimg_t : uint8_t
{
    GCN_IMAGE_LOAD = 0,
    GCN_IMAGE_LOAD_MIP = 1,
    GCN_IMAGE_LOAD_PCK = 2,
    GCN_IMAGE_LOAD_PCK_SGN = 3,
    GCN_IMAGE_LOAD_MIP_PCK = 4,
    GCN_IMAGE_LOAD_MIP_PCK_SGN = 5,
    GCN_IMAGE_STORE = 8,
    GCN_IMAGE_STORE_MIP = 9,
    GCN_IMAGE_STORE_PCK = 10,
    GCN_IMAGE_STORE_MIP_PCK = 11,
    GCN_IMAGE_GET_RESINFO = 14,
    GCN_IMAGE_ATOMIC_SWAP = 15,
    GCN_IMAGE_ATOMIC_CMPSWAP = 16,
    GCN_IMAGE_ATOMIC_ADD = 17,
    GCN_IMAGE_ATOMIC_SUB = 18,
    GCN_IMAGE_ATOMIC_SMIN = 20,
    GCN_IMAGE_ATOMIC_UMIN = 21,
    GCN_IMAGE_ATOMIC_SMAX = 22,
    GCN_IMAGE_ATOMIC_UMAX = 23,
    GCN_IMAGE_ATOMIC_AND = 24,
    GCN_IMAGE_ATOMIC_OR = 25,
    GCN_IMAGE_ATOMIC_XOR = 26,
    GCN_IMAGE_ATOMIC_INC = 27,
    GCN_IMAGE_ATOMIC_DEC = 28,
    GCN_IMAGE_ATOMIC_FCMPSWAP = 29,
    GCN_IMAGE_ATOMIC_FMIN = 30,
    GCN_IMAGE_ATOMIC_FMAX = 31,
    GCN_IMAGE_SAMPLE = 32,
    GCN_IMAGE_SAMPLE_CL = 33,
    GCN_IMAGE_SAMPLE_D = 34,
    GCN_IMAGE_SAMPLE_D_CL = 35,
    GCN_IMAGE_SAMPLE_L = 36,
    GCN_IMAGE_SAMPLE_B = 37,
    GCN_IMAGE_SAMPLE_B_CL = 38,
    GCN_IMAGE_SAMPLE_LZ = 39,
    GCN_IMAGE_SAMPLE_C = 40,
    GCN_IMAGE_SAMPLE_C_CL = 41,
    GCN_IMAGE_SAMPLE_C_D = 42,
    GCN_IMAGE_SAMPLE_C_D_CL = 43,
    GCN_IMAGE_SAMPLE_C_L = 44,
    GCN_IMAGE_SAMPLE_C_B = 45,
    GCN_IMAGE_SAMPLE_C_B_CL = 46,
    GCN_IMAGE_SAMPLE_C_LZ = 47,
    GCN_IMAGE_SAMPLE_O = 48,
    GCN_IMAGE_SAMPLE_CL_O = 49,
    GCN_IMAGE_SAMPLE_D_O = 50,
    GCN_IMAGE_SAMPLE_D_CL_O = 51,
    GCN_IMAGE_SAMPLE_L_O = 52,
    GCN_IMAGE_SAMPLE_B_O = 53,
    GCN_IMAGE_SAMPLE_B_CL_O = 54,
    GCN_IMAGE_SAMPLE_LZ_O = 55,
    GCN_IMAGE_SAMPLE_C_O = 56,
    GCN_IMAGE_SAMPLE_C_CL_O = 57,
    GCN_IMAGE_SAMPLE_C_D_O = 58,
    GCN_IMAGE_SAMPLE_C_D_CL_O = 59,
    GCN_IMAGE_SAMPLE_C_L_O = 60,
    GCN_IMAGE_SAMPLE_C_B_O = 61,
    GCN_IMAGE_SAMPLE_C_B_CL_O = 62,
    GCN_IMAGE_SAMPLE_C_LZ_O = 63,
    GCN_IMAGE_GATHER4 = 64,
    GCN_IMAGE_GATHER4_CL = 65,
    GCN_IMAGE_GATHER4_L = 68,
    GCN_IMAGE_GATHER4_B = 69,
    GCN_IMAGE_GATHER4_B_CL = 70,
    GCN_IMAGE_GATHER4_LZ = 71,
    GCN_IMAGE_GATHER4_C = 72,
    GCN_IMAGE_GATHER4_C_CL = 73,
    GCN_IMAGE_GATHER4_C_L = 76,
    GCN_IMAGE_GATHER4_C_B = 77,
    GCN_IMAGE_GATHER4_C_B_CL = 78,
    GCN_IMAGE_GATHER4_C_LZ = 79,
    GCN_IMAGE_GATHER4_O = 80,
    GCN_IMAGE_GATHER4_CL_O = 81,
    GCN_IMAGE_GATHER4_L_O = 84,
    GCN_IMAGE_GATHER4_B_O = 85,
    GCN_IMAGE_GATHER4_B_CL_O = 86,
    GCN_IMAGE_GATHER4_LZ_O = 87,
    GCN_IMAGE_GATHER4_C_O = 88,
    GCN_IMAGE_GATHER4_C_CL_O = 89,
    GCN_IMAGE_GATHER4_C_L_O = 92,
    GCN_IMAGE_GATHER4_C_B_O = 93,
    GCN_IMAGE_GATHER4_C_B_CL_O = 94,
    GCN_IMAGE_GATHER4_C_LZ_O = 95,
    GCN_IMAGE_GET_LOD = 96,
    GCN_IMAGE_SAMPLE_CD = 104,
    GCN_IMAGE_SAMPLE_CD_CL = 105,
    GCN_IMAGE_SAMPLE_C_CD = 106,
    GCN_IMAGE_SAMPLE_C_CD_CL = 107,
    GCN_IMAGE_SAMPLE_CD_O = 108,
    GCN_IMAGE_SAMPLE_CD_CL_O = 109,
    GCN_IMAGE_SAMPLE_C_CD_O = 110,
    GCN_IMAGE_SAMPLE_C_CD_CL_O = 111
};

struct gcn_code_t
{
    uint32_t* words;
    uint32_t  capacity;
    uint32_t  count;
    bool      overflow;
    bool      invalid;
};

struct gcn_vop3_args_t
{
    uint16_t op;
    uint8_t  vdst;
    uint8_t  sdst;
    uint16_t src0;
    uint16_t src1;
    uint16_t src2;
    uint8_t  abs;
    uint8_t  neg;
    uint8_t  omod;
    bool     clamp;
};

struct gcn_buffer_t
{
    uint8_t  vdata;
    uint8_t  vaddr;
    uint8_t  srsrc;
    uint16_t soffset;
    uint16_t offset;
    bool     offen;
    bool     idxen;
    bool     glc;
    bool     slc;
    bool     tfe;
    bool     addr64;
    bool     lds;
    uint8_t  dfmt;
    uint8_t  nfmt;
};

struct gcn_image_t
{
    uint8_t vdata;
    uint8_t vaddr;
    uint8_t srsrc;
    uint8_t ssamp;
    uint8_t dmask;
    bool    unorm;
    bool    glc;
    bool    slc;
    bool    da;
    bool    r128;
    bool    tfe;
    bool    lwe;
};

struct gcn_export_t
{
    uint8_t target;
    uint8_t enable;
    uint8_t vsrc[4];
    bool    compressed;
    bool    done;
    bool    valid_mask;
};

void gcn_code_init(gcn_code_t* code, uint32_t* words, uint32_t capacity);
bool gcn_code_ok(const gcn_code_t* code);
void gcn_emit_word(gcn_code_t* code, uint32_t word);

uint16_t gcn_constant(uint32_t bits);
bool gcn_is_vgpr(uint16_t operand);
bool gcn_needs_literal(uint16_t operand);

void gcn_sop1(gcn_code_t* code, gcn_sop1_t op, uint8_t sdst, uint16_t ssrc0, uint32_t literal = 0);
void gcn_sop2(gcn_code_t* code, gcn_sop2_t op, uint8_t sdst, uint16_t ssrc0, uint16_t ssrc1, uint32_t literal = 0);
void gcn_sopc(gcn_code_t* code, gcn_sopc_t op, uint16_t ssrc0, uint16_t ssrc1, uint32_t literal = 0);
void gcn_sopk(gcn_code_t* code, gcn_sopk_t op, uint8_t sdst, uint16_t simm16);
void gcn_sopk_imm32(gcn_code_t* code, gcn_sopk_t op, uint16_t simm16, uint32_t imm32);
void gcn_sopp(gcn_code_t* code, gcn_sopp_t op, uint16_t simm16);
uint32_t gcn_branch(gcn_code_t* code, gcn_sopp_t op);
bool gcn_patch_branch(gcn_code_t* code, uint32_t branch, uint32_t target);

void gcn_smrd(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, uint8_t offset_dwords);
void gcn_smrd_sgpr(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, uint8_t offset_sgpr);
void gcn_smrd_literal(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, uint32_t offset_dwords);

void gcn_vop1(gcn_code_t* code, gcn_vop1_t op, uint8_t vdst, uint16_t src0, uint32_t literal = 0);
void gcn_vop2(gcn_code_t* code, gcn_vop2_t op, uint8_t vdst, uint16_t src0, uint8_t vsrc1, uint32_t literal = 0);
void gcn_vop2_constant(gcn_code_t* code, gcn_vop2_t op, uint8_t vdst, uint16_t src0, uint8_t vsrc1, uint32_t constant);
void gcn_vopc_e32(gcn_code_t* code, uint8_t op, uint16_t src0, uint8_t vsrc1, uint32_t literal = 0);
void gcn_vop3(gcn_code_t* code, const gcn_vop3_args_t* args);
void gcn_vop3a(gcn_code_t* code, uint16_t op, uint8_t vdst, uint16_t src0, uint16_t src1, uint16_t src2);
void gcn_vop3b(gcn_code_t* code, uint16_t op, uint8_t vdst, uint8_t sdst, uint16_t src0, uint16_t src1, uint16_t src2);
bool gcn_vop3_has_sdst(uint16_t op);

void gcn_vintrp(gcn_code_t* code, gcn_vintrp_t op, uint8_t vdst, uint8_t vsrc, uint8_t attribute, uint8_t channel);
void gcn_ds(gcn_code_t* code, gcn_ds_t op, uint8_t vdst, uint8_t addr, uint8_t data0, uint8_t data1, uint8_t offset0, uint8_t offset1, bool gds);
void gcn_mubuf(gcn_code_t* code, gcn_mubuf_t op, const gcn_buffer_t* args);
void gcn_mtbuf(gcn_code_t* code, gcn_mtbuf_t op, const gcn_buffer_t* args);
void gcn_mimg(gcn_code_t* code, gcn_mimg_t op, const gcn_image_t* args);
void gcn_exp(gcn_code_t* code, const gcn_export_t* args);

size_t gcn_opcode_name(gcn_format_t format, uint32_t op, char* out, size_t size);
