#include "TITLES/H1/includes.hpp"

void h1_commands_register()
{
    iw_commands_register();
    h1_network_commands_register();
    h1_ui_commands_register();
    h1_profile_commands_register();
    h1_stats_commands_register();
}
