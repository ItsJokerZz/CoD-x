#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/commands.hpp"
#include "TITLES/T7/console/commands/assets.hpp"
#include "TITLES/T7/console/commands/binds.hpp"
#include "TITLES/T7/console/commands/cheats.hpp"
#include "TITLES/T7/console/commands/dvars.hpp"
#include "TITLES/T7/console/commands/maps.hpp"
#include "TITLES/T7/console/commands/mods.hpp"
#include "TITLES/T7/console/commands/network.hpp"
#include "TITLES/T7/console/commands/players.hpp"
#include "TITLES/T7/console/commands/profile.hpp"
#include "TITLES/T7/console/commands/stats.hpp"
#include "TITLES/T7/console/commands/ui.hpp"
#include "TITLES/T7/console/commands/weapons.hpp"

void t7_commands_register()
{
    system_commands_register();
    t7_assets_commands_register();
    t7_binds_commands_register();
    t7_cheats_commands_register();
    t7_dvars_commands_register();
    t7_maps_commands_register();
    t7_mods_commands_register();
    t7_network_commands_register();
    t7_players_commands_register();
    t7_profile_commands_register();
    t7_stats_commands_register();
    t7_ui_commands_register();
    t7_weapons_commands_register();
}
