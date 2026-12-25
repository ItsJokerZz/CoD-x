#pragma once

inline constexpr size_t IW_DVAR_NAME = 0x0;
inline constexpr size_t IW_DVAR_FLAGS = 0x8;
inline constexpr size_t IW_DVAR_TYPE = 0xC;
inline constexpr size_t IW_DVAR_HASHED_FLAGS = 0x4;
inline constexpr size_t IW_DVAR_HASHED_TYPE = 0x8;
inline constexpr size_t IW_DVAR_CURRENT = 0x10;
inline constexpr size_t IW_DVAR_LATCHED = 0x20;
inline constexpr size_t IW_DVAR_RESET = 0x30;
inline constexpr size_t IW_DVAR_DOMAIN_MIN = 0x40;
inline constexpr size_t IW_DVAR_DOMAIN_MAX = 0x44;
inline constexpr size_t IW_DVAR_DOMAIN_COUNT = 0x40;
inline constexpr size_t IW_DVAR_DOMAIN_STRINGS = 0x48;
inline constexpr size_t IW_DVAR_NEXT = 0x50;
inline constexpr size_t IW_DVAR_SIZE = 0x58;

inline constexpr int8_t IW_DVAR_BOOL = 0;
inline constexpr int8_t IW_DVAR_FLOAT = 1;
inline constexpr int8_t IW_DVAR_VEC2 = 2;
inline constexpr int8_t IW_DVAR_VEC3 = 3;
inline constexpr int8_t IW_DVAR_VEC4 = 4;
inline constexpr int8_t IW_DVAR_INT = 5;
inline constexpr int8_t IW_DVAR_ENUM = 6;
inline constexpr int8_t IW_DVAR_STRING = 7;
inline constexpr int8_t IW_DVAR_COLOR = 8;
inline constexpr int8_t IW_DVAR_RGB = 9;
inline constexpr int8_t DVAR_INT64 = 32;
inline constexpr int8_t DVAR_UINT64 = 33;

inline constexpr uint32_t DVAR_FLAG_CHEAT = 0x4;
inline constexpr uint32_t DVAR_FLAG_REPLICATED = 0x8;

bool dvar_value_text(int8_t type, uintptr_t value, uintptr_t domain, char* out, size_t size);
void dvar_domain_text(int8_t type, uintptr_t domain, char* out, size_t size);

size_t iw_dvar_flags_at();
size_t iw_dvar_type_at();
const char* iw_dvar_name(uintptr_t dvar);
uintptr_t iw_dvar_find(const char* name);
bool iw_dvar_text(uintptr_t dvar, size_t slot, char* out, size_t size);
bool iw_dvar_on(const char* name, bool fallback);
bool iw_dvar_describe(const char* name, console_detail_t* out);
void iw_dvar_each(void (*each)(const char* name, void* user), void* user);
bool iw_command_exists(const char* name);
void iw_command_each(void (*each)(const char* name, void* user), void* user);
