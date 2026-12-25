#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/controls.hpp"

const t7_setting_t T7_CONTROLS[T7_CONTROLS_COUNT] = {
    { "m_mouseSensitivity", "5" },
    { "m_pitch", "0.022" },
    { "m_mouseAcceleration", "0" },
    { "m_mouseFilter", "0" },
    { "cl_freelook", "1" },
    { "com_smoothFrames", "1" },
    { "m_yaw", "0.022" },
    { "textchat_enable", "1" },
    { "textchat_show_timestamps", "1" },
    { "textchat_show_channel", "1" },
    { "textchat_show_all", "1" },
    { "textchat_show_team", "1" },
    { "textchat_show_party", "1" },
    { "cl_voice", "1" },
    { "snd_voicechat_open_mic", "0" },
    { "snd_voicechat_record_level", "1" },
    { "mute_all_except_party", "0" },
    { "codx_autorun", "0" },
    { "codx_automove", "0" },
    { "codx_slidecancel", "0" },
};

static constexpr t7_setting_t REQUESTS[] = {
    { T7_KBM_CAPTURE, "0" },
    { T7_KBM_RESET, "0" },
    { T7_KBM_PRESS, "0" },
    { T7_KBM_CLICKER, "0" },
};

void t7_controls_settings_register()
{
    t7_settings_register(T7_CONTROLS, T7_CONTROLS_COUNT);
    t7_settings_register(REQUESTS, (int)(sizeof(REQUESTS) / sizeof(REQUESTS[0])));
}
