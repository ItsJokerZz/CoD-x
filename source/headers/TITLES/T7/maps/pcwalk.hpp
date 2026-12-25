#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr int PCWALK_BLOCKS = 10;
inline constexpr int PCWALK_ASSET_TYPES = 128;
inline constexpr uint32_t PCWALK_NONE = 0xFFFFFFFFu;
inline constexpr size_t PCWALK_HEADER_SIZE = 0x248;
inline constexpr size_t PCWALK_ERROR_SIZE = 256;
inline constexpr size_t PCWALK_PATH_SIZE = 768;
inline constexpr size_t PCWALK_NAME_SIZE = 64;

enum pcwalk_kind_t : uint8_t
{
    PCWALK_XSTRING,
    PCWALK_POINTER,
    PCWALK_INLINE_ARRAY,
    PCWALK_BLOB,
    PCWALK_ARRAY,
    PCWALK_EMBEDDED,
    PCWALK_SCRIPT_STRING,
    PCWALK_SIDE_EFFECT,
};

enum pcwalk_rule_t : uint8_t
{
    PCWALK_RULE_INLINE_OR_OFFSET,
    PCWALK_RULE_INLINE_OR_ALIAS,
    PCWALK_RULE_ASSET,
    PCWALK_RULE_INLINE_ONLY,
    PCWALK_RULE_NONZERO_INLINE,
    PCWALK_RULE_ALWAYS,
    PCWALK_RULE_OFFSET_ONLY,
    PCWALK_RULE_READ,
};

enum pcwalk_op_t : uint8_t
{
    PCWALK_OP_CONST,
    PCWALK_OP_FIELD,
    PCWALK_OP_PARAM,
    PCWALK_OP_ADD,
    PCWALK_OP_SUB,
    PCWALK_OP_MUL,
    PCWALK_OP_SHL,
    PCWALK_OP_SHR,
    PCWALK_OP_AND,
    PCWALK_OP_OR,
    PCWALK_OP_XOR,
    PCWALK_OP_DIV,
    PCWALK_OP_UNSUPPORTED,
};

enum pcwalk_test_op_t : uint8_t
{
    PCWALK_TEST_EQ,
    PCWALK_TEST_NE,
    PCWALK_TEST_LT,
    PCWALK_TEST_LE,
    PCWALK_TEST_GT,
    PCWALK_TEST_GE,
    PCWALK_TEST_LT_SIGNED,
    PCWALK_TEST_LE_SIGNED,
    PCWALK_TEST_GT_SIGNED,
    PCWALK_TEST_GE_SIGNED,
    PCWALK_TEST_ALL,
    PCWALK_TEST_ANY,
    PCWALK_TEST_NOT,
};

struct pcwalk_expr_t
{
    uint64_t value;
    uint32_t a;
    uint32_t b;
    int16_t  base;
    uint8_t  op;
    uint8_t  width;
};

struct pcwalk_test_t
{
    uint32_t a;
    uint32_t b;
    uint8_t  op;
};

struct pcwalk_slot_t
{
    uint32_t offset;
    uint32_t size;
    uint32_t element_size;
    uint32_t align;
    uint32_t count;
    uint32_t bytes;
    uint32_t cond;
    uint32_t variant;
    uint16_t cond_count;
    uint16_t variant_count;
    uint16_t order;
    int16_t  target;
    int16_t  asset;
    uint8_t  kind;
    uint8_t  rule;
    int8_t   push;
    uint8_t  alias;
};

struct pcwalk_type_t
{
    const char* name;
    uint32_t    size;
    uint32_t    align;
    uint32_t    field;
    uint16_t    field_count;
    int8_t      push;
};

struct pcwalk_root_t
{
    const char* name;
    uint32_t    align;
    int16_t     target;
    uint8_t     rule;
    int8_t      push;
    uint8_t     alias;
};

struct pcwalk_tables_t
{
    const pcwalk_type_t* types;
    const pcwalk_slot_t* fields;
    const pcwalk_slot_t* variants;
    const pcwalk_expr_t* exprs;
    const pcwalk_test_t* tests;
    const uint32_t*      lists;
    const pcwalk_root_t* roots;
    const int16_t*       names;
    uint32_t             type_count;
    uint32_t             field_count;
    uint32_t             variant_count;
    uint32_t             expr_count;
    uint32_t             test_count;
    uint32_t             list_count;
    const char*          source;
    uint8_t              platform;
};

inline constexpr uint8_t PCWALK_PLATFORM_PC = 0;
inline constexpr uint8_t PCWALK_PLATFORM_PS4 = 2;

extern const pcwalk_tables_t t7_pcwalk_pc;
extern const pcwalk_tables_t t7_pcwalk_ps4;

struct pcwalk_reader_t
{
    void*       context;
    bool        (*chunk)(void* context, const uint8_t** data, size_t* size);
    void        (*consume)(void* context, size_t size);
    const char* (*error)(void* context);
    uint64_t    size;
    bool        stable;
};

struct pcwalk_memory_t
{
    const uint8_t* data;
    size_t         size;
    size_t         used;
};

struct pcwalk_header_t
{
    uint64_t size;
    uint64_t external_size;
    uint64_t block_size[PCWALK_BLOCKS];
    uint32_t version;
    uint8_t  server;
    uint8_t  compression;
    uint8_t  platform;
    uint8_t  encrypted;
    char     name[PCWALK_NAME_SIZE];
};

enum pcwalk_span_kind_t : uint8_t
{
    PCWALK_SPAN_READ = 2,
    PCWALK_SPAN_STRING = 3,
    PCWALK_SPAN_DEFER_READ = 10,
};

enum pcwalk_pointer_kind_t : uint8_t
{
    PCWALK_POINTER_INLINE = 0,
    PCWALK_POINTER_INLINE_ALIAS = 1,
    PCWALK_POINTER_PACKED = 2,
    PCWALK_POINTER_PACKED_ALIAS = 3,
};

enum pcwalk_offset_kind_t : uint8_t
{
    PCWALK_OFFSET_ALIAS,
    PCWALK_OFFSET_DATA,
    PCWALK_OFFSET_STRING,
};

struct pcwalk_span_t
{
    uint64_t file;
    uint64_t size;
    uint64_t offset;
    int32_t  asset;
    int8_t   block;
    uint8_t  kind;
};

struct pcwalk_asset_t
{
    uint64_t start;
    uint64_t end;
    int32_t  type;
    uint32_t span;
    uint32_t span_count;
    uint32_t deferred;
    uint32_t deferred_count;
    uint32_t registration;
    uint32_t registration_count;
    uint32_t alias;
    uint32_t alias_count;
};

struct pcwalk_registration_t
{
    uint64_t offset;
    uint64_t file;
    uint64_t name_offset;
    uint32_t name;
    int32_t  asset;
    int32_t  type;
    int8_t   block;
    int8_t   name_block;
};

struct pcwalk_pointer_t
{
    uint64_t field;
    uint64_t target;
    uint8_t  kind;
    int8_t   block;
};

struct pcwalk_alias_t
{
    uint64_t slot;
    uint64_t header;
    int32_t  asset;
    int32_t  registration;
    int8_t   slot_block;
    int8_t   header_block;
};

struct pcwalk_inline_t
{
    uint64_t field;
    int32_t  asset;
    int32_t  registration;
};

struct pcwalk_script_t
{
    uint64_t field;
    uint32_t value;
    int32_t  asset;
};

struct pcwalk_text_t
{
    uint64_t file;
    uint64_t offset;
    uint32_t text;
    uint32_t length;
    int8_t   block;
};

struct pcwalk_t
{
    bool     ok;
    bool     exact;
    bool     blocks_ok;
    bool     clean;
    bool     recorded;
    char     error[PCWALK_ERROR_SIZE];
    char     path[PCWALK_PATH_SIZE];
    int32_t  failed_asset;
    int32_t  failed_type;
    uint64_t failed_start;
    uint64_t pos;
    uint64_t size;
    uint64_t left;
    uint64_t block_size[PCWALK_BLOCKS];
    uint64_t cursor[PCWALK_BLOCKS];
    uint64_t high[PCWALK_BLOCKS];
    uint64_t temp_high;
    uint32_t listed_strings;
    uint32_t listed_depends;
    uint32_t listed_assets;
    uint32_t offsets[3][4];
    uint32_t misses;

    pcwalk_asset_t*        assets;
    uint32_t               asset_count;
    pcwalk_span_t*         spans;
    uint32_t               span_count;
    pcwalk_registration_t* registrations;
    uint32_t               registration_count;
    pcwalk_pointer_t*      pointers;
    uint32_t               pointer_count;
    pcwalk_alias_t*        aliases;
    uint32_t               alias_count;
    pcwalk_alias_t*        data_aliases;
    uint32_t               data_alias_count;
    pcwalk_inline_t*       inlines;
    uint32_t               inline_count;
    pcwalk_script_t*       scripts;
    uint32_t               script_count;
    pcwalk_text_t*         texts;
    uint32_t               text_count;
    char*                  text;
    uint32_t               text_size;
    uint32_t*              script_list;
    uint32_t*              depend_list;
    uint64_t               asset_table;
    uint64_t               final_pos;
};

struct pcwalk_place_t
{
    uint64_t offset;
    uint64_t size;
    uint64_t file;
    int32_t  asset;
    int8_t   block;
    uint8_t  kind;
};

struct pcwalk_owner_t
{
    uint64_t key;
    int32_t  asset;
    uint32_t alias;
};

struct pcwalk_cell_t
{
    uint64_t offset;
    uint32_t name;
    uint32_t order;
    int32_t  type;
    int8_t   block;
};

struct pcwalk_index_t
{
    const pcwalk_t*   walk;
    pcwalk_place_t*   by_block[PCWALK_BLOCKS];
    uint32_t          block_count[PCWALK_BLOCKS];
    pcwalk_place_t*   by_file;
    uint32_t          file_count;
    pcwalk_pointer_t* pointers;
    uint32_t          pointer_count;
    pcwalk_owner_t*   owners;
    uint32_t          owner_count;
    pcwalk_inline_t*  inlines;
    uint32_t          inline_count;
    uint32_t*         by_header;
    uint32_t          by_header_count;
    pcwalk_cell_t*    cells;
    uint32_t          cell_count;
};

typedef void (*pcwalk_line_t)(void* context, const char* line);

bool t7_pcwalk_header(const uint8_t* data, size_t size, pcwalk_header_t* out, char* error, size_t error_size);
void t7_pcwalk_memory_reader(pcwalk_reader_t* reader, pcwalk_memory_t* memory, const uint8_t* data, size_t size);
bool t7_pcwalk_run(const pcwalk_tables_t* tables, const pcwalk_header_t* header, pcwalk_reader_t* reader, bool record, pcwalk_t* out);
void t7_pcwalk_free(pcwalk_t* walk);
void t7_pcwalk_failure(const pcwalk_t* walk, const pcwalk_tables_t* tables, pcwalk_line_t line, void* context);
const char* t7_pcwalk_text(const pcwalk_t* walk, uint32_t text);

bool t7_pcwalk_index(const pcwalk_t* walk, pcwalk_index_t* index);
void t7_pcwalk_index_free(pcwalk_index_t* index);
const pcwalk_pointer_t* t7_pcwalk_pointer(const pcwalk_index_t* index, uint64_t field);
uint32_t t7_pcwalk_pointers_in(const pcwalk_index_t* index, uint64_t start, uint64_t size, uint32_t* first);
bool t7_pcwalk_file_offset(const pcwalk_index_t* index, int block, uint64_t offset, uint64_t near, uint64_t* file);
bool t7_pcwalk_block_address(const pcwalk_index_t* index, uint64_t file, int* block, uint64_t* offset);
bool t7_pcwalk_follow(const pcwalk_index_t* index, uint64_t field, uint64_t* file);
int32_t t7_pcwalk_asset_at(const pcwalk_index_t* index, uint64_t file);
int32_t t7_pcwalk_alias_owner(const pcwalk_index_t* index, int block, uint64_t offset);
const pcwalk_alias_t* t7_pcwalk_alias(const pcwalk_index_t* index, int block, uint64_t offset);
const pcwalk_registration_t* t7_pcwalk_inline_registration(const pcwalk_index_t* index, uint64_t field);
const pcwalk_registration_t* t7_pcwalk_alias_registration(const pcwalk_index_t* index, int block, uint64_t offset);
const pcwalk_registration_t* t7_pcwalk_referenced(const pcwalk_index_t* index, uint64_t field);
const pcwalk_registration_t* t7_pcwalk_registration_at(const pcwalk_index_t* index, int block, uint64_t offset, uint64_t file);
const pcwalk_cell_t* t7_pcwalk_header_cell(const pcwalk_index_t* index, int32_t type, const char* name);
const char* t7_pcwalk_name(const pcwalk_t* walk, const pcwalk_registration_t* registration);
