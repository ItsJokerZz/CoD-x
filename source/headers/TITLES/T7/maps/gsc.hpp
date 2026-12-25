#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr size_t GSC_ERROR_SIZE = 384;
inline constexpr int GSC_BUILTIN_KINDS = 4;
inline constexpr uint16_t GSC_NO_PS4 = 0xFFFF;

enum gsc_operands_t : uint8_t
{
    GSC_OPERANDS_NONE,
    GSC_OPERANDS_U8,
    GSC_OPERANDS_U16,
    GSC_OPERANDS_U32,
    GSC_OPERANDS_SWITCH,
    GSC_OPERANDS_U64,
    GSC_OPERANDS_VEC,
    GSC_OPERANDS_U8_U32,
    GSC_OPERANDS_U8_U64,
    GSC_OPERANDS_ENDSWITCH,
    GSC_OPERANDS_LOCALS,
};

struct gsc_op_t
{
    const char* name;
    uint8_t     operands;
    uint16_t    ps4;
};

struct gsc_pc_value_t
{
    uint16_t value;
    uint8_t  op;
};

struct gsc_builtin_t
{
    uint32_t hash;
    int32_t  min;
    int32_t  max;
};

struct gsc_range_t
{
    bool    present;
    int32_t min;
    int32_t max;
};

struct gsc_pc_only_t
{
    uint32_t    hash;
    const char* name;
    gsc_range_t plugin[GSC_BUILTIN_KINDS];
};

struct gsc_tables_t
{
    const gsc_op_t*       ops;
    size_t                op_count;
    const gsc_pc_value_t* pc_values;
    size_t                pc_value_count;
    const gsc_builtin_t*  builtins[GSC_BUILTIN_KINDS];
    size_t                builtin_counts[GSC_BUILTIN_KINDS];
    const gsc_pc_only_t*  pc_only;
    size_t                pc_only_count;
};

struct gsc_export_t
{
    uint32_t name;
    uint32_t space;
    uint8_t  parameters;
    uint8_t  flags;
};

typedef bool (*gsc_lookup_t)(void* context, const char* script, const gsc_export_t** exports, size_t* count);

extern const gsc_tables_t t7_gsc_tables;

bool t7_gsc_convert(const gsc_tables_t* tables, uint8_t* buffer, size_t size, char* error, size_t error_size);
size_t t7_gsc_exports(const uint8_t* buffer, size_t size, gsc_export_t* out, size_t capacity);
bool t7_gsc_builtins(const gsc_tables_t* tables, const uint8_t* buffer, size_t size, const char* name, gsc_lookup_t lookup, void* context, char* error,
    size_t error_size);
uint32_t t7_gsc_crc32(const uint8_t* data, size_t size);
