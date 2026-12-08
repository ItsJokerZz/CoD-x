#pragma once

inline constexpr size_t IW6_DVAR_NAME = 0x0;
inline constexpr size_t IW6_DVAR_FLAGS = 0x8;
inline constexpr size_t IW6_DVAR_TYPE = 0xC;
inline constexpr size_t IW6_DVAR_CURRENT = 0x10;
inline constexpr size_t IW6_DVAR_LATCHED = 0x20;
inline constexpr size_t IW6_DVAR_RESET = 0x30;
inline constexpr size_t IW6_DVAR_DOMAIN_MIN = 0x40;
inline constexpr size_t IW6_DVAR_DOMAIN_MAX = 0x44;
inline constexpr size_t IW6_DVAR_DOMAIN_COUNT = 0x40;
inline constexpr size_t IW6_DVAR_DOMAIN_STRINGS = 0x48;
inline constexpr size_t IW6_DVAR_NEXT = 0x50;
inline constexpr size_t IW6_DVAR_SIZE = 0x58;

inline constexpr int8_t IW6_DVAR_BOOL = 0;
inline constexpr int8_t IW6_DVAR_FLOAT = 1;
inline constexpr int8_t IW6_DVAR_VEC2 = 2;
inline constexpr int8_t IW6_DVAR_VEC3 = 3;
inline constexpr int8_t IW6_DVAR_VEC4 = 4;
inline constexpr int8_t IW6_DVAR_INT = 5;
inline constexpr int8_t IW6_DVAR_ENUM = 6;
inline constexpr int8_t IW6_DVAR_STRING = 7;
inline constexpr int8_t IW6_DVAR_COLOR = 8;
inline constexpr int8_t IW6_DVAR_RGB = 9;

uintptr_t iw6_dvar_find(const char* name);
bool iw6_dvar_text(uintptr_t dvar, size_t slot, char* out, size_t size);
bool iw6_dvar_on(const char* name, bool fallback);
bool iw6_dvar_describe(const char* name, console_detail_t* out);
void iw6_dvar_each(void (*each)(const char* name, void* user), void* user);
bool iw6_command_exists(const char* name);
void iw6_command_each(void (*each)(const char* name, void* user), void* user);
