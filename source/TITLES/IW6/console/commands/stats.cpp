#include "TITLES/IW6/includes.hpp"

static void unlockall_command(const console_args_t& args)
{
    iw6_unlockall(console_arg(args, 1));
}

static void unlock_command(const console_args_t& args)
{
    iw6_unlock(console_arg(args, 1), console_arg(args, 2));
}

static void unlockstats_command(const console_args_t&)
{
    iw6_playerdata_unlock_stats();
}

void iw6_stats_commands_register()
{
    console_command("unlockall", unlockall_command);
    console_command("unlock", unlock_command);
    console_command("unlockstats", unlockstats_command);
}
