#pragma once

inline constexpr size_t IW_CLAN_SIZE = 5;
inline constexpr char IW_CLAN_DEFAULT[] = "xCoD";

void iw_clan_frame();
void iw_clan_joined(int player, const char* tag);
void iw_clan_left(int player);
void iw_clan_show(int player);
void iw_clan_set(int player, const char* typed);
bool iw_clan_value(char* out, size_t size);
