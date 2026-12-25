#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/commands/stats.hpp"

static void unlockall_command(const console_args_t& args)
{
    g_iw->unlockall(console_arg(args, 1));
}

static void unlock_command(const console_args_t& args)
{
    g_iw->unlock(console_arg(args, 1), console_arg(args, 2));
}

static void unlockstats_command(const console_args_t&)
{
    g_iw->unlock_stats();
}

void iw_stats_commands_register()
{
    console_command("unlockall", unlockall_command);
    console_command("unlock", unlock_command);

    if (g_iw->unlock_stats)
        console_command("unlockstats", unlockstats_command);
}
