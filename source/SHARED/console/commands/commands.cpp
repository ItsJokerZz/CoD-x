#include "includes.hpp"
#include "SHARED/console/commands/assets.hpp"
#include "SHARED/console/commands/cheats.hpp"
#include "SHARED/console/commands/dvars.hpp"
#include "SHARED/console/commands/mods.hpp"
#include "SHARED/console/commands/server.hpp"
#include "SHARED/console/commands/network.hpp"
#include "SHARED/console/commands/profile.hpp"
#include "SHARED/console/commands/stats.hpp"
#include "SHARED/console/commands/ui.hpp"
#include "SHARED/console/commands/commands.hpp"

void iw_commands_register()
{
    system_commands_register();
    overlay_commands_register();
    iw_dvar_commands_register();
    iw_server_commands_register();
    iw_cheat_commands_register();
    iw_asset_commands_register();
    iw_mods_commands_register();
    iw_network_commands_register();
    iw_stats_commands_register();
    iw_ui_commands_register();
    iw_profile_commands_register();
}
