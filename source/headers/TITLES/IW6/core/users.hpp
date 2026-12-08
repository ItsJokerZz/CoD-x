#pragma once

inline constexpr char IW6_SETTINGS_FILE[] = "config.cfg";
inline constexpr char IW6_GRAPHICS_FILE[] = "graphics.cfg";
inline constexpr char IW6_BINDS_FILE[] = "binds.cfg";
inline constexpr char IW6_STATS_FILE[] = "stats_profile";
inline constexpr char IW6_STATS_BACKUP[] = "stats_profile.bak";

uint32_t iw6_user_id();
bool iw6_user_ready();
bool iw6_user_folder(char* out, size_t size);
bool iw6_user_file(const char* leaf, char* out, size_t size);
bool iw6_user_config(char* out, size_t size);
void iw6_users_tick();
