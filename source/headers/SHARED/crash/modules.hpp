#pragma once

inline constexpr int MODULES_MAX = 96;
inline constexpr size_t MODULE_NAME_MAX = 64;
inline constexpr size_t MODULE_FINGERPRINT_BYTES = 20;

struct module_range_t
{
    char     name[MODULE_NAME_MAX];
    uint64_t text_start;
    uint64_t text_end;
    uint64_t data_start;
    uint64_t data_end;
    uint8_t  fingerprint[MODULE_FINGERPRINT_BYTES];
    int32_t  handle;
    uint32_t segments;
    bool     execute_only;
};

struct module_table_t
{
    int            count;
    module_range_t modules[MODULES_MAX];
};

void modules_collect(module_table_t* table);
const module_range_t* module_find(const module_table_t& table, uint64_t address);
bool module_loaded(const char* name);
bool import_module(const void* stub, char* out, size_t size);
