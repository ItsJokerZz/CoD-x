#pragma once

enum class game : uint8_t
{
    Unsupported,
    IW6,
    H1,
    T7,
    S1
};

inline constexpr int LOCAL_PLAYERS = 2;

inline game g_game = game::Unsupported;
inline volatile bool g_game_detected = false;

game detect_current_game();
const char* game_tag(game game);
bool launch_mp_enabled();
bool launch_mp_set(bool enabled);
