#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/chat.hpp"

static constexpr int32_t TIME_IN_GAME = 15000;
static constexpr int32_t TIME_IN_LOBBY = 45000;
static constexpr int32_t TIME_MAX = 100000;
static constexpr uint8_t COLOR_DEFAULTS[T7_CHAT_CHANNELS][4] = { { 240, 230, 140, 255 }, { 0, 255, 255, 255 }, { 30, 144, 255, 255 } };

const char* const T7_CHAT_COLORS[T7_CHAT_CHANNELS] = { "chatChannelColorAll", "chatChannelColorTeam", "chatChannelColorParty" };

void t7_chat_settings_register()
{
    t7_dvar_register_int("chatTimeInGame", TIME_IN_GAME, 0, TIME_MAX);
    t7_dvar_register_int("chatTimeLobby", TIME_IN_LOBBY, 0, TIME_MAX);
    t7_dvar_register_bool("chatClientEnabled", true);

    for (int channel = 0; channel < T7_CHAT_CHANNELS; ++channel)
        t7_dvar_register_color(T7_CHAT_COLORS[channel], COLOR_DEFAULTS[channel]);
}
