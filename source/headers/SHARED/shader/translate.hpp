#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr uint32_t TRANSLATE_TEXTURES_MAX = 128;
inline constexpr uint32_t TRANSLATE_SAMPLERS_MAX = 16;
inline constexpr uint32_t TRANSLATE_CBUFFERS_MAX = 14;
inline constexpr uint32_t TRANSLATE_TARGETS_MAX = 8;
inline constexpr uint8_t TRANSLATE_SLOT_KEEP = 0xFF;
inline constexpr uint16_t TRANSLATE_CB_ZERO = 0xFFFF;

enum translate_status_t : uint8_t
{
    TRANSLATE_OK = 0,
    TRANSLATE_BAD_INPUT = 1,
    TRANSLATE_UNSUPPORTED = 2,
    TRANSLATE_LIMIT = 3,
    TRANSLATE_NO_MEMORY = 4
};

enum translate_target_format_t : uint8_t
{
    TRANSLATE_TARGET_DEFAULT = 0,
    TRANSLATE_TARGET_32_R = 1,
    TRANSLATE_TARGET_32_GR = 2,
    TRANSLATE_TARGET_FP16_ABGR = 4,
    TRANSLATE_TARGET_UNORM16_ABGR = 5,
    TRANSLATE_TARGET_SNORM16_ABGR = 6,
    TRANSLATE_TARGET_32_ABGR = 9
};

struct translate_options_t
{
    uint8_t         texture_slot[TRANSLATE_TEXTURES_MAX];
    uint8_t         sampler_slot[TRANSLATE_SAMPLERS_MAX];
    uint32_t        absent_textures[TRANSLATE_TEXTURES_MAX / 32];
    uint8_t         target_format[TRANSLATE_TARGETS_MAX];
    uint32_t        instance_inputs;
    bool            packed_unit_vectors;
    bool            gbuffer_specular;
    bool            gbuffer_decal;
    const uint16_t* cb_remap[TRANSLATE_CBUFFERS_MAX];
    uint32_t        cb_remap_count[TRANSLATE_CBUFFERS_MAX];
    uint16_t        endpgm_padding;
};

struct translate_result_t
{
    translate_status_t status;
    uint8_t            stage;
    uint8_t*           header;
    uint32_t           header_size;
    uint32_t*          code;
    uint32_t           code_size;
    uint32_t           program_size;
    uint32_t*          fetch;
    uint32_t           fetch_size;
    uint32_t           fetch_modifier;
    uint32_t           vgprs;
    uint32_t           sgprs;
    uint32_t           user_sgprs;
    uint32_t           eud_dwords;
    uint32_t           cb_cached_rows;
    uint32_t           cb_uncached_reads;
    uint32_t           failed_instruction;
    char               message[128];
};

void translate_default_options(translate_options_t* options);
bool translate_dxbc(const void* data, size_t size, const translate_options_t* options, translate_result_t* out);
void translate_free(translate_result_t* result);
