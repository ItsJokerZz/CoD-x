#pragma once

inline constexpr int IW_CONTROLLERS = 4;

int iw_player_controller(int player);
int iw_controller_player(int controller);
uint32_t iw_controller_user(int controller);
bool iw_controller_ready(int controller);
int iw_player_of_user(int32_t user);
int iw_console_player();
bool iw_player_config(int player, char* out, size_t size);
uint64_t iw_user_xuid(uint32_t user, const char* salt);
void iw_players_frame();
