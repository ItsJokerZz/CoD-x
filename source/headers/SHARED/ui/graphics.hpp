#pragma once

inline constexpr size_t IW_GRAPHICS_NAMES = 4096;
inline constexpr size_t IW_GRAPHICS_VALUE = 64;

struct iw_graphics_t
{
    uintptr_t cg_array;
    size_t    ads_fraction;
    void (*saved)(const char* name, const char* value);
    void (*poll)();
};

void iw_graphics_use(const iw_graphics_t* title);
void iw_graphics_own_dvar(const char* path, const char* name, const char* value);
void iw_graphics_uncheat(const char* const* names, int count);
void iw_graphics_keep_fov(uintptr_t Dvar_SetFromStringByNameFromSource);
bool iw_graphics_path(char* out, size_t size);
void iw_graphics_load(const char* path);
bool iw_graphics_save_pending();
void iw_graphics_frame();
