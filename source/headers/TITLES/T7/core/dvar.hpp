#pragma once

inline constexpr size_t T7_DVAR_FLAGS = 0x10;
inline constexpr size_t T7_DVAR_TYPE = 0x14;
inline constexpr size_t T7_DVAR_CURRENT = 0x20;
inline constexpr size_t T7_DVAR_LATCHED = 0x38;
inline constexpr size_t T7_DVAR_RESET = 0x50;
inline constexpr size_t T7_DVAR_DOMAIN_COUNT = 0x68;
inline constexpr size_t T7_DVAR_DOMAIN_STRINGS = 0x70;
inline constexpr size_t T7_DVAR_NEXT = 0x78;

inline constexpr size_t T7_DVAR_SIZE = 0x80;
inline constexpr size_t T7_DVAR_DOMAIN_MIN = 0x68;
inline constexpr size_t T7_DVAR_DOMAIN_MAX = 0x6C;
inline constexpr size_t T7_DVAR_DOMAIN_MAX64 = 0x70;
inline constexpr size_t T7_DVAR_SESSION_DVARS = 0x20;

inline constexpr int32_t T7_DVAR_BOOL = 1;
inline constexpr int32_t T7_DVAR_FLOAT = 2;
inline constexpr int32_t T7_DVAR_VEC2 = 3;
inline constexpr int32_t T7_DVAR_VEC3 = 4;
inline constexpr int32_t T7_DVAR_VEC4 = 5;
inline constexpr int32_t T7_DVAR_INT = 6;
inline constexpr int32_t T7_DVAR_ENUM = 7;
inline constexpr int32_t T7_DVAR_STRING = 8;
inline constexpr int32_t T7_DVAR_COLOR = 9;
inline constexpr int32_t T7_DVAR_INT64 = 10;
inline constexpr int32_t T7_DVAR_UINT64 = 11;
inline constexpr int32_t T7_DVAR_LINEAR_COLOR = 12;
inline constexpr int32_t T7_DVAR_COLOR_XYZ = 13;
inline constexpr int32_t T7_DVAR_COLOR_LAB = 14;
inline constexpr int32_t T7_DVAR_SESSION = 15;

inline constexpr uint32_t T7_DVAR_LATCH = 0x10u;
inline constexpr uint32_t T7_DVAR_PROTECTED = 0x20u | 0x80u | 0x100u;

bool t7_dvar_protect_install();
bool t7_strings_guard_install();
uint32_t t7_dvar_hash(const char* name);
uintptr_t t7_dvar_find(const char* name);
uintptr_t t7_dvar_register_int(const char* name, int32_t value, int32_t min, int32_t max);
uintptr_t t7_dvar_register_float(const char* name, float value, float min, float max);
uintptr_t t7_dvar_register_bool(const char* name, bool value);
uintptr_t t7_dvar_register_color(const char* name, const uint8_t* rgba);
const char* t7_dvar_string(uintptr_t dvar);
const char* t7_dvar_checked(uintptr_t dvar);
const char* t7_dvar_text(const char* name);
bool t7_dvar_read(const char* name, char* out, size_t size);
bool t7_dvar_on(const char* name, bool fallback);
int32_t t7_dvar_number(const char* name, int32_t fallback);

void t7_dvar_set(const char* name, const char* value);
void t7_dvar_set_int(uintptr_t dvar, int32_t value);
void t7_dvar_set_bool(uintptr_t dvar, bool value);
void t7_dvar_set_string(uintptr_t dvar, const char* value);
bool t7_dvar_get_bool(uintptr_t dvar);

void t7_dvar_player_name(char* out, size_t size, const char* name, uint32_t player);
