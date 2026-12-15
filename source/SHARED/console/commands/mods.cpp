#include "includes.hpp"
#include "SHARED/gsc/mods.hpp"
#include "SHARED/console/commands/mods.hpp"

static void loadmod_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        console_error("loadmod", "usage: loadmod mods/<folder>");
        return;
    }

    iw_mods_load(console_arg(args, 1), "loadmod");
}

static void unloadmod_command(const console_args_t&)
{
    iw_mods_unload("unloadmod");
}

void iw_mods_commands_register()
{
    console_command("loadmod", loadmod_command);
    console_command("unloadmod", unloadmod_command);
}
