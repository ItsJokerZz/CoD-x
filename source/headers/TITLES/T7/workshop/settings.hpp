#pragma once

enum class t7_workshop_setting_t : int
{
    PauseInMatch,
    Resume,
    Notify,
    KeepAwake,
    SpeedUnit,
    Count
};

void t7_workshop_settings_register();
int t7_workshop_setting(t7_workshop_setting_t which);
