#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr uint32_t GNM_USAGE_SLOTS_MAX = 64;
inline constexpr uint32_t GNM_VS_INPUTS_MAX = 32;
inline constexpr uint32_t GNM_VS_EXPORTS_MAX = 32;
inline constexpr uint32_t GNM_PS_INPUTS_MAX = 32;
inline constexpr uint32_t GNM_CHUNK_MASKS_MAX = 8;
inline constexpr uint32_t GNM_FOOTER_SIZE = 28;
inline constexpr uint32_t GNM_VS_HEADER_BASE = 40;
inline constexpr uint32_t GNM_PS_HEADER_BASE = 60;
inline constexpr uint32_t GNM_FILE_HEADER_SIZE = 16;
inline constexpr uint32_t GNM_TRAILER_MAGIC = 0x091C6BCCu;
inline constexpr uint32_t GNM_MARKER_WORD = 0xBEEB03FFu;

enum gnm_usage_type_t : uint8_t
{
    GNM_USAGE_IMM_RESOURCE = 0x00,
    GNM_USAGE_IMM_SAMPLER = 0x01,
    GNM_USAGE_IMM_CONST_BUFFER = 0x02,
    GNM_USAGE_IMM_VERTEX_BUFFER = 0x03,
    GNM_USAGE_IMM_RW_RESOURCE = 0x04,
    GNM_USAGE_PTR_RESOURCE_TABLE = 0x13,
    GNM_USAGE_PTR_SAMPLER_TABLE = 0x15,
    GNM_USAGE_PTR_CONST_BUFFER_TABLE = 0x16,
    GNM_USAGE_PTR_VERTEX_BUFFER_TABLE = 0x17,
    GNM_USAGE_PTR_RW_RESOURCE_TABLE = 0x19,
    GNM_USAGE_PTR_EXTENDED_USER_DATA = 0x1B
};

inline constexpr uint8_t GNM_SLOT_8_DWORDS = 0x01;
inline constexpr uint8_t GNM_SLOT_TEXTURE = 0x02;

constexpr uint8_t gnm_slot_chunk_mask(uint32_t mask)
{
    return (uint8_t)((mask & 0xF) << 4);
}

enum gnm_stage_t : uint8_t
{
    GNM_STAGE_PS = 0,
    GNM_STAGE_VS = 1
};

struct gnm_usage_slot_t
{
    uint8_t type;
    uint8_t api_slot;
    uint8_t start_register;
    uint8_t flags;
};

struct gnm_vs_input_t
{
    uint8_t semantic;
    uint8_t vgpr;
    uint8_t size;
};

struct gnm_vs_export_t
{
    uint8_t semantic;
    uint8_t out_index;
    uint8_t f16;
};

struct gnm_ps_input_t
{
    uint8_t semantic;
    uint8_t default_value;
    bool    flat;
    bool    linear;
    bool    custom;
};

struct gnm_vs_info_t
{
    uint32_t         rsrc1;
    uint32_t         rsrc2;
    uint32_t         vs_out_config;
    uint32_t         pos_format;
    uint32_t         cl_vs_out_cntl;
    uint8_t          fetch_control;
    uint16_t         embedded_dqw;
    uint32_t         slot_count;
    gnm_usage_slot_t slots[GNM_USAGE_SLOTS_MAX];
    uint32_t         input_count;
    gnm_vs_input_t   inputs[GNM_VS_INPUTS_MAX];
    uint32_t         export_count;
    gnm_vs_export_t  exports[GNM_VS_EXPORTS_MAX];
};

struct gnm_ps_info_t
{
    uint32_t         rsrc1;
    uint32_t         rsrc2;
    uint32_t         z_format;
    uint32_t         col_format;
    uint32_t         input_ena;
    uint32_t         input_addr;
    uint32_t         in_control;
    uint32_t         baryc_cntl;
    uint32_t         db_shader_control;
    uint32_t         cb_shader_mask;
    uint16_t         embedded_dqw;
    uint32_t         slot_count;
    gnm_usage_slot_t slots[GNM_USAGE_SLOTS_MAX];
    uint32_t         input_count;
    gnm_ps_input_t   inputs[GNM_PS_INPUTS_MAX];
};

struct gnm_footer_t
{
    uint8_t                 stage;
    const gnm_usage_slot_t* slots;
    uint32_t                slot_count;
    const uint32_t*         chunk_masks;
    uint32_t                chunk_mask_count;
    uint16_t                embedded_dqw;
};

uint32_t gnm_crc32(const void* data, size_t size);

uint32_t gnm_rsrc1(uint32_t vgprs, uint32_t sgprs, uint32_t vgpr_comp_cnt);
uint32_t gnm_vgpr_count(uint32_t rsrc1);
uint32_t gnm_sgpr_count(uint32_t rsrc1);

size_t gnm_vs_header_size(const gnm_vs_info_t* info);
size_t gnm_ps_header_size(const gnm_ps_info_t* info);
size_t gnm_vs_header(const gnm_vs_info_t* info, uint32_t shader_size, uint8_t* out, size_t capacity);
size_t gnm_ps_header(const gnm_ps_info_t* info, uint32_t shader_size, uint8_t* out, size_t capacity);

uint32_t gnm_footer_words(const gnm_footer_t* footer, uint32_t program_words);
bool gnm_finish_code(uint32_t* words, uint32_t capacity, uint32_t program_words, const gnm_footer_t* footer, uint32_t* total_words);

size_t gnm_vs_fetch_size(const uint8_t* vs_header, size_t header_size);
size_t gnm_vs_fetch_shader(const uint8_t* vs_header, size_t header_size, uint32_t* out, size_t capacity_words, uint32_t* modifier);

uint32_t gnm_ps_usage_entry(const uint8_t* vs_exports, uint32_t export_count, uint16_t ps_input);
uint32_t gnm_ps_usage_table(const uint8_t* vs_header, size_t vs_size, const uint8_t* ps_header, size_t ps_size, uint32_t* out, uint32_t capacity);

size_t gnm_file_header(gnm_stage_t stage, size_t header_size, uint8_t* out, size_t capacity);
