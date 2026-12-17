#include "TITLES/H1/includes.hpp"

static void lui_open_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        console_error("lui_open", "usage: lui_open <menu_name>");
        return;
    }

    h1_lui_open(console_arg(args, 1));
}

void h1_ui_commands_register()
{
    console_command("lui_open", lui_open_command);
}
