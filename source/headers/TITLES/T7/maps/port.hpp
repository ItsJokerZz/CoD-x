#pragma once

#include "TITLES/T7/maps/zonebuild.hpp"

inline constexpr uint64_t PORT_INLINE = ~0ull;
inline constexpr uint64_t PORT_INLINE_ALIAS = ~0ull - 1;
inline constexpr size_t PORT_TEXT_SIZE = 512;
inline constexpr uint32_t PORT_WARNINGS_MAX = 5000;
inline constexpr int PORT_WRAPPED_IMAGES = 3;
inline constexpr size_t PORT_IMAGE_STRUCT = 264;

enum port_type_t : int32_t
{
    PORT_PHYS_PRESET = 0,
    PORT_PHYS_CONSTRAINTS = 1,
    PORT_XMODEL = 4,
    PORT_XMODEL_MESH = 5,
    PORT_MATERIAL = 6,
    PORT_COMPUTE_SHADER_SET = 7,
    PORT_TECHSET = 8,
    PORT_IMAGE = 9,
    PORT_SOUND = 10,
    PORT_COM_MAP = 13,
    PORT_GFX_WORLD = 16,
    PORT_FX = 38,
    PORT_KLF = 40,
    PORT_SCRIPT = 54,
    PORT_SANIM = 81,
    PORT_TEXTURE_COMBO = 86,
    PORT_NAV_MESH = 97,
    PORT_NAV_VOLUME = 98,
};

enum port_stream_kind_t : uint8_t
{
    PORT_STREAM_IMAGE,
    PORT_STREAM_MESH,
    PORT_STREAM_WRAPPED,
    PORT_STREAM_SANIM,
};

struct port_wrapped_image_t
{
    int      map_type;
    int      width;
    int      height;
    int      depth;
    int      levels;
    uint32_t dxgi;
};

struct port_stream_t
{
    uint64_t             key;
    int64_t              pc_size;
    int64_t              ps4_size;
    uint8_t              kind;
    uint8_t              wrapped_kind;
    uint8_t              image_count;
    bool                 passthrough;
    int32_t              first_mip;
    int32_t              end_mip;
    uint8_t              data[PORT_IMAGE_STRUCT];
    port_wrapped_image_t images[PORT_WRAPPED_IMAGES];
};

struct port_sub_t
{
    uint32_t registration;
    uint32_t first;
    uint32_t end;
    bool     dropped;
    bool     claimed;
};

struct port_field_t
{
    uint64_t field;
    uint32_t sub;
};

struct port_fallout_t
{
    uint32_t               asset;
    zb_vec_t<port_sub_t>   subs;
    zb_vec_t<uint64_t>     null_fields;
    zb_vec_t<port_field_t> rehome;
    zb_vec_t<uint64_t>     inline_copy;
};

struct port_span_t
{
    uint32_t first;
    uint32_t end;
    uint32_t registration;
    uint32_t index;
};

struct port_named_t
{
    uint32_t name;
    uint64_t file;
};

typedef void (*port_line_t)(void* context, const char* line);

struct port_options_t
{
    bool        shaders;
    port_line_t warn;
    void*       warn_context;
    const uint32_t* bank_ids;
    uint32_t        bank_id_count;
};

struct port_t
{
    zb_builder_t*            b;
    const pcwalk_t*          walk;
    const pcwalk_index_t*    index;
    const uint8_t*           zone;
    uint64_t                 zone_size;
    port_options_t           options;

    zb_vec_t<port_fallout_t> fallouts;
    zb_vec_t<int32_t>        pool_owner;
    zb_vec_t<port_stream_t>  streams;
    zb_vec_t<port_named_t>   images;
    zb_vec_t<port_named_t>   materials;
    zb_vec_t<uint64_t>       scale_roots;
    zb_vec_t<float>          scale_values;
    zb_vec_t<uint64_t>       console_sets;
    zb_vec_t<uint64_t>       console_ends;
    zb_vec_t<uint32_t>       console_later;
    zb_vec_t<uint64_t>       rebuilt_sets;
    zb_vec_t<uint64_t>       pssl_sets;
    zb_vec_t<uint64_t>       pssl_shaders;
    bool                     named_ready;
    zb_hash_t                stream_hash;
    zb_hash_t                image_hash;
    zb_hash_t                material_hash;
    zb_hash_t                material_file_hash;
    zb_hash_t                scale_hash;
    zb_hash_t                script_hash;
    bool                     script_hash_ready;
    bool                     ps4_origin;
    bool                     map_zone;

    uint32_t                 current;
    uint32_t                 warnings;
    uint32_t                 failures;
    char                     error[ZB_LINE_SIZE];
};

inline constexpr uint32_t PORT_GLOBALS_KEPT = 0x80000000u;
inline constexpr uint32_t PORT_GLOBALS_SOURCE = 0x40000000u;
inline constexpr uint32_t PORT_GLOBALS_SIZE = 0x3FFFFFFFu;
inline constexpr uint32_t PORT_GLOBALS_VALUE_MAX = 64;

struct port_globals_field_t
{
    uint32_t pc_offset;
    uint32_t size;
    uint32_t ps4_offset;
};

struct port_globals_t
{
    port_globals_field_t* fields;
    uint32_t              count;
    uint32_t              size;
};

void port_globals_record(const char* set, int technique, int pass, int stage, const uint8_t* dxbc, uint32_t size);
bool port_globals_layout(const char* set, int technique, int stage, const uint8_t* dxbc, uint32_t size, port_globals_field_t* fields, uint32_t capacity,
    port_globals_t* out);
bool port_globals_load_table(uint8_t* data, size_t size);
bool port_stock_images_load(const uint8_t* data, size_t size);
bool port_technique_like(const port_t* p, uint64_t at);
const port_globals_t* port_globals_find(const char* set, int technique, int pass, int stage);
bool port_globals_known(const char* set);
void port_globals_reset();
size_t port_globals_state_size();
void port_globals_state_save(uint8_t* out);
bool port_globals_state_load(const uint8_t* in, size_t size);
uint32_t port_globals_pack(const port_globals_t* layout, const uint8_t* pc, uint32_t pc_size, uint8_t* out, const uint8_t* kept, uint32_t kept_size);
uint32_t port_globals_source(const port_globals_t* layout, const uint8_t* pc, uint32_t pc_size, uint8_t* value, uint32_t capacity);

uint64_t port_q(const port_t* p, uint64_t at);
uint32_t port_d(const port_t* p, uint64_t at);
uint16_t port_w(const port_t* p, uint64_t at);
uint8_t port_b(const port_t* p, uint64_t at);
const char* port_type_name(int32_t type);
void port_warn(port_t* p, const char* format, ...) __attribute__((format(printf, 2, 3)));

const pcwalk_span_t* port_reads(const port_t* p, uint32_t asset, uint32_t* count);
const pcwalk_registration_t* port_registrations(const port_t* p, uint32_t asset, uint32_t* count);
const char* port_registration_name(const port_t* p, const pcwalk_registration_t* registration);
bool port_same_at(const pcwalk_span_t* read, const pcwalk_registration_t* registration);
bool port_follow(const port_t* p, uint64_t field, uint64_t* file);
const char* port_referenced(const port_t* p, uint64_t field, int32_t* type);
bool port_identical_type(int32_t type);
bool port_identity_type(int32_t type);
bool port_has_converted_subs(const port_t* p, uint32_t asset);
bool port_all_spans(const port_t* p, uint32_t asset, zb_vec_t<port_span_t>* out);
bool port_outermost(const zb_vec_t<port_span_t>* spans, uint32_t first, uint32_t end, uint32_t except, zb_vec_t<port_span_t>* out);
bool port_nested_end(port_t* p, zb_rewrite_t* rw, int32_t type, uint32_t* end, const pcwalk_registration_t** found);
bool port_nested(port_t* p, zb_rewrite_t* rw, int32_t type, uint32_t end);
bool port_string_rebuild(zb_rewrite_t* rw, const pcwalk_span_t* read, const char* text);

port_fallout_t* port_fallout_of(port_t* p, uint64_t field, bool rehome, bool inline_copy, bool null_field);
port_sub_t* port_rehome_sub(port_fallout_t* fallout, uint64_t field);
bool port_fallout_contains(const port_t* p, const port_fallout_t* fallout, uint64_t file);
bool port_compute_fallouts(port_t* p);
bool port_rehome_convert(port_t* p, zb_asset_t* output, port_fallout_t* fallout, port_sub_t* sub);

uint32_t port_pool(port_t* p, const char* key, bool* defined);
void port_pool_define(port_t* p, uint32_t key);

bool port_add_stream(port_t* p, const port_stream_t* stream);

bool port_init(port_t* p, zb_builder_t* b, const port_options_t* options);
void port_free(port_t* p);
bool port_zone(port_t* p);

bool port_misc(port_t* p, zb_rewrite_t* rw);
bool port_fx(port_t* p, zb_rewrite_t* rw, uint32_t first, uint32_t end, int32_t own);
struct port_clear_t
{
    uint64_t file;
    uint64_t size;
    uint32_t stride;
    uint32_t at;
    uint32_t length;
    uint32_t extra_at;
    uint32_t extra_length;
};

bool port_copy_range(port_t* p, zb_rewrite_t* rw, const zb_vec_t<uint64_t>* nulls, const zb_vec_t<uint32_t>* dropped, const zb_vec_t<port_span_t>* spans,
    const zb_vec_t<port_span_t>* outer, uint32_t end, const port_clear_t* clear = nullptr);
bool port_sound(port_t* p, zb_rewrite_t* rw);

bool port_image(port_t* p, zb_rewrite_t* rw);
bool port_image_asset(port_t* p, zb_rewrite_t* rw, int32_t type);
bool port_image_struct_reads(const port_t* p, uint32_t asset, zb_vec_t<uint32_t>* out);
bool port_detect_ps4_origin(port_t* p);

bool port_material(port_t* p, zb_rewrite_t* rw);

bool port_xmodel(port_t* p, zb_rewrite_t* rw, int32_t type);
float port_texel_scale(port_t* p, uint64_t material_field, bool* ruled);
uint32_t port_normal_from_pc(uint32_t value);
void port_repack_normals(uint8_t* data, uint64_t first, uint32_t stride, uint64_t count, const int* fields, int field_count);

bool port_world(port_t* p, zb_rewrite_t* rw);

bool port_sanim(port_t* p, zb_rewrite_t* rw, uint32_t end);
int64_t port_sanim_ps4_size(const uint8_t* pc_layout);
bool port_sanim_relayout(const uint8_t* pc_layout, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, char* error, size_t error_size);

bool port_techset_is_stub(const port_t* p, const pcwalk_span_t* header);
bool port_techset_stub(port_t* p, zb_rewrite_t* rw);
bool port_techset_build(port_t* p, zb_rewrite_t* rw);
bool port_console_sets(port_t* p);
bool port_rebuilt_sets(port_t* p);
bool port_set_rebuilt(const port_t* p, const char* set);
bool port_pssl_load(const uint8_t* data, size_t size);
bool port_pssl_sets(port_t* p);
bool port_pssl_set(const port_t* p, const char* set);
bool port_pssl_stage(const char* set, int technique, int pass, int stage, bool fallback);
void port_console_commit(const port_t* p);
bool port_techset(port_t* p, zb_rewrite_t* rw);

int64_t port_stream_ps4_size(const port_stream_t* stream);
bool port_stream_convert(const port_stream_t* stream, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, char* error, size_t error_size);
int64_t port_wrapped_ps4_size(int kind, const port_wrapped_image_t* images, int count, int64_t pc_size);
int64_t port_wrapped_stored_size(int kind, const port_wrapped_image_t* images, int count);
bool port_wrapped_convert(int kind, const port_wrapped_image_t* images, int count, const uint8_t* in, size_t in_size, uint8_t** out, size_t* out_size, char* error,
    size_t error_size);
void port_wrapped_image(const uint8_t* pc_struct, port_wrapped_image_t* out);
