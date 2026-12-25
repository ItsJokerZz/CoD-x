#pragma once

#include "SHARED/memory/arena.hpp"

#include "TITLES/T7/maps/pcwalk.hpp"

#include <stdlib.h>
#include <string.h>

inline constexpr uint64_t ZB_PLACEHOLDER = 0x5000000000000001ull;
inline constexpr uint64_t ZB_MARKER_INLINE = ~0ull;
inline constexpr uint64_t ZB_NO_FILE = ~0ull;
inline constexpr size_t ZB_CHECKSUM_SIZE = 16;
inline constexpr size_t ZB_LINE_SIZE = 512;
inline constexpr uint32_t ZB_PROBLEMS_MAX = 200;
inline constexpr uint32_t ZB_NONE = 0xFFFFFFFFu;

template <typename T>
struct zb_vec_t
{
    T*       items;
    uint32_t count;
    uint32_t capacity;
};

template <typename T>
inline bool zb_reserve(zb_vec_t<T>* v, uint32_t want)
{
    if (want <= v->capacity)
        return true;

    uint32_t capacity = v->capacity ? v->capacity : 16;

    while (capacity < want)
        capacity = capacity * 2 > capacity ? capacity * 2 : want;

    T* const items = (T*)codx_realloc(v->items, (size_t)capacity * sizeof(T));

    if (!items)
        return false;

    v->items = items;
    v->capacity = capacity;

    return true;
}

template <typename T>
inline bool zb_push(zb_vec_t<T>* v, const T& item)
{
    if (v->count == v->capacity && !zb_reserve(v, v->count + 1))
        return false;

    v->items[v->count++] = item;

    return true;
}

template <typename T>
inline void zb_vec_free(zb_vec_t<T>* v)
{
    codx_free(v->items);
    v->items = nullptr;
    v->count = 0;
    v->capacity = 0;
}

struct zb_hash_slot_t
{
    uint64_t hash;
    uint32_t value;
};

struct zb_hash_t
{
    zb_hash_slot_t* slots;
    uint32_t        mask;
    uint32_t        used;
};

inline constexpr uint32_t ZB_HASH_START = 0xFFFFFFFFu;

bool zb_hash_insert(zb_hash_t* h, uint64_t hash, uint32_t value);
bool zb_hash_next(const zb_hash_t* h, uint64_t hash, uint32_t* cursor, uint32_t* value);
void zb_hash_free(zb_hash_t* h);
uint64_t zb_hash_text(const char* text);
uint64_t zb_hash_text_folded(const char* text);

enum zb_target_kind_t : uint8_t
{
    ZB_TARGET_NONE,
    ZB_TARGET_SOURCE,
    ZB_TARGET_ALIAS,
    ZB_TARGET_OUTPUT,
    ZB_TARGET_SOURCE_FILE,
    ZB_TARGET_POOL,
};

struct zb_target_t
{
    uint64_t offset;
    uint64_t field;
    uint32_t index;
    uint8_t  kind;
    int8_t   block;
};

struct zb_fixup_t
{
    uint64_t    offset;
    zb_target_t target;
};

struct zb_span_t
{
    uint64_t source;
    uint64_t size;
    uint64_t output;
};

struct zb_pool_t
{
    uint64_t offset;
    uint32_t key;
};

enum zb_piece_kind_t : uint8_t
{
    ZB_PIECE_COPY,
    ZB_PIECE_DATA,
    ZB_PIECE_PENDING,
};

struct zb_generator_t
{
    bool        (*fill)(const zb_generator_t* generator, uint8_t* out, uint64_t size);
    uint64_t    source;
    uint64_t    source_size;
    uint64_t    size;
};

struct zb_generated_t
{
    const zb_generator_t* generator;
    uint8_t*              data;
    uint64_t              capacity;
    bool                  growable;
};

struct zb_piece_t
{
    const zb_generator_t* generator;
    uint64_t file;
    uint64_t size;
    uint8_t* data;
    uint32_t fixup;
    uint32_t fixup_count;
    uint32_t span;
    uint32_t span_count;
    uint32_t pool;
    uint32_t pool_count;
    uint8_t  kind;
};

struct zb_segment_t
{
    uint64_t              out;
    uint64_t              size;
    const uint8_t*        data;
    const zb_generator_t* generator;
};

struct zb_patch_t
{
    uint64_t offset;
    uint64_t value;
};

struct zb_output_t
{
    uint64_t      size;
    zb_segment_t* segments;
    uint32_t      segment_count;
    zb_patch_t*   patches;
    uint32_t      patch_count;
    uint8_t**     owned;
    uint32_t      owned_count;
    uint32_t      segment_hint;
    uint32_t      patch_hint;
    zb_generated_t generated;
};

struct zb_asset_t
{
    const char*        name;
    int32_t            type;
    int32_t            source;
    uint64_t           header_marker;
    zb_target_t        header;
    zb_vec_t<uint32_t> main;
    zb_vec_t<uint32_t> deferred;
};

typedef void (*zb_line_t)(void* context, const char* line);

struct zb_builder_t
{
    const uint8_t*         zone;
    uint64_t               zone_size;
    const pcwalk_t*        walk;
    const pcwalk_index_t*  index;

    zb_vec_t<zb_asset_t>   assets;
    zb_vec_t<zb_piece_t>   pieces;
    zb_vec_t<zb_fixup_t>   piece_fixups;
    zb_vec_t<zb_span_t>    piece_spans;
    zb_vec_t<zb_pool_t>    piece_pools;
    zb_vec_t<const char*>  strings;
    int32_t*               script_map;
    uint32_t               script_count;
    int32_t*               asset_map;
    uint32_t               asset_count;
    zb_vec_t<uint64_t>     null_fields;
    bool                   null_sorted;
    zb_vec_t<char*>        pool_keys;
    zb_hash_t              pool_hash;
    zb_vec_t<char*>        owned;
    zb_vec_t<zb_generator_t*> generators;
    zb_generated_t*        generated;

    zb_line_t              line;
    void*                  line_context;

    uint8_t*               head;
    uint64_t               head_size;
    zb_vec_t<zb_segment_t> segments;
    uint64_t               out_size;
    zb_vec_t<zb_fixup_t>   fixups;
    uint64_t*              values;
    uint32_t*              order;
    zb_vec_t<zb_span_t>    spans;
    uint64_t*              pool_offsets;
    uint32_t               problems;
    bool                   failed;
    char                   error[ZB_LINE_SIZE];
};

struct zb_result_t
{
    bool     ok;
    bool     final_clean;
    uint32_t final_misses;
    uint8_t  header[PCWALK_HEADER_SIZE];
    char     error[PCWALK_ERROR_SIZE];
};

struct zb_build_options_t
{
    const uint8_t* template_header;
    const uint8_t* checksum;
    bool           check;
    bool           release_zone;
};

struct zb_rewrite_t
{
    zb_builder_t* b;
    zb_asset_t*   asset;
    uint32_t      pc;
    uint32_t      first;
    uint32_t      count;
    uint32_t      position;
    uint64_t      copy_start;
    uint64_t      copy_end;
    bool          copy_deferred;
    uint32_t      pending;
    bool          failed;
};

struct zb_struct_t
{
    zb_rewrite_t*        rw;
    uint64_t             source;
    uint32_t             source_size;
    uint8_t*             data;
    uint32_t             size;
    uint32_t             piece;
    zb_vec_t<zb_fixup_t> fixups;
    zb_vec_t<zb_span_t>  spans;
    zb_vec_t<zb_pool_t>  pools;
    const zb_generator_t* generator;
    bool                 failed;
};

bool zb_init(zb_builder_t* b, const uint8_t* zone, uint64_t size, const pcwalk_t* walk, const pcwalk_index_t* index);
void zb_free(zb_builder_t* b);
void zb_problem(zb_builder_t* b, const char* format, ...) __attribute__((format(printf, 2, 3)));

int32_t zb_add_script_string(zb_builder_t* b, const char* text);
bool zb_map_script_strings(zb_builder_t* b);
uint32_t zb_pool_key(zb_builder_t* b, const char* key);
bool zb_null_field(zb_builder_t* b, uint64_t field);
void zb_ps4_name(int32_t type, const char* name, char* out, size_t size);
void zb_dup_define(const char* name);
uint64_t zb_name_hash(const char* name);
void zb_game_techset_seen(const char* name, const char* zone);
void zb_game_mode_for(const char* zone);
bool zb_game_techset_known(const char* name);
bool zb_techset_console_name(const char* pc_name, char* out, size_t size);
bool zb_pc_name_skipped(const char* name);
void zb_techset_to_console(const char* pc_name);
bool zb_techset_is_console(const char* pc_name);
uint32_t zb_console_set_count();
uint64_t zb_console_set_at(uint32_t index);
void zb_console_set_add(uint64_t hash);
void zb_pc_names_provider(bool on);
void zb_pc_names_reset();
void zb_pc_state_reset();
size_t zb_pc_state_size();
void zb_pc_state_save(uint8_t* out);
bool zb_pc_state_load(const uint8_t* in, size_t size);
bool zb_compiled_set(const char* name);
void zb_compiled_set_add(const char* name);
bool zb_compiled_technique(const char* name, int technique);
void zb_compiled_technique_add(const char* name, int technique);

zb_target_t zb_source_target(int8_t block, uint64_t offset, uint64_t field);
zb_target_t zb_pool_target(uint32_t key);

uint32_t zb_copy_piece(zb_builder_t* b, uint64_t file, uint64_t size);
uint32_t zb_pending_piece(zb_builder_t* b);
bool zb_fill_piece(zb_builder_t* b, uint32_t piece, uint8_t* data, uint64_t size, const zb_fixup_t* fixups, uint32_t fixup_count, const zb_span_t* spans,
    uint32_t span_count, const zb_pool_t* pools, uint32_t pool_count);
uint32_t zb_data_piece(zb_builder_t* b, uint8_t* data, uint64_t size, const zb_fixup_t* fixups, uint32_t fixup_count, const zb_span_t* spans, uint32_t span_count,
    const zb_pool_t* pools, uint32_t pool_count);

const pcwalk_span_t* zb_reads(const zb_builder_t* b, uint32_t pc_asset, uint32_t* count);
const pcwalk_span_t* zb_deferred(const zb_builder_t* b, uint32_t pc_asset, uint32_t* count);
const char* zb_pc_name(const zb_builder_t* b, uint32_t pc_asset);

void zb_asset_init(zb_asset_t* asset, int32_t type, const char* name, int32_t source);
void zb_asset_clear(zb_asset_t* asset);
void zb_asset_free(zb_asset_t* asset);
bool zb_asset_main(zb_builder_t* b, zb_asset_t* asset, uint32_t piece);
bool zb_asset_deferred(zb_builder_t* b, zb_asset_t* asset, uint32_t piece);
void zb_set_header(zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset);
bool zb_copy_whole(zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset);
bool zb_add_asset(zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset);

bool zb_layout(zb_builder_t* b);
uint64_t zb_release_zone(zb_builder_t* b);
uint32_t zb_link(zb_builder_t* b, const pcwalk_t* output, const pcwalk_index_t* index);
bool zb_build(zb_builder_t* b, const zb_build_options_t* options, zb_result_t* result);
bool zb_output_take(zb_builder_t* b, zb_output_t* output);
bool zb_output_read(zb_output_t* output, uint64_t pos, void* data, size_t size);
void zb_output_free(zb_output_t* output);

void zb_rewrite_init(zb_rewrite_t* rw, zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset);
void zb_rewrite_range(zb_rewrite_t* rw, uint32_t first, uint32_t end);
bool zb_rw_fail(zb_rewrite_t* rw, const char* format, ...) __attribute__((format(printf, 2, 3)));
bool zb_rw_done(const zb_rewrite_t* rw);
bool zb_rw_has(const zb_rewrite_t* rw, uint32_t ahead);
const pcwalk_span_t* zb_rw_peek(zb_rewrite_t* rw, uint32_t ahead);
const pcwalk_span_t* zb_rw_take(zb_rewrite_t* rw);
const pcwalk_span_t* zb_rw_take_size(zb_rewrite_t* rw, uint64_t size);
const pcwalk_span_t* zb_rw_take_kind(zb_rewrite_t* rw, uint8_t kind);
bool zb_rw_copy(zb_rewrite_t* rw, uint32_t count);
bool zb_rw_copy_checked(zb_rewrite_t* rw, uint64_t size);
bool zb_rw_copy_to(zb_rewrite_t* rw, uint32_t end);
bool zb_rw_copy_span(zb_rewrite_t* rw, const pcwalk_span_t* read);
bool zb_rw_copy_deferred_span(zb_rewrite_t* rw, const pcwalk_span_t* read);
bool zb_rw_insert_bytes(zb_rewrite_t* rw, const void* data, uint64_t size, bool deferred);
bool zb_rw_flush(zb_rewrite_t* rw);
bool zb_rw_finish(zb_rewrite_t* rw);
bool zb_rw_finish_at(zb_rewrite_t* rw, uint32_t end);

bool zb_struct_rebuild(zb_struct_t* s, zb_rewrite_t* rw, const pcwalk_span_t* read, uint32_t size, bool deferred);
bool zb_struct_generate(zb_struct_t* s, zb_rewrite_t* rw, const pcwalk_span_t* read, uint32_t size, bool deferred, zb_generator_t* generator);
bool zb_struct_take(zb_struct_t* s, zb_rewrite_t* rw, uint32_t size, bool deferred);
bool zb_struct_insert(zb_struct_t* s, zb_rewrite_t* rw, uint32_t size, bool deferred);
bool zb_struct_move(zb_struct_t* s, uint32_t from, uint32_t to, uint32_t size);
bool zb_struct_move_all(zb_struct_t* s);
bool zb_struct_map_source(zb_struct_t* s, uint32_t from, uint32_t to, uint32_t size);
bool zb_struct_carry_pointer(zb_struct_t* s, uint32_t from, uint32_t to);
bool zb_struct_copy_file(zb_struct_t* s, uint64_t pc_file, uint32_t at, uint32_t size);
bool zb_struct_pointer(zb_struct_t* s, uint32_t at, zb_target_t target);
void zb_struct_clear_pointer(zb_struct_t* s, uint32_t at);
void zb_struct_marker(zb_struct_t* s, uint32_t at, uint64_t value);
bool zb_struct_pool(zb_struct_t* s, uint32_t key, uint32_t at);
void zb_struct_u8(zb_struct_t* s, uint32_t at, uint8_t value);
void zb_struct_u16(zb_struct_t* s, uint32_t at, uint16_t value);
void zb_struct_u32(zb_struct_t* s, uint32_t at, uint32_t value);
void zb_struct_u64(zb_struct_t* s, uint32_t at, uint64_t value);
void zb_struct_write(zb_struct_t* s, uint32_t at, const void* data, uint32_t size);
bool zb_struct_commit(zb_struct_t* s);
void zb_struct_abandon(zb_struct_t* s);

uint64_t zb_read64(const uint8_t* p);
uint32_t zb_read32(const uint8_t* p);
uint16_t zb_read16(const uint8_t* p);
void zb_write64(uint8_t* p, uint64_t v);
void zb_write32(uint8_t* p, uint32_t v);
void zb_write16(uint8_t* p, uint16_t v);
