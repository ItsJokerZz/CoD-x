#include "TITLES/IW6/includes.hpp"

void iw6_commands_register()
{
    iw_commands_register();
    iw6_network_commands_register();
    iw6_stats_commands_register();
    iw6_ui_commands_register();
    iw6_profile_commands_register();
}
