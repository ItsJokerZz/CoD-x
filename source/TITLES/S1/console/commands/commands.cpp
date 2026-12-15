#include "TITLES/S1/includes.hpp"

void s1_commands_register()
{
    iw_commands_register();
    s1_network_commands_register();
    s1_stats_commands_register();
    s1_ui_commands_register();
    s1_profile_commands_register();
}
