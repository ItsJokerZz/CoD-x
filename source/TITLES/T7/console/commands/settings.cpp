#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/settings.hpp"

void t7_settings_register(const t7_setting_t* settings, int count)
{
    for (int i = 0; i < count; ++i)
        if (settings[i].fallback && !t7_dvar_find(settings[i].name))
            t7_dvar_set(settings[i].name, settings[i].fallback);
}
