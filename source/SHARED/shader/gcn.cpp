#include "SHARED/shader/gcn.hpp"

#include <string.h>

struct gcn_name_t
{
    uint16_t    op;
    const char* name;
};

static const gcn_name_t SOP1_NAMES[] = {
    { GCN_S_MOV_B32, "s_mov_b32" },
    { GCN_S_MOV_B64, "s_mov_b64" },
    { GCN_S_CMOV_B32, "s_cmov_b32" },
    { GCN_S_CMOV_B64, "s_cmov_b64" },
    { GCN_S_NOT_B32, "s_not_b32" },
    { GCN_S_NOT_B64, "s_not_b64" },
    { GCN_S_WQM_B32, "s_wqm_b32" },
    { GCN_S_WQM_B64, "s_wqm_b64" },
    { GCN_S_BREV_B32, "s_brev_b32" },
    { GCN_S_BREV_B64, "s_brev_b64" },
    { GCN_S_BCNT0_I32_B32, "s_bcnt0_i32_b32" },
    { GCN_S_BCNT0_I32_B64, "s_bcnt0_i32_b64" },
    { GCN_S_BCNT1_I32_B32, "s_bcnt1_i32_b32" },
    { GCN_S_BCNT1_I32_B64, "s_bcnt1_i32_b64" },
    { GCN_S_FF0_I32_B32, "s_ff0_i32_b32" },
    { GCN_S_FF0_I32_B64, "s_ff0_i32_b64" },
    { GCN_S_FF1_I32_B32, "s_ff1_i32_b32" },
    { GCN_S_FF1_I32_B64, "s_ff1_i32_b64" },
    { GCN_S_FLBIT_I32_B32, "s_flbit_i32_b32" },
    { GCN_S_FLBIT_I32_B64, "s_flbit_i32_b64" },
    { GCN_S_FLBIT_I32, "s_flbit_i32" },
    { GCN_S_FLBIT_I32_I64, "s_flbit_i32_i64" },
    { GCN_S_SEXT_I32_I8, "s_sext_i32_i8" },
    { GCN_S_SEXT_I32_I16, "s_sext_i32_i16" },
    { GCN_S_BITSET0_B32, "s_bitset0_b32" },
    { GCN_S_BITSET0_B64, "s_bitset0_b64" },
    { GCN_S_BITSET1_B32, "s_bitset1_b32" },
    { GCN_S_BITSET1_B64, "s_bitset1_b64" },
    { GCN_S_GETPC_B64, "s_getpc_b64" },
    { GCN_S_SETPC_B64, "s_setpc_b64" },
    { GCN_S_SWAPPC_B64, "s_swappc_b64" },
    { GCN_S_RFE_B64, "s_rfe_b64" },
    { GCN_S_AND_SAVEEXEC_B64, "s_and_saveexec_b64" },
    { GCN_S_OR_SAVEEXEC_B64, "s_or_saveexec_b64" },
    { GCN_S_XOR_SAVEEXEC_B64, "s_xor_saveexec_b64" },
    { GCN_S_ANDN2_SAVEEXEC_B64, "s_andn2_saveexec_b64" },
    { GCN_S_ORN2_SAVEEXEC_B64, "s_orn2_saveexec_b64" },
    { GCN_S_NAND_SAVEEXEC_B64, "s_nand_saveexec_b64" },
    { GCN_S_NOR_SAVEEXEC_B64, "s_nor_saveexec_b64" },
    { GCN_S_XNOR_SAVEEXEC_B64, "s_xnor_saveexec_b64" },
    { GCN_S_QUADMASK_B32, "s_quadmask_b32" },
    { GCN_S_QUADMASK_B64, "s_quadmask_b64" },
    { GCN_S_MOVRELS_B32, "s_movrels_b32" },
    { GCN_S_MOVRELS_B64, "s_movrels_b64" },
    { GCN_S_MOVRELD_B32, "s_movreld_b32" },
    { GCN_S_MOVRELD_B64, "s_movreld_b64" },
    { GCN_S_CBRANCH_JOIN, "s_cbranch_join" },
    { GCN_S_ABS_I32, "s_abs_i32" },
    { GCN_S_MOV_FED_B32, "s_mov_fed_b32" },
};

static const gcn_name_t SOP2_NAMES[] = {
    { GCN_S_ADD_U32, "s_add_u32" },
    { GCN_S_SUB_U32, "s_sub_u32" },
    { GCN_S_ADD_I32, "s_add_i32" },
    { GCN_S_SUB_I32, "s_sub_i32" },
    { GCN_S_ADDC_U32, "s_addc_u32" },
    { GCN_S_SUBB_U32, "s_subb_u32" },
    { GCN_S_MIN_I32, "s_min_i32" },
    { GCN_S_MIN_U32, "s_min_u32" },
    { GCN_S_MAX_I32, "s_max_i32" },
    { GCN_S_MAX_U32, "s_max_u32" },
    { GCN_S_CSELECT_B32, "s_cselect_b32" },
    { GCN_S_CSELECT_B64, "s_cselect_b64" },
    { GCN_S_AND_B32, "s_and_b32" },
    { GCN_S_AND_B64, "s_and_b64" },
    { GCN_S_OR_B32, "s_or_b32" },
    { GCN_S_OR_B64, "s_or_b64" },
    { GCN_S_XOR_B32, "s_xor_b32" },
    { GCN_S_XOR_B64, "s_xor_b64" },
    { GCN_S_ANDN2_B32, "s_andn2_b32" },
    { GCN_S_ANDN2_B64, "s_andn2_b64" },
    { GCN_S_ORN2_B32, "s_orn2_b32" },
    { GCN_S_ORN2_B64, "s_orn2_b64" },
    { GCN_S_NAND_B32, "s_nand_b32" },
    { GCN_S_NAND_B64, "s_nand_b64" },
    { GCN_S_NOR_B32, "s_nor_b32" },
    { GCN_S_NOR_B64, "s_nor_b64" },
    { GCN_S_XNOR_B32, "s_xnor_b32" },
    { GCN_S_XNOR_B64, "s_xnor_b64" },
    { GCN_S_LSHL_B32, "s_lshl_b32" },
    { GCN_S_LSHL_B64, "s_lshl_b64" },
    { GCN_S_LSHR_B32, "s_lshr_b32" },
    { GCN_S_LSHR_B64, "s_lshr_b64" },
    { GCN_S_ASHR_I32, "s_ashr_i32" },
    { GCN_S_ASHR_I64, "s_ashr_i64" },
    { GCN_S_BFM_B32, "s_bfm_b32" },
    { GCN_S_BFM_B64, "s_bfm_b64" },
    { GCN_S_MUL_I32, "s_mul_i32" },
    { GCN_S_BFE_U32, "s_bfe_u32" },
    { GCN_S_BFE_I32, "s_bfe_i32" },
    { GCN_S_BFE_U64, "s_bfe_u64" },
    { GCN_S_BFE_I64, "s_bfe_i64" },
    { GCN_S_CBRANCH_G_FORK, "s_cbranch_g_fork" },
    { GCN_S_ABSDIFF_I32, "s_absdiff_i32" },
};

static const gcn_name_t SOPC_NAMES[] = {
    { GCN_S_CMP_EQ_I32, "s_cmp_eq_i32" },
    { GCN_S_CMP_LG_I32, "s_cmp_lg_i32" },
    { GCN_S_CMP_GT_I32, "s_cmp_gt_i32" },
    { GCN_S_CMP_GE_I32, "s_cmp_ge_i32" },
    { GCN_S_CMP_LT_I32, "s_cmp_lt_i32" },
    { GCN_S_CMP_LE_I32, "s_cmp_le_i32" },
    { GCN_S_CMP_EQ_U32, "s_cmp_eq_u32" },
    { GCN_S_CMP_LG_U32, "s_cmp_lg_u32" },
    { GCN_S_CMP_GT_U32, "s_cmp_gt_u32" },
    { GCN_S_CMP_GE_U32, "s_cmp_ge_u32" },
    { GCN_S_CMP_LT_U32, "s_cmp_lt_u32" },
    { GCN_S_CMP_LE_U32, "s_cmp_le_u32" },
    { GCN_S_BITCMP0_B32, "s_bitcmp0_b32" },
    { GCN_S_BITCMP1_B32, "s_bitcmp1_b32" },
    { GCN_S_BITCMP0_B64, "s_bitcmp0_b64" },
    { GCN_S_BITCMP1_B64, "s_bitcmp1_b64" },
    { GCN_S_SETVSKIP, "s_setvskip" },
};

static const gcn_name_t SOPK_NAMES[] = {
    { GCN_S_MOVK_I32, "s_movk_i32" },
    { GCN_S_CMOVK_I32, "s_cmovk_i32" },
    { GCN_S_CMPK_EQ_I32, "s_cmpk_eq_i32" },
    { GCN_S_CMPK_LG_I32, "s_cmpk_lg_i32" },
    { GCN_S_CMPK_GT_I32, "s_cmpk_gt_i32" },
    { GCN_S_CMPK_GE_I32, "s_cmpk_ge_i32" },
    { GCN_S_CMPK_LT_I32, "s_cmpk_lt_i32" },
    { GCN_S_CMPK_LE_I32, "s_cmpk_le_i32" },
    { GCN_S_CMPK_EQ_U32, "s_cmpk_eq_u32" },
    { GCN_S_CMPK_LG_U32, "s_cmpk_lg_u32" },
    { GCN_S_CMPK_GT_U32, "s_cmpk_gt_u32" },
    { GCN_S_CMPK_GE_U32, "s_cmpk_ge_u32" },
    { GCN_S_CMPK_LT_U32, "s_cmpk_lt_u32" },
    { GCN_S_CMPK_LE_U32, "s_cmpk_le_u32" },
    { GCN_S_ADDK_I32, "s_addk_i32" },
    { GCN_S_MULK_I32, "s_mulk_i32" },
    { GCN_S_CBRANCH_I_FORK, "s_cbranch_i_fork" },
    { GCN_S_GETREG_B32, "s_getreg_b32" },
    { GCN_S_SETREG_B32, "s_setreg_b32" },
    { GCN_S_SETREG_IMM32_B32, "s_setreg_imm32_b32" },
};

static const gcn_name_t SOPP_NAMES[] = {
    { GCN_S_NOP, "s_nop" },
    { GCN_S_ENDPGM, "s_endpgm" },
    { GCN_S_BRANCH, "s_branch" },
    { GCN_S_CBRANCH_SCC0, "s_cbranch_scc0" },
    { GCN_S_CBRANCH_SCC1, "s_cbranch_scc1" },
    { GCN_S_CBRANCH_VCCZ, "s_cbranch_vccz" },
    { GCN_S_CBRANCH_VCCNZ, "s_cbranch_vccnz" },
    { GCN_S_CBRANCH_EXECZ, "s_cbranch_execz" },
    { GCN_S_CBRANCH_EXECNZ, "s_cbranch_execnz" },
    { GCN_S_BARRIER, "s_barrier" },
    { GCN_S_WAITCNT, "s_waitcnt" },
    { GCN_S_SETHALT, "s_sethalt" },
    { GCN_S_SLEEP, "s_sleep" },
    { GCN_S_SETPRIO, "s_setprio" },
    { GCN_S_SENDMSG, "s_sendmsg" },
    { GCN_S_SENDMSGHALT, "s_sendmsghalt" },
    { GCN_S_TRAP, "s_trap" },
    { GCN_S_ICACHE_INV, "s_icache_inv" },
    { GCN_S_INCPERFLEVEL, "s_incperflevel" },
    { GCN_S_DECPERFLEVEL, "s_decperflevel" },
    { GCN_S_TTRACEDATA, "s_ttracedata" },
    { GCN_S_CBRANCH_CDBGSYS, "s_cbranch_cdbgsys" },
    { GCN_S_CBRANCH_CDBGUSER, "s_cbranch_cdbguser" },
    { GCN_S_CBRANCH_CDBGSYS_OR_USER, "s_cbranch_cdbgsys_or_user" },
    { GCN_S_CBRANCH_CDBGSYS_AND_USER, "s_cbranch_cdbgsys_and_user" },
};

static const gcn_name_t SMRD_NAMES[] = {
    { GCN_S_LOAD_DWORD, "s_load_dword" },
    { GCN_S_LOAD_DWORDX2, "s_load_dwordx2" },
    { GCN_S_LOAD_DWORDX4, "s_load_dwordx4" },
    { GCN_S_LOAD_DWORDX8, "s_load_dwordx8" },
    { GCN_S_LOAD_DWORDX16, "s_load_dwordx16" },
    { GCN_S_BUFFER_LOAD_DWORD, "s_buffer_load_dword" },
    { GCN_S_BUFFER_LOAD_DWORDX2, "s_buffer_load_dwordx2" },
    { GCN_S_BUFFER_LOAD_DWORDX4, "s_buffer_load_dwordx4" },
    { GCN_S_BUFFER_LOAD_DWORDX8, "s_buffer_load_dwordx8" },
    { GCN_S_BUFFER_LOAD_DWORDX16, "s_buffer_load_dwordx16" },
    { GCN_S_DCACHE_INV_VOL, "s_dcache_inv_vol" },
    { GCN_S_MEMTIME, "s_memtime" },
    { GCN_S_DCACHE_INV, "s_dcache_inv" },
};

static const gcn_name_t VOP1_NAMES[] = {
    { GCN_V_NOP, "v_nop" },
    { GCN_V_MOV_B32, "v_mov_b32" },
    { GCN_V_READFIRSTLANE_B32, "v_readfirstlane_b32" },
    { GCN_V_CVT_I32_F64, "v_cvt_i32_f64" },
    { GCN_V_CVT_F64_I32, "v_cvt_f64_i32" },
    { GCN_V_CVT_F32_I32, "v_cvt_f32_i32" },
    { GCN_V_CVT_F32_U32, "v_cvt_f32_u32" },
    { GCN_V_CVT_U32_F32, "v_cvt_u32_f32" },
    { GCN_V_CVT_I32_F32, "v_cvt_i32_f32" },
    { GCN_V_MOV_FED_B32, "v_mov_fed_b32" },
    { GCN_V_CVT_F16_F32, "v_cvt_f16_f32" },
    { GCN_V_CVT_F32_F16, "v_cvt_f32_f16" },
    { GCN_V_CVT_RPI_I32_F32, "v_cvt_rpi_i32_f32" },
    { GCN_V_CVT_FLR_I32_F32, "v_cvt_flr_i32_f32" },
    { GCN_V_CVT_OFF_F32_I4, "v_cvt_off_f32_i4" },
    { GCN_V_CVT_F32_F64, "v_cvt_f32_f64" },
    { GCN_V_CVT_F64_F32, "v_cvt_f64_f32" },
    { GCN_V_CVT_F32_UBYTE0, "v_cvt_f32_ubyte0" },
    { GCN_V_CVT_F32_UBYTE1, "v_cvt_f32_ubyte1" },
    { GCN_V_CVT_F32_UBYTE2, "v_cvt_f32_ubyte2" },
    { GCN_V_CVT_F32_UBYTE3, "v_cvt_f32_ubyte3" },
    { GCN_V_CVT_U32_F64, "v_cvt_u32_f64" },
    { GCN_V_CVT_F64_U32, "v_cvt_f64_u32" },
    { GCN_V_TRUNC_F64, "v_trunc_f64" },
    { GCN_V_CEIL_F64, "v_ceil_f64" },
    { GCN_V_RNDNE_F64, "v_rndne_f64" },
    { GCN_V_FLOOR_F64, "v_floor_f64" },
    { GCN_V_FRACT_F32, "v_fract_f32" },
    { GCN_V_TRUNC_F32, "v_trunc_f32" },
    { GCN_V_CEIL_F32, "v_ceil_f32" },
    { GCN_V_RNDNE_F32, "v_rndne_f32" },
    { GCN_V_FLOOR_F32, "v_floor_f32" },
    { GCN_V_EXP_F32, "v_exp_f32" },
    { GCN_V_LOG_CLAMP_F32, "v_log_clamp_f32" },
    { GCN_V_LOG_F32, "v_log_f32" },
    { GCN_V_RCP_CLAMP_F32, "v_rcp_clamp_f32" },
    { GCN_V_RCP_LEGACY_F32, "v_rcp_legacy_f32" },
    { GCN_V_RCP_F32, "v_rcp_f32" },
    { GCN_V_RCP_IFLAG_F32, "v_rcp_iflag_f32" },
    { GCN_V_RSQ_CLAMP_F32, "v_rsq_clamp_f32" },
    { GCN_V_RSQ_LEGACY_F32, "v_rsq_legacy_f32" },
    { GCN_V_RSQ_F32, "v_rsq_f32" },
    { GCN_V_RCP_F64, "v_rcp_f64" },
    { GCN_V_RCP_CLAMP_F64, "v_rcp_clamp_f64" },
    { GCN_V_RSQ_F64, "v_rsq_f64" },
    { GCN_V_RSQ_CLAMP_F64, "v_rsq_clamp_f64" },
    { GCN_V_SQRT_F32, "v_sqrt_f32" },
    { GCN_V_SQRT_F64, "v_sqrt_f64" },
    { GCN_V_SIN_F32, "v_sin_f32" },
    { GCN_V_COS_F32, "v_cos_f32" },
    { GCN_V_NOT_B32, "v_not_b32" },
    { GCN_V_BFREV_B32, "v_bfrev_b32" },
    { GCN_V_FFBH_U32, "v_ffbh_u32" },
    { GCN_V_FFBL_B32, "v_ffbl_b32" },
    { GCN_V_FFBH_I32, "v_ffbh_i32" },
    { GCN_V_FREXP_EXP_I32_F64, "v_frexp_exp_i32_f64" },
    { GCN_V_FREXP_MANT_F64, "v_frexp_mant_f64" },
    { GCN_V_FRACT_F64, "v_fract_f64" },
    { GCN_V_FREXP_EXP_I32_F32, "v_frexp_exp_i32_f32" },
    { GCN_V_FREXP_MANT_F32, "v_frexp_mant_f32" },
    { GCN_V_CLREXCP, "v_clrexcp" },
    { GCN_V_MOVRELD_B32, "v_movreld_b32" },
    { GCN_V_MOVRELS_B32, "v_movrels_b32" },
    { GCN_V_MOVRELSD_B32, "v_movrelsd_b32" },
    { GCN_V_LOG_LEGACY_F32, "v_log_legacy_f32" },
    { GCN_V_EXP_LEGACY_F32, "v_exp_legacy_f32" },
};

static const gcn_name_t VOP2_NAMES[] = {
    { GCN_V_CNDMASK_B32, "v_cndmask_b32" },
    { GCN_V_READLANE_B32, "v_readlane_b32" },
    { GCN_V_WRITELANE_B32, "v_writelane_b32" },
    { GCN_V_ADD_F32, "v_add_f32" },
    { GCN_V_SUB_F32, "v_sub_f32" },
    { GCN_V_SUBREV_F32, "v_subrev_f32" },
    { GCN_V_MAC_LEGACY_F32, "v_mac_legacy_f32" },
    { GCN_V_MUL_LEGACY_F32, "v_mul_legacy_f32" },
    { GCN_V_MUL_F32, "v_mul_f32" },
    { GCN_V_MUL_I32_I24, "v_mul_i32_i24" },
    { GCN_V_MUL_HI_I32_I24, "v_mul_hi_i32_i24" },
    { GCN_V_MUL_U32_U24, "v_mul_u32_u24" },
    { GCN_V_MUL_HI_U32_U24, "v_mul_hi_u32_u24" },
    { GCN_V_MIN_LEGACY_F32, "v_min_legacy_f32" },
    { GCN_V_MAX_LEGACY_F32, "v_max_legacy_f32" },
    { GCN_V_MIN_F32, "v_min_f32" },
    { GCN_V_MAX_F32, "v_max_f32" },
    { GCN_V_MIN_I32, "v_min_i32" },
    { GCN_V_MAX_I32, "v_max_i32" },
    { GCN_V_MIN_U32, "v_min_u32" },
    { GCN_V_MAX_U32, "v_max_u32" },
    { GCN_V_LSHR_B32, "v_lshr_b32" },
    { GCN_V_LSHRREV_B32, "v_lshrrev_b32" },
    { GCN_V_ASHR_I32, "v_ashr_i32" },
    { GCN_V_ASHRREV_I32, "v_ashrrev_i32" },
    { GCN_V_LSHL_B32, "v_lshl_b32" },
    { GCN_V_LSHLREV_B32, "v_lshlrev_b32" },
    { GCN_V_AND_B32, "v_and_b32" },
    { GCN_V_OR_B32, "v_or_b32" },
    { GCN_V_XOR_B32, "v_xor_b32" },
    { GCN_V_BFM_B32, "v_bfm_b32" },
    { GCN_V_MAC_F32, "v_mac_f32" },
    { GCN_V_MADMK_F32, "v_madmk_f32" },
    { GCN_V_MADAK_F32, "v_madak_f32" },
    { GCN_V_BCNT_U32_B32, "v_bcnt_u32_b32" },
    { GCN_V_MBCNT_LO_U32_B32, "v_mbcnt_lo_u32_b32" },
    { GCN_V_MBCNT_HI_U32_B32, "v_mbcnt_hi_u32_b32" },
    { GCN_V_ADD_I32, "v_add_i32" },
    { GCN_V_SUB_I32, "v_sub_i32" },
    { GCN_V_SUBREV_I32, "v_subrev_i32" },
    { GCN_V_ADDC_U32, "v_addc_u32" },
    { GCN_V_SUBB_U32, "v_subb_u32" },
    { GCN_V_SUBBREV_U32, "v_subbrev_u32" },
    { GCN_V_LDEXP_F32, "v_ldexp_f32" },
    { GCN_V_CVT_PKACCUM_U8_F32, "v_cvt_pkaccum_u8_f32" },
    { GCN_V_CVT_PKNORM_I16_F32, "v_cvt_pknorm_i16_f32" },
    { GCN_V_CVT_PKNORM_U16_F32, "v_cvt_pknorm_u16_f32" },
    { GCN_V_CVT_PKRTZ_F16_F32, "v_cvt_pkrtz_f16_f32" },
    { GCN_V_CVT_PK_U16_U32, "v_cvt_pk_u16_u32" },
    { GCN_V_CVT_PK_I16_I32, "v_cvt_pk_i16_i32" },
};

static const gcn_name_t VOP3_NAMES[] = {
    { GCN_V_MAD_LEGACY_F32, "v_mad_legacy_f32" },
    { GCN_V_MAD_F32, "v_mad_f32" },
    { GCN_V_MAD_I32_I24, "v_mad_i32_i24" },
    { GCN_V_MAD_U32_U24, "v_mad_u32_u24" },
    { GCN_V_CUBEID_F32, "v_cubeid_f32" },
    { GCN_V_CUBESC_F32, "v_cubesc_f32" },
    { GCN_V_CUBETC_F32, "v_cubetc_f32" },
    { GCN_V_CUBEMA_F32, "v_cubema_f32" },
    { GCN_V_BFE_U32, "v_bfe_u32" },
    { GCN_V_BFE_I32, "v_bfe_i32" },
    { GCN_V_BFI_B32, "v_bfi_b32" },
    { GCN_V_FMA_F32, "v_fma_f32" },
    { GCN_V_FMA_F64, "v_fma_f64" },
    { GCN_V_LERP_U8, "v_lerp_u8" },
    { GCN_V_ALIGNBIT_B32, "v_alignbit_b32" },
    { GCN_V_ALIGNBYTE_B32, "v_alignbyte_b32" },
    { GCN_V_MULLIT_F32, "v_mullit_f32" },
    { GCN_V_MIN3_F32, "v_min3_f32" },
    { GCN_V_MIN3_I32, "v_min3_i32" },
    { GCN_V_MIN3_U32, "v_min3_u32" },
    { GCN_V_MAX3_F32, "v_max3_f32" },
    { GCN_V_MAX3_I32, "v_max3_i32" },
    { GCN_V_MAX3_U32, "v_max3_u32" },
    { GCN_V_MED3_F32, "v_med3_f32" },
    { GCN_V_MED3_I32, "v_med3_i32" },
    { GCN_V_MED3_U32, "v_med3_u32" },
    { GCN_V_SAD_U8, "v_sad_u8" },
    { GCN_V_SAD_HI_U8, "v_sad_hi_u8" },
    { GCN_V_SAD_U16, "v_sad_u16" },
    { GCN_V_SAD_U32, "v_sad_u32" },
    { GCN_V_CVT_PK_U8_F32, "v_cvt_pk_u8_f32" },
    { GCN_V_DIV_FIXUP_F32, "v_div_fixup_f32" },
    { GCN_V_DIV_FIXUP_F64, "v_div_fixup_f64" },
    { GCN_V_LSHL_B64, "v_lshl_b64" },
    { GCN_V_LSHR_B64, "v_lshr_b64" },
    { GCN_V_ASHR_I64, "v_ashr_i64" },
    { GCN_V_ADD_F64, "v_add_f64" },
    { GCN_V_MUL_F64, "v_mul_f64" },
    { GCN_V_MIN_F64, "v_min_f64" },
    { GCN_V_MAX_F64, "v_max_f64" },
    { GCN_V_LDEXP_F64, "v_ldexp_f64" },
    { GCN_V_MUL_LO_U32, "v_mul_lo_u32" },
    { GCN_V_MUL_HI_U32, "v_mul_hi_u32" },
    { GCN_V_MUL_LO_I32, "v_mul_lo_i32" },
    { GCN_V_MUL_HI_I32, "v_mul_hi_i32" },
    { GCN_V_DIV_SCALE_F32, "v_div_scale_f32" },
    { GCN_V_DIV_SCALE_F64, "v_div_scale_f64" },
    { GCN_V_DIV_FMAS_F32, "v_div_fmas_f32" },
    { GCN_V_DIV_FMAS_F64, "v_div_fmas_f64" },
    { GCN_V_MSAD_U8, "v_msad_u8" },
    { GCN_V_QSAD_PK_U16_U8, "v_qsad_pk_u16_u8" },
    { GCN_V_MQSAD_PK_U16_U8, "v_mqsad_pk_u16_u8" },
    { GCN_V_TRIG_PREOP_F64, "v_trig_preop_f64" },
    { GCN_V_MQSAD_U32_U8, "v_mqsad_u32_u8" },
    { GCN_V_MAD_U64_U32, "v_mad_u64_u32" },
    { GCN_V_MAD_I64_I32, "v_mad_i64_i32" },
};

static const gcn_name_t VINTRP_NAMES[] = {
    { GCN_V_INTERP_P1_F32, "v_interp_p1_f32" },
    { GCN_V_INTERP_P2_F32, "v_interp_p2_f32" },
    { GCN_V_INTERP_MOV_F32, "v_interp_mov_f32" },
};

static const gcn_name_t DS_NAMES[] = {
    { GCN_DS_ADD_U32, "ds_add_u32" },
    { GCN_DS_SUB_U32, "ds_sub_u32" },
    { GCN_DS_RSUB_U32, "ds_rsub_u32" },
    { GCN_DS_INC_U32, "ds_inc_u32" },
    { GCN_DS_DEC_U32, "ds_dec_u32" },
    { GCN_DS_MIN_I32, "ds_min_i32" },
    { GCN_DS_MAX_I32, "ds_max_i32" },
    { GCN_DS_MIN_U32, "ds_min_u32" },
    { GCN_DS_MAX_U32, "ds_max_u32" },
    { GCN_DS_AND_B32, "ds_and_b32" },
    { GCN_DS_OR_B32, "ds_or_b32" },
    { GCN_DS_XOR_B32, "ds_xor_b32" },
    { GCN_DS_MSKOR_B32, "ds_mskor_b32" },
    { GCN_DS_WRITE_B32, "ds_write_b32" },
    { GCN_DS_WRITE2_B32, "ds_write2_b32" },
    { GCN_DS_WRITE2ST64_B32, "ds_write2st64_b32" },
    { GCN_DS_CMPST_B32, "ds_cmpst_b32" },
    { GCN_DS_CMPST_F32, "ds_cmpst_f32" },
    { GCN_DS_MIN_F32, "ds_min_f32" },
    { GCN_DS_MAX_F32, "ds_max_f32" },
    { GCN_DS_NOP, "ds_nop" },
    { GCN_DS_WRITE_B8, "ds_write_b8" },
    { GCN_DS_WRITE_B16, "ds_write_b16" },
    { GCN_DS_ADD_RTN_U32, "ds_add_rtn_u32" },
    { GCN_DS_SUB_RTN_U32, "ds_sub_rtn_u32" },
    { GCN_DS_RSUB_RTN_U32, "ds_rsub_rtn_u32" },
    { GCN_DS_INC_RTN_U32, "ds_inc_rtn_u32" },
    { GCN_DS_DEC_RTN_U32, "ds_dec_rtn_u32" },
    { GCN_DS_MIN_RTN_I32, "ds_min_rtn_i32" },
    { GCN_DS_MAX_RTN_I32, "ds_max_rtn_i32" },
    { GCN_DS_MIN_RTN_U32, "ds_min_rtn_u32" },
    { GCN_DS_MAX_RTN_U32, "ds_max_rtn_u32" },
    { GCN_DS_AND_RTN_B32, "ds_and_rtn_b32" },
    { GCN_DS_OR_RTN_B32, "ds_or_rtn_b32" },
    { GCN_DS_XOR_RTN_B32, "ds_xor_rtn_b32" },
    { GCN_DS_MSKOR_RTN_B32, "ds_mskor_rtn_b32" },
    { GCN_DS_WRXCHG_RTN_B32, "ds_wrxchg_rtn_b32" },
    { GCN_DS_WRXCHG2_RTN_B32, "ds_wrxchg2_rtn_b32" },
    { GCN_DS_WRXCHG2ST64_RTN_B32, "ds_wrxchg2st64_rtn_b32" },
    { GCN_DS_CMPST_RTN_B32, "ds_cmpst_rtn_b32" },
    { GCN_DS_CMPST_RTN_F32, "ds_cmpst_rtn_f32" },
    { GCN_DS_MIN_RTN_F32, "ds_min_rtn_f32" },
    { GCN_DS_MAX_RTN_F32, "ds_max_rtn_f32" },
    { GCN_DS_WRAP_RTN_B32, "ds_wrap_rtn_b32" },
    { GCN_DS_SWIZZLE_B32, "ds_swizzle_b32" },
    { GCN_DS_READ_B32, "ds_read_b32" },
    { GCN_DS_READ2_B32, "ds_read2_b32" },
    { GCN_DS_READ2ST64_B32, "ds_read2st64_b32" },
    { GCN_DS_READ_I8, "ds_read_i8" },
    { GCN_DS_READ_U8, "ds_read_u8" },
    { GCN_DS_READ_I16, "ds_read_i16" },
    { GCN_DS_READ_U16, "ds_read_u16" },
    { GCN_DS_CONSUME, "ds_consume" },
    { GCN_DS_APPEND, "ds_append" },
    { GCN_DS_ADD_U64, "ds_add_u64" },
    { GCN_DS_SUB_U64, "ds_sub_u64" },
    { GCN_DS_RSUB_U64, "ds_rsub_u64" },
    { GCN_DS_INC_U64, "ds_inc_u64" },
    { GCN_DS_DEC_U64, "ds_dec_u64" },
    { GCN_DS_MIN_I64, "ds_min_i64" },
    { GCN_DS_MAX_I64, "ds_max_i64" },
    { GCN_DS_MIN_U64, "ds_min_u64" },
    { GCN_DS_MAX_U64, "ds_max_u64" },
    { GCN_DS_AND_B64, "ds_and_b64" },
    { GCN_DS_OR_B64, "ds_or_b64" },
    { GCN_DS_XOR_B64, "ds_xor_b64" },
    { GCN_DS_MSKOR_B64, "ds_mskor_b64" },
    { GCN_DS_WRITE_B64, "ds_write_b64" },
    { GCN_DS_WRITE2_B64, "ds_write2_b64" },
    { GCN_DS_WRITE2ST64_B64, "ds_write2st64_b64" },
    { GCN_DS_CMPST_B64, "ds_cmpst_b64" },
    { GCN_DS_CMPST_F64, "ds_cmpst_f64" },
    { GCN_DS_MIN_F64, "ds_min_f64" },
    { GCN_DS_MAX_F64, "ds_max_f64" },
    { GCN_DS_ADD_RTN_U64, "ds_add_rtn_u64" },
    { GCN_DS_SUB_RTN_U64, "ds_sub_rtn_u64" },
    { GCN_DS_RSUB_RTN_U64, "ds_rsub_rtn_u64" },
    { GCN_DS_INC_RTN_U64, "ds_inc_rtn_u64" },
    { GCN_DS_DEC_RTN_U64, "ds_dec_rtn_u64" },
    { GCN_DS_MIN_RTN_I64, "ds_min_rtn_i64" },
    { GCN_DS_MAX_RTN_I64, "ds_max_rtn_i64" },
    { GCN_DS_MIN_RTN_U64, "ds_min_rtn_u64" },
    { GCN_DS_MAX_RTN_U64, "ds_max_rtn_u64" },
    { GCN_DS_AND_RTN_B64, "ds_and_rtn_b64" },
    { GCN_DS_OR_RTN_B64, "ds_or_rtn_b64" },
    { GCN_DS_XOR_RTN_B64, "ds_xor_rtn_b64" },
    { GCN_DS_MSKOR_RTN_B64, "ds_mskor_rtn_b64" },
    { GCN_DS_WRXCHG_RTN_B64, "ds_wrxchg_rtn_b64" },
    { GCN_DS_WRXCHG2_RTN_B64, "ds_wrxchg2_rtn_b64" },
    { GCN_DS_WRXCHG2ST64_RTN_B64, "ds_wrxchg2st64_rtn_b64" },
    { GCN_DS_CMPST_RTN_B64, "ds_cmpst_rtn_b64" },
    { GCN_DS_CMPST_RTN_F64, "ds_cmpst_rtn_f64" },
    { GCN_DS_MIN_RTN_F64, "ds_min_rtn_f64" },
    { GCN_DS_MAX_RTN_F64, "ds_max_rtn_f64" },
    { GCN_DS_READ_B64, "ds_read_b64" },
    { GCN_DS_READ2_B64, "ds_read2_b64" },
    { GCN_DS_READ2ST64_B64, "ds_read2st64_b64" },
    { GCN_DS_CONDXCHG32_RTN_B64, "ds_condxchg32_rtn_b64" },
    { GCN_DS_ADD_SRC2_U32, "ds_add_src2_u32" },
    { GCN_DS_SUB_SRC2_U32, "ds_sub_src2_u32" },
    { GCN_DS_RSUB_SRC2_U32, "ds_rsub_src2_u32" },
    { GCN_DS_INC_SRC2_U32, "ds_inc_src2_u32" },
    { GCN_DS_DEC_SRC2_U32, "ds_dec_src2_u32" },
    { GCN_DS_MIN_SRC2_I32, "ds_min_src2_i32" },
    { GCN_DS_MAX_SRC2_I32, "ds_max_src2_i32" },
    { GCN_DS_MIN_SRC2_U32, "ds_min_src2_u32" },
    { GCN_DS_MAX_SRC2_U32, "ds_max_src2_u32" },
    { GCN_DS_AND_SRC2_B32, "ds_and_src2_b32" },
    { GCN_DS_OR_SRC2_B32, "ds_or_src2_b32" },
    { GCN_DS_XOR_SRC2_B32, "ds_xor_src2_b32" },
    { GCN_DS_WRITE_SRC2_B32, "ds_write_src2_b32" },
    { GCN_DS_MIN_SRC2_F32, "ds_min_src2_f32" },
    { GCN_DS_MAX_SRC2_F32, "ds_max_src2_f32" },
    { GCN_DS_ADD_SRC2_U64, "ds_add_src2_u64" },
    { GCN_DS_SUB_SRC2_U64, "ds_sub_src2_u64" },
    { GCN_DS_RSUB_SRC2_U64, "ds_rsub_src2_u64" },
    { GCN_DS_INC_SRC2_U64, "ds_inc_src2_u64" },
    { GCN_DS_DEC_SRC2_U64, "ds_dec_src2_u64" },
    { GCN_DS_MIN_SRC2_I64, "ds_min_src2_i64" },
    { GCN_DS_MAX_SRC2_I64, "ds_max_src2_i64" },
    { GCN_DS_MIN_SRC2_U64, "ds_min_src2_u64" },
    { GCN_DS_MAX_SRC2_U64, "ds_max_src2_u64" },
    { GCN_DS_AND_SRC2_B64, "ds_and_src2_b64" },
    { GCN_DS_OR_SRC2_B64, "ds_or_src2_b64" },
    { GCN_DS_XOR_SRC2_B64, "ds_xor_src2_b64" },
    { GCN_DS_WRITE_SRC2_B64, "ds_write_src2_b64" },
    { GCN_DS_MIN_SRC2_F64, "ds_min_src2_f64" },
    { GCN_DS_MAX_SRC2_F64, "ds_max_src2_f64" },
    { GCN_DS_WRITE_B96, "ds_write_b96" },
    { GCN_DS_WRITE_B128, "ds_write_b128" },
    { GCN_DS_CONDXCHG32_RTN_B128, "ds_condxchg32_rtn_b128" },
    { GCN_DS_READ_B96, "ds_read_b96" },
    { GCN_DS_READ_B128, "ds_read_b128" },
};

static const gcn_name_t MUBUF_NAMES[] = {
    { GCN_BUFFER_LOAD_FORMAT_X, "buffer_load_format_x" },
    { GCN_BUFFER_LOAD_FORMAT_XY, "buffer_load_format_xy" },
    { GCN_BUFFER_LOAD_FORMAT_XYZ, "buffer_load_format_xyz" },
    { GCN_BUFFER_LOAD_FORMAT_XYZW, "buffer_load_format_xyzw" },
    { GCN_BUFFER_STORE_FORMAT_X, "buffer_store_format_x" },
    { GCN_BUFFER_STORE_FORMAT_XY, "buffer_store_format_xy" },
    { GCN_BUFFER_STORE_FORMAT_XYZ, "buffer_store_format_xyz" },
    { GCN_BUFFER_STORE_FORMAT_XYZW, "buffer_store_format_xyzw" },
    { GCN_BUFFER_LOAD_UBYTE, "buffer_load_ubyte" },
    { GCN_BUFFER_LOAD_SBYTE, "buffer_load_sbyte" },
    { GCN_BUFFER_LOAD_USHORT, "buffer_load_ushort" },
    { GCN_BUFFER_LOAD_SSHORT, "buffer_load_sshort" },
    { GCN_BUFFER_LOAD_DWORD, "buffer_load_dword" },
    { GCN_BUFFER_LOAD_DWORDX2, "buffer_load_dwordx2" },
    { GCN_BUFFER_LOAD_DWORDX4, "buffer_load_dwordx4" },
    { GCN_BUFFER_LOAD_DWORDX3, "buffer_load_dwordx3" },
    { GCN_BUFFER_STORE_BYTE, "buffer_store_byte" },
    { GCN_BUFFER_STORE_SHORT, "buffer_store_short" },
    { GCN_BUFFER_STORE_DWORD, "buffer_store_dword" },
    { GCN_BUFFER_STORE_DWORDX2, "buffer_store_dwordx2" },
    { GCN_BUFFER_STORE_DWORDX4, "buffer_store_dwordx4" },
    { GCN_BUFFER_STORE_DWORDX3, "buffer_store_dwordx3" },
    { GCN_BUFFER_ATOMIC_SWAP, "buffer_atomic_swap" },
    { GCN_BUFFER_ATOMIC_CMPSWAP, "buffer_atomic_cmpswap" },
    { GCN_BUFFER_ATOMIC_ADD, "buffer_atomic_add" },
    { GCN_BUFFER_ATOMIC_SUB, "buffer_atomic_sub" },
    { GCN_BUFFER_ATOMIC_SMIN, "buffer_atomic_smin" },
    { GCN_BUFFER_ATOMIC_UMIN, "buffer_atomic_umin" },
    { GCN_BUFFER_ATOMIC_SMAX, "buffer_atomic_smax" },
    { GCN_BUFFER_ATOMIC_UMAX, "buffer_atomic_umax" },
    { GCN_BUFFER_ATOMIC_AND, "buffer_atomic_and" },
    { GCN_BUFFER_ATOMIC_OR, "buffer_atomic_or" },
    { GCN_BUFFER_ATOMIC_XOR, "buffer_atomic_xor" },
    { GCN_BUFFER_ATOMIC_INC, "buffer_atomic_inc" },
    { GCN_BUFFER_ATOMIC_DEC, "buffer_atomic_dec" },
    { GCN_BUFFER_ATOMIC_FCMPSWAP, "buffer_atomic_fcmpswap" },
    { GCN_BUFFER_ATOMIC_FMIN, "buffer_atomic_fmin" },
    { GCN_BUFFER_ATOMIC_FMAX, "buffer_atomic_fmax" },
    { GCN_BUFFER_ATOMIC_SWAP_X2, "buffer_atomic_swap_x2" },
    { GCN_BUFFER_ATOMIC_CMPSWAP_X2, "buffer_atomic_cmpswap_x2" },
    { GCN_BUFFER_ATOMIC_ADD_X2, "buffer_atomic_add_x2" },
    { GCN_BUFFER_ATOMIC_SUB_X2, "buffer_atomic_sub_x2" },
    { GCN_BUFFER_ATOMIC_SMIN_X2, "buffer_atomic_smin_x2" },
    { GCN_BUFFER_ATOMIC_UMIN_X2, "buffer_atomic_umin_x2" },
    { GCN_BUFFER_ATOMIC_SMAX_X2, "buffer_atomic_smax_x2" },
    { GCN_BUFFER_ATOMIC_UMAX_X2, "buffer_atomic_umax_x2" },
    { GCN_BUFFER_ATOMIC_AND_X2, "buffer_atomic_and_x2" },
    { GCN_BUFFER_ATOMIC_OR_X2, "buffer_atomic_or_x2" },
    { GCN_BUFFER_ATOMIC_XOR_X2, "buffer_atomic_xor_x2" },
    { GCN_BUFFER_ATOMIC_INC_X2, "buffer_atomic_inc_x2" },
    { GCN_BUFFER_ATOMIC_DEC_X2, "buffer_atomic_dec_x2" },
    { GCN_BUFFER_ATOMIC_FCMPSWAP_X2, "buffer_atomic_fcmpswap_x2" },
    { GCN_BUFFER_ATOMIC_FMIN_X2, "buffer_atomic_fmin_x2" },
    { GCN_BUFFER_ATOMIC_FMAX_X2, "buffer_atomic_fmax_x2" },
    { GCN_BUFFER_WBINVL1_VOL, "buffer_wbinvl1_vol" },
    { GCN_BUFFER_WBINVL1, "buffer_wbinvl1" },
};

static const gcn_name_t MTBUF_NAMES[] = {
    { GCN_TBUFFER_LOAD_FORMAT_X, "tbuffer_load_format_x" },
    { GCN_TBUFFER_LOAD_FORMAT_XY, "tbuffer_load_format_xy" },
    { GCN_TBUFFER_LOAD_FORMAT_XYZ, "tbuffer_load_format_xyz" },
    { GCN_TBUFFER_LOAD_FORMAT_XYZW, "tbuffer_load_format_xyzw" },
    { GCN_TBUFFER_STORE_FORMAT_X, "tbuffer_store_format_x" },
    { GCN_TBUFFER_STORE_FORMAT_XY, "tbuffer_store_format_xy" },
    { GCN_TBUFFER_STORE_FORMAT_XYZ, "tbuffer_store_format_xyz" },
    { GCN_TBUFFER_STORE_FORMAT_XYZW, "tbuffer_store_format_xyzw" },
};

static const gcn_name_t MIMG_NAMES[] = {
    { GCN_IMAGE_LOAD, "image_load" },
    { GCN_IMAGE_LOAD_MIP, "image_load_mip" },
    { GCN_IMAGE_LOAD_PCK, "image_load_pck" },
    { GCN_IMAGE_LOAD_PCK_SGN, "image_load_pck_sgn" },
    { GCN_IMAGE_LOAD_MIP_PCK, "image_load_mip_pck" },
    { GCN_IMAGE_LOAD_MIP_PCK_SGN, "image_load_mip_pck_sgn" },
    { GCN_IMAGE_STORE, "image_store" },
    { GCN_IMAGE_STORE_MIP, "image_store_mip" },
    { GCN_IMAGE_STORE_PCK, "image_store_pck" },
    { GCN_IMAGE_STORE_MIP_PCK, "image_store_mip_pck" },
    { GCN_IMAGE_GET_RESINFO, "image_get_resinfo" },
    { GCN_IMAGE_ATOMIC_SWAP, "image_atomic_swap" },
    { GCN_IMAGE_ATOMIC_CMPSWAP, "image_atomic_cmpswap" },
    { GCN_IMAGE_ATOMIC_ADD, "image_atomic_add" },
    { GCN_IMAGE_ATOMIC_SUB, "image_atomic_sub" },
    { GCN_IMAGE_ATOMIC_SMIN, "image_atomic_smin" },
    { GCN_IMAGE_ATOMIC_UMIN, "image_atomic_umin" },
    { GCN_IMAGE_ATOMIC_SMAX, "image_atomic_smax" },
    { GCN_IMAGE_ATOMIC_UMAX, "image_atomic_umax" },
    { GCN_IMAGE_ATOMIC_AND, "image_atomic_and" },
    { GCN_IMAGE_ATOMIC_OR, "image_atomic_or" },
    { GCN_IMAGE_ATOMIC_XOR, "image_atomic_xor" },
    { GCN_IMAGE_ATOMIC_INC, "image_atomic_inc" },
    { GCN_IMAGE_ATOMIC_DEC, "image_atomic_dec" },
    { GCN_IMAGE_ATOMIC_FCMPSWAP, "image_atomic_fcmpswap" },
    { GCN_IMAGE_ATOMIC_FMIN, "image_atomic_fmin" },
    { GCN_IMAGE_ATOMIC_FMAX, "image_atomic_fmax" },
    { GCN_IMAGE_SAMPLE, "image_sample" },
    { GCN_IMAGE_SAMPLE_CL, "image_sample_cl" },
    { GCN_IMAGE_SAMPLE_D, "image_sample_d" },
    { GCN_IMAGE_SAMPLE_D_CL, "image_sample_d_cl" },
    { GCN_IMAGE_SAMPLE_L, "image_sample_l" },
    { GCN_IMAGE_SAMPLE_B, "image_sample_b" },
    { GCN_IMAGE_SAMPLE_B_CL, "image_sample_b_cl" },
    { GCN_IMAGE_SAMPLE_LZ, "image_sample_lz" },
    { GCN_IMAGE_SAMPLE_C, "image_sample_c" },
    { GCN_IMAGE_SAMPLE_C_CL, "image_sample_c_cl" },
    { GCN_IMAGE_SAMPLE_C_D, "image_sample_c_d" },
    { GCN_IMAGE_SAMPLE_C_D_CL, "image_sample_c_d_cl" },
    { GCN_IMAGE_SAMPLE_C_L, "image_sample_c_l" },
    { GCN_IMAGE_SAMPLE_C_B, "image_sample_c_b" },
    { GCN_IMAGE_SAMPLE_C_B_CL, "image_sample_c_b_cl" },
    { GCN_IMAGE_SAMPLE_C_LZ, "image_sample_c_lz" },
    { GCN_IMAGE_SAMPLE_O, "image_sample_o" },
    { GCN_IMAGE_SAMPLE_CL_O, "image_sample_cl_o" },
    { GCN_IMAGE_SAMPLE_D_O, "image_sample_d_o" },
    { GCN_IMAGE_SAMPLE_D_CL_O, "image_sample_d_cl_o" },
    { GCN_IMAGE_SAMPLE_L_O, "image_sample_l_o" },
    { GCN_IMAGE_SAMPLE_B_O, "image_sample_b_o" },
    { GCN_IMAGE_SAMPLE_B_CL_O, "image_sample_b_cl_o" },
    { GCN_IMAGE_SAMPLE_LZ_O, "image_sample_lz_o" },
    { GCN_IMAGE_SAMPLE_C_O, "image_sample_c_o" },
    { GCN_IMAGE_SAMPLE_C_CL_O, "image_sample_c_cl_o" },
    { GCN_IMAGE_SAMPLE_C_D_O, "image_sample_c_d_o" },
    { GCN_IMAGE_SAMPLE_C_D_CL_O, "image_sample_c_d_cl_o" },
    { GCN_IMAGE_SAMPLE_C_L_O, "image_sample_c_l_o" },
    { GCN_IMAGE_SAMPLE_C_B_O, "image_sample_c_b_o" },
    { GCN_IMAGE_SAMPLE_C_B_CL_O, "image_sample_c_b_cl_o" },
    { GCN_IMAGE_SAMPLE_C_LZ_O, "image_sample_c_lz_o" },
    { GCN_IMAGE_GATHER4, "image_gather4" },
    { GCN_IMAGE_GATHER4_CL, "image_gather4_cl" },
    { GCN_IMAGE_GATHER4_L, "image_gather4_l" },
    { GCN_IMAGE_GATHER4_B, "image_gather4_b" },
    { GCN_IMAGE_GATHER4_B_CL, "image_gather4_b_cl" },
    { GCN_IMAGE_GATHER4_LZ, "image_gather4_lz" },
    { GCN_IMAGE_GATHER4_C, "image_gather4_c" },
    { GCN_IMAGE_GATHER4_C_CL, "image_gather4_c_cl" },
    { GCN_IMAGE_GATHER4_C_L, "image_gather4_c_l" },
    { GCN_IMAGE_GATHER4_C_B, "image_gather4_c_b" },
    { GCN_IMAGE_GATHER4_C_B_CL, "image_gather4_c_b_cl" },
    { GCN_IMAGE_GATHER4_C_LZ, "image_gather4_c_lz" },
    { GCN_IMAGE_GATHER4_O, "image_gather4_o" },
    { GCN_IMAGE_GATHER4_CL_O, "image_gather4_cl_o" },
    { GCN_IMAGE_GATHER4_L_O, "image_gather4_l_o" },
    { GCN_IMAGE_GATHER4_B_O, "image_gather4_b_o" },
    { GCN_IMAGE_GATHER4_B_CL_O, "image_gather4_b_cl_o" },
    { GCN_IMAGE_GATHER4_LZ_O, "image_gather4_lz_o" },
    { GCN_IMAGE_GATHER4_C_O, "image_gather4_c_o" },
    { GCN_IMAGE_GATHER4_C_CL_O, "image_gather4_c_cl_o" },
    { GCN_IMAGE_GATHER4_C_L_O, "image_gather4_c_l_o" },
    { GCN_IMAGE_GATHER4_C_B_O, "image_gather4_c_b_o" },
    { GCN_IMAGE_GATHER4_C_B_CL_O, "image_gather4_c_b_cl_o" },
    { GCN_IMAGE_GATHER4_C_LZ_O, "image_gather4_c_lz_o" },
    { GCN_IMAGE_GET_LOD, "image_get_lod" },
    { GCN_IMAGE_SAMPLE_CD, "image_sample_cd" },
    { GCN_IMAGE_SAMPLE_CD_CL, "image_sample_cd_cl" },
    { GCN_IMAGE_SAMPLE_C_CD, "image_sample_c_cd" },
    { GCN_IMAGE_SAMPLE_C_CD_CL, "image_sample_c_cd_cl" },
    { GCN_IMAGE_SAMPLE_CD_O, "image_sample_cd_o" },
    { GCN_IMAGE_SAMPLE_CD_CL_O, "image_sample_cd_cl_o" },
    { GCN_IMAGE_SAMPLE_C_CD_O, "image_sample_c_cd_o" },
    { GCN_IMAGE_SAMPLE_C_CD_CL_O, "image_sample_c_cd_cl_o" },
};

static const char* const FLOAT_CONDITIONS[16] = {
    "f", "lt", "eq", "le", "gt", "lg", "ge", "o", "u", "nge", "nlg", "ngt", "nle", "neq", "nlt", "tru",
};

static const char* const INT_CONDITIONS[8] = { "f", "lt", "eq", "le", "gt", "ne", "ge", "t" };

static const char* const COMPARE_PREFIXES[16] = {
    "v_cmp_", "v_cmpx_", "v_cmp_", "v_cmpx_", "v_cmps_", "v_cmpsx_", "v_cmps_", "v_cmpsx_",
    "v_cmp_", "v_cmpx_", "v_cmp_", "v_cmpx_", "v_cmp_", "v_cmpx_", "v_cmp_", "v_cmpx_",
};

static const char* const COMPARE_TYPES[16] = {
    "_f32", "_f32", "_f64", "_f64", "_f32", "_f32", "_f64", "_f64", "_i32", "_i32", "_i64", "_i64", "_u32", "_u32", "_u64", "_u64",
};

static const char* const CLASS_NAMES[4] = { "v_cmp_class_f32", "v_cmpx_class_f32", "v_cmp_class_f64", "v_cmpx_class_f64" };

template <size_t N>
static const char* find_name(const gcn_name_t (&names)[N], uint32_t op)
{
    for (size_t i = 0; i < N; ++i)
    {
        if (names[i].op == op)
            return names[i].name;
    }

    return nullptr;
}

struct name_out_t
{
    char*  out;
    size_t size;
    size_t used;
};

static void name_put(name_out_t* name, const char* text)
{
    const size_t length = strlen(text);

    if (name->size && name->used < name->size - 1)
    {
        const size_t room = name->size - 1 - name->used;
        const size_t now = length < room ? length : room;

        memcpy(name->out + name->used, text, now);
        name->out[name->used + now] = 0;
    }

    name->used += length;
}

static bool vopc_name(name_out_t* name, uint32_t op)
{
    if (op > 0xFF)
        return false;

    const uint32_t group = op >> 4;
    const uint32_t condition = op & 15;

    if (group < 8)
    {
        name_put(name, COMPARE_PREFIXES[group]);
        name_put(name, FLOAT_CONDITIONS[condition]);
        name_put(name, COMPARE_TYPES[group]);
        return true;
    }

    if (condition < 8)
    {
        name_put(name, COMPARE_PREFIXES[group]);
        name_put(name, INT_CONDITIONS[condition]);
        name_put(name, COMPARE_TYPES[group]);
        return true;
    }

    if (condition == 8 && group < 12)
    {
        name_put(name, CLASS_NAMES[group - 8]);
        return true;
    }

    return false;
}

static const char* vop3_promoted_name(uint32_t op)
{
    if (op >= GCN_VOP3_FROM_VOP1)
    {
        const uint32_t vop1 = op - GCN_VOP3_FROM_VOP1;

        return vop1 == GCN_V_READFIRSTLANE_B32 ? nullptr : find_name(VOP1_NAMES, vop1);
    }

    if (op >= GCN_V_MAD_LEGACY_F32)
        return find_name(VOP3_NAMES, op);

    const uint32_t vop2 = op - GCN_VOP3_FROM_VOP2;

    if (vop2 == GCN_V_READLANE_B32 || vop2 == GCN_V_WRITELANE_B32 || vop2 == GCN_V_MADMK_F32 || vop2 == GCN_V_MADAK_F32)
        return nullptr;

    return find_name(VOP2_NAMES, vop2);
}

size_t gcn_opcode_name(gcn_format_t format, uint32_t op, char* out, size_t size)
{
    name_out_t name = { out, size, 0 };
    const char* text = nullptr;

    if (size)
        out[0] = 0;

    switch (format)
    {
    case GCN_FORMAT_SOP1:
        text = find_name(SOP1_NAMES, op);
        break;
    case GCN_FORMAT_SOP2:
        text = find_name(SOP2_NAMES, op);
        break;
    case GCN_FORMAT_SOPC:
        text = find_name(SOPC_NAMES, op);
        break;
    case GCN_FORMAT_SOPK:
        text = find_name(SOPK_NAMES, op);
        break;
    case GCN_FORMAT_SOPP:
        text = find_name(SOPP_NAMES, op);
        break;
    case GCN_FORMAT_SMRD:
        text = find_name(SMRD_NAMES, op);
        break;
    case GCN_FORMAT_VOP1:
        text = find_name(VOP1_NAMES, op);
        break;
    case GCN_FORMAT_VOP2:
        text = find_name(VOP2_NAMES, op);
        break;
    case GCN_FORMAT_VOPC:
        return vopc_name(&name, op) ? name.used : 0;
    case GCN_FORMAT_VOP3:
        if (op < GCN_VOP3_FROM_VOP2)
            return vopc_name(&name, op) ? name.used : 0;

        if (op < 512)
            text = vop3_promoted_name(op);
        break;
    case GCN_FORMAT_VINTRP:
        text = find_name(VINTRP_NAMES, op);
        break;
    case GCN_FORMAT_DS:
        text = find_name(DS_NAMES, op);
        break;
    case GCN_FORMAT_MUBUF:
        text = find_name(MUBUF_NAMES, op);
        break;
    case GCN_FORMAT_MTBUF:
        text = find_name(MTBUF_NAMES, op);
        break;
    case GCN_FORMAT_MIMG:
        text = find_name(MIMG_NAMES, op);
        break;
    case GCN_FORMAT_EXP:
        text = op == 0 ? "exp" : nullptr;
        break;
    default:
        break;
    }

    if (!text)
        return 0;

    name_put(&name, text);
    return name.used;
}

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

bool gcn_needs_literal(uint16_t operand)
{
    return operand == GCN_LITERAL;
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

void gcn_sopc(gcn_code_t* code, gcn_sopc_t op, uint16_t ssrc0, uint16_t ssrc1, uint32_t literal)
{
    flag(code, op > 0x7F || !scalar_source_ok(ssrc0) || !scalar_source_ok(ssrc1));
    gcn_emit_word(code, 0xBF000000u | ((uint32_t)(op & 0x7F) << 16) | ((uint32_t)(ssrc1 & 0xFF) << 8) | (uint32_t)(ssrc0 & 0xFF));

    if (ssrc0 == GCN_LITERAL || ssrc1 == GCN_LITERAL)
        gcn_emit_word(code, literal);
}

static uint32_t sopk_word(gcn_sopk_t op, uint8_t sdst, uint16_t simm16)
{
    return 0xB0000000u | ((uint32_t)(op & 0x1F) << 23) | ((uint32_t)(sdst & 0x7F) << 16) | simm16;
}

void gcn_sopk(gcn_code_t* code, gcn_sopk_t op, uint8_t sdst, uint16_t simm16)
{
    flag(code, op > 0x1C || op == GCN_S_SETREG_IMM32_B32 || !scalar_dest_ok(sdst));
    gcn_emit_word(code, sopk_word(op, sdst, simm16));
}

void gcn_sopk_imm32(gcn_code_t* code, gcn_sopk_t op, uint16_t simm16, uint32_t imm32)
{
    flag(code, op != GCN_S_SETREG_IMM32_B32);
    gcn_emit_word(code, sopk_word(op, 0, simm16));
    gcn_emit_word(code, imm32);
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

void gcn_smrd_sgpr(gcn_code_t* code, gcn_smrd_t op, uint8_t sdst, uint8_t sbase, uint8_t offset_sgpr)
{
    flag(code, offset_sgpr >= 128);
    smrd(code, op, sdst, sbase, false, offset_sgpr);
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

void gcn_vop3b(gcn_code_t* code, uint16_t op, uint8_t vdst, uint8_t sdst, uint16_t src0, uint16_t src1, uint16_t src2)
{
    gcn_vop3_args_t args = {};

    args.op = op;
    args.vdst = vdst;
    args.sdst = sdst;
    args.src0 = src0;
    args.src1 = src1;
    args.src2 = src2;
    flag(code, !gcn_vop3_has_sdst(op));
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

void gcn_mtbuf(gcn_code_t* code, gcn_mtbuf_t op, const gcn_buffer_t* args)
{
    flag(code, op > 7 || !buffer_ok(args) || args->lds || args->dfmt > 15 || args->nfmt > 7);
    gcn_emit_word(code, 0xE8000000u | ((uint32_t)(args->nfmt & 7) << 23) | ((uint32_t)(args->dfmt & 0xF) << 19) | ((uint32_t)(op & 7) << 16) |
                            buffer_flags(args));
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
