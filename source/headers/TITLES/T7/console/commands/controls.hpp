#pragma once

#include "TITLES/T7/console/commands/settings.hpp"

enum t7_controls_setting_t
{
    T7_CONTROLS_SENSITIVITY,
    T7_CONTROLS_PITCH,
    T7_CONTROLS_ACCEL,
    T7_CONTROLS_FILTER,
    T7_CONTROLS_FREELOOK,
    T7_CONTROLS_SMOOTH_FRAMES,
    T7_CONTROLS_YAW,
    T7_CONTROLS_MOUSE_COUNT,
    T7_CONTROLS_COUNT = 20
};

inline constexpr char T7_KBM_CAPTURE[] = "codx_kbm_capture";
inline constexpr char T7_KBM_RESET[] = "codx_kbm_reset";
inline constexpr char T7_KBM_PRESS[] = "codx_kbm_press";
inline constexpr char T7_KBM_CLICKER[] = "codx_kbm_clicker";

extern const t7_setting_t T7_CONTROLS[T7_CONTROLS_COUNT];

void t7_controls_settings_register();
