#include "includes.hpp"
#include "SHARED/console/commands/dvars.hpp"
#include "SHARED/console/commands/mods.hpp"
#include "SHARED/console/commands/server.hpp"
#include "SHARED/console/commands/commands.hpp"

void iw_commands_register()
{
    system_commands_register();
    overlay_commands_register();
    iw_dvar_commands_register();
    iw_server_commands_register();
    iw_mods_commands_register();
}
