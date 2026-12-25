#pragma once

inline constexpr uint16_t T7_SHARE_PORT = 27080;
inline constexpr char T7_SHARE_KEY[] = "codx_share";
inline constexpr char T7_SHARE_MOD_KEY[] = "codx_mod";

void t7_share_frame();
void t7_share_info(const char* map, char* out, size_t size);
