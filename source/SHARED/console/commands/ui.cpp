#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/commands/ui.hpp"

static void lui_restart_command(const console_args_t&)
{
    g_iw->lui_restart();
}

static void lui_open_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        log_info("lui_open", "usage: lui_open <name>");
        return;
    }

    g_iw->lui_open(console_arg(args, 1));
}

void iw_ui_commands_register()
{
    if (g_iw->lui_restart)
        console_command("lui_restart", lui_restart_command);

    console_command("lui_open", lui_open_command);
}
