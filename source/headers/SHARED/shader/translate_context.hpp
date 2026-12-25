#pragma once

#include "SHARED/shader/dxbc.hpp"
#include "SHARED/shader/gcn.hpp"
#include "SHARED/shader/gnm_program.hpp"
#include "SHARED/shader/translate.hpp"

inline constexpr uint32_t TX_TEMPS_MAX = 256;
inline constexpr uint32_t TX_INDEXABLE_MAX = 256;
inline constexpr uint32_t TX_VARS_MAX = 4 * (TX_TEMPS_MAX + TX_INDEXABLE_MAX);
inline constexpr uint32_t TX_NO_INSTRUCTION = 0xFFFFFFFFu;
inline constexpr uint32_t TX_REGS_MAX = 32;
inline constexpr uint32_t TX_DYNAMIC_ENTRIES_MAX = 14;
inline constexpr uint32_t TX_RESOURCES_MAX = 64;
inline constexpr uint32_t TX_CB_ROWS_MAX = 1024;
inline constexpr uint32_t TX_DEPTH_MAX = 16;
inline constexpr uint32_t TX_SCRATCH_VGPRS = 24;
inline constexpr uint32_t TX_SCRATCH_SGPRS = 8;
inline constexpr uint32_t TX_SGPR_LIMIT = 102;
inline constexpr uint32_t TX_VB_WINDOW = 4;
inline constexpr uint16_t TX_NONE = 0xFFFF;
inline constexpr uint8_t TX_NO_SGPR = 0xFF;
inline constexpr uint32_t TX_CODE_INITIAL = 1u << 15;
inline constexpr uint32_t TX_TABLE_MASKS_MAX = 6;

enum tx_resource_kind_t : uint8_t
{
    TX_RES_TEXTURE,
    TX_RES_BUFFER,
    TX_RES_SAMPLER,
    TX_RES_CBUFFER,
    TX_RES_UAV
};

enum tx_flow_kind_t : uint8_t
{
    TX_FLOW_IF,
    TX_FLOW_LOOP,
    TX_FLOW_SWITCH
};

enum tx_input_kind_t : uint8_t
{
    TX_IN_NONE,
    TX_IN_VARYING,
    TX_IN_POSITION,
    TX_IN_FRONT_FACE,
    TX_IN_VERTEX,
    TX_IN_INSTANCE_ID
};

struct tx_value_t
{
    uint16_t operand;
    uint32_t literal;
};

struct tx_resource_t
{
    uint8_t  kind;
    uint8_t  reg;
    uint8_t  api_slot;
    uint8_t  dimension;
    uint16_t stride;
    uint32_t rows;
    bool     declared;
    bool     used;
    bool     absent;
    bool     in_eud;
    bool     in_table;
    bool     on_demand;
    uint8_t  sgpr;
    uint8_t  start;
    uint8_t  base_sgpr;
    uint16_t load_offset;
};

struct tx_input_reg_t
{
    uint8_t  kind;
    uint8_t  mask;
    uint8_t  interp;
    uint8_t  attribute;
    uint8_t  vs_index;
    uint8_t  size;
    bool     flat;
    bool     noperspective;
    bool     centroid;
    uint16_t vgpr[4];
};

struct tx_output_reg_t
{
    bool     declared;
    uint8_t  mask;
    uint16_t system_value;
    uint8_t  target;
    uint16_t vgpr;
};

struct tx_cb_row_t
{
    uint8_t  cb;
    uint16_t row;
    uint32_t uses;
    uint8_t  sgpr;
};

struct tx_flow_t
{
    uint8_t  kind;
    uint8_t  save;
    uint8_t  active;
    uint8_t  temp;
    int8_t   outer;
    uint16_t selector;
    uint32_t branch;
    uint32_t top;
    uint32_t start;
    bool     has_else;
    bool     continues;
};

struct tx_context_t
{
    const translate_options_t* options;
    translate_result_t*        result;
    dxbc_program_t             program;
    const uint32_t*            icb;
    uint32_t                   icb_dwords;
    dxbc_signature_t           inputs;
    dxbc_signature_t           outputs;
    bool                       vs;

    uint32_t        temp_count;
    uint32_t        indexable_entries;
    uint16_t        indexable_base[TX_REGS_MAX];
    uint16_t        indexable_size[TX_REGS_MAX];
    uint32_t        var_first[TX_VARS_MAX];
    uint16_t        var_vgpr[TX_VARS_MAX];
    uint32_t        temp_regs;
    tx_input_reg_t  input_regs[TX_REGS_MAX];
    tx_output_reg_t output_regs[TX_REGS_MAX];
    uint32_t        vs_input_count;
    uint8_t         vs_input_reg[TX_REGS_MAX];
    uint8_t         unit_xyz[TX_REGS_MAX];
    bool            unit_w[TX_REGS_MAX];
    uint32_t        ps_input_count;
    uint8_t         ps_input_reg[TX_REGS_MAX];
    uint32_t        param_count;
    uint8_t         param_reg[TX_REGS_MAX];
    int32_t         position_output;

    tx_resource_t resources[TX_RESOURCES_MAX];
    uint32_t      resource_count;
    tx_cb_row_t   cb_rows[TX_CB_ROWS_MAX];
    uint32_t      cb_row_count;

    bool     uses_wqm;
    bool     uses_discard;
    bool     uses_live;
    bool     inner_return;
    bool     early_depth;
    bool     gb_active;
    bool     gb_target3;
    uint32_t gb_vgpr;
    uint32_t max_depth;
    uint8_t  flow_size[TX_DEPTH_MAX];
    uint8_t  flow_sgpr[TX_DEPTH_MAX];
    bool     flow_switch[TX_DEPTH_MAX];
    uint16_t flow_vgpr[TX_DEPTH_MAX];
    uint32_t ena;
    uint16_t sys_vgpr_persp;
    uint16_t sys_vgpr_persp_centroid;
    uint16_t sys_vgpr_linear;
    uint16_t sys_vgpr_linear_centroid;
    uint16_t sys_vgpr_pos[4];
    uint16_t sys_vgpr_front_face;

    uint32_t user_sgprs;
    uint8_t  eud_sgpr;
    uint8_t  vb_table_sgpr;
    uint8_t  vertex_offset_sgpr;
    uint8_t  instance_offset_sgpr;
    uint8_t  ps_state_sgpr;
    uint32_t eud_dwords;
    uint8_t  vb_window_sgpr;
    uint8_t  live_sgpr;
    uint8_t  scratch_sgpr;
    uint8_t  resource_window_sgpr;
    uint8_t  sampler_window_sgpr;
    uint32_t on_demand_count;
    uint32_t sgpr_end;
    uint32_t scratch_sgpr_next;

    uint32_t temp_vgpr;
    uint32_t output_vgpr;
    uint32_t scratch_vgpr;
    uint32_t vgpr_end;
    uint32_t scratch_next;

    gnm_usage_slot_t slots[GNM_USAGE_SLOTS_MAX];
    uint32_t         slot_count;
    uint32_t         table_masks[TX_TABLE_MASKS_MAX];
    uint32_t         table_count;

    gcn_code_t code;
    uint32_t*  words;
    uint32_t   capacity;

    uint32_t vm_issued;
    uint32_t vm_done;
    uint32_t vm_barrier;
    uint32_t vm_last_store;
    uint32_t vgpr_vm[256];
    bool     sgpr_lgkm[128];
    bool     lgkm_pending;
    bool     m0_fresh;

    tx_flow_t flow[TX_DEPTH_MAX];
    uint32_t  depth;
    uint32_t  kill_branches[256];
    uint32_t  kill_branch_count;
    uint32_t  ret_branches[64];
    uint32_t  ret_branch_count;

    bool     oit_entries;
    uint8_t  oit_entries_cb;
    uint32_t oit_entries_dword;
    bool     oit_pixels;
    uint8_t  oit_pixels_uav;
    bool     oit_feather;
    uint8_t  oit_feather_cb;
    uint32_t oit_feather_dword;

    uint32_t current_instruction;
    bool     failed;
};

bool tx_fail(tx_context_t* ctx, translate_status_t status, const char* message, const char* detail = nullptr);

uint16_t tx_vgpr_operand(uint32_t vgpr);
int32_t tx_temp_var(const tx_context_t* ctx, const dxbc_operand_t* o, uint32_t c);
int32_t tx_indexable_var(const tx_context_t* ctx, uint32_t x, uint32_t entry, uint32_t c);
bool tx_indexable_dynamic(const dxbc_operand_t* o);
bool tx_is_scalar_operand(uint16_t operand);

void tx_use(tx_context_t* ctx, uint16_t operand);
void tx_use_range(tx_context_t* ctx, uint16_t operand, uint32_t count);
void tx_def_v(tx_context_t* ctx, uint32_t vgpr, uint32_t count);
void tx_def_s(tx_context_t* ctx, uint32_t sgpr, uint32_t count);
void tx_vm_load(tx_context_t* ctx, uint32_t vgpr, uint32_t count);
void tx_vm_store(tx_context_t* ctx);
void tx_smem_load(tx_context_t* ctx, uint32_t sgpr, uint32_t count);
void tx_join(tx_context_t* ctx);
void tx_wait_all(tx_context_t* ctx);
void tx_wait_lgkm(tx_context_t* ctx);

uint32_t tx_scratch_v(tx_context_t* ctx, uint32_t count, uint32_t align);
uint32_t tx_scratch_s(tx_context_t* ctx);
uint8_t tx_resident(tx_context_t* ctx, const tx_resource_t* r);

void tx_mov_v(tx_context_t* ctx, uint32_t dst, tx_value_t src);
void tx_valu(tx_context_t* ctx, uint16_t op3, uint32_t dst, const tx_value_t* src, uint32_t count, uint8_t neg, uint8_t abs, bool clamp);
void tx_vcmp(tx_context_t* ctx, uint8_t type, uint8_t condition, tx_value_t a, tx_value_t b, uint8_t neg, uint8_t abs);
void tx_select(tx_context_t* ctx, uint32_t dst, tx_value_t if_false, tx_value_t if_true);
tx_value_t tx_in_vgpr(tx_context_t* ctx, tx_value_t value);

void tx_s_load(tx_context_t* ctx, gcn_smrd_t op, uint32_t sdst, uint32_t sbase, uint32_t offset_dwords, uint32_t count);
void tx_s_buffer_load(tx_context_t* ctx, gcn_smrd_t op, uint32_t sdst, uint32_t sbase, uint32_t offset_dwords, uint32_t count);
void tx_endpgm(tx_context_t* ctx);

bool tx_lower_instruction(tx_context_t* ctx, const dxbc_instruction_t* instruction);
