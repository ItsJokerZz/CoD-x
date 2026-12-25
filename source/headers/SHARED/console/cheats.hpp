#pragma once

inline constexpr int IW_PLAYERS = 18;

bool iw_cheats_install();
void iw_cheats_register_dvars();
void iw_cheats_frame();
void iw_cheats_queue(const console_args_t& args);
bool iw_cheats_from_player(int slot, const char* line);
bool iw_player_muted(int slot);
void iw_player_mute(int slot, bool muted);
