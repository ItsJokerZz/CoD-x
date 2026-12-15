#include "TITLES/IW6/includes.hpp"

static void lui_restart_command(const console_args_t&)
{
    iw6_lui_restart();
}

static void lui_open_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        console_error("lui_open", "usage: lui_open <menu_name>");
        return;
    }

    iw6_lui_open(console_arg(args, 1));
}

void iw6_ui_commands_register()
{
    console_command("lui_restart", lui_restart_command);
    console_command("lui_open", lui_open_command);
}
