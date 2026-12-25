#pragma once

inline constexpr int T7_XPAK_SLOTS = 64;
inline constexpr size_t T7_XPAK_NAME = 64;

struct t7_xpaks_t
{
    char names[T7_XPAK_SLOTS][T7_XPAK_NAME];
};

bool t7_output_install();
bool t7_output_game_install();
bool t7_output_sound_install();

void t7_output_asset_done(int32_t type, const char* name);
void t7_output_asset_served(const char* name);
void t7_output_mod_frame();
void t7_output_usermap(const char* folder);

void t7_output_xpaks_note(t7_xpaks_t* before);
void t7_output_xpaks_report(const t7_xpaks_t& before, const char* name, const char* folder);
