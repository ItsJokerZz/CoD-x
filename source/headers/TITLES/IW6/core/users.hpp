#pragma once

inline constexpr char IW6_STATS_FILE[] = "stats_profile";
inline constexpr char IW6_STATS_BACKUP[] = "stats_profile.bak";

uint32_t iw6_user_id();
bool iw6_user_local();
bool iw6_user_folder(char* out, size_t size);
void iw6_users_tick();
