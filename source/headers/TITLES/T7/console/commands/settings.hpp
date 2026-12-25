#pragma once

struct t7_setting_t
{
    const char* name;
    const char* fallback;
};

void t7_settings_register(const t7_setting_t* settings, int count);
