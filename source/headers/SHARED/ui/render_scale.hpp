#pragma once

inline constexpr char IW_RENDER_SCALE_DVAR[] = "codx_render_scale";
inline constexpr char IW_RENDER_SCALE_DEFAULT[] = "100";

struct iw_render_size_t
{
    uintptr_t R_SetRenderSize;
    uintptr_t mode_size;
    uintptr_t size;
    uintptr_t client_size;
    uintptr_t shared_depth;
    uintptr_t luminance_passes;
    uintptr_t remote_updates;
    int       steps;
    bool (*install)();
    void (*set_aspect)(uintptr_t sizes, float width, float height);
    bool (*hold)();
    void (*rebuild)();
    void (*release)();
};

bool iw_render_scale_install(const iw_render_size_t* title);
void iw_render_step_begin(int step);
void iw_render_step_end();
void iw_render_scale_frame();
