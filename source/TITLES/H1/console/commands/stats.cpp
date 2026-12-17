#include "TITLES/H1/includes.hpp"

static void unlockall_command(const console_args_t& args)
{
    h1_unlockall(console_arg(args, 1));
}

static void unlock_command(const console_args_t& args)
{
    h1_unlock(console_arg(args, 1), console_arg(args, 2));
}

void h1_stats_commands_register()
{
    console_command("unlockall", unlockall_command);
    console_command("unlock", unlock_command);
}
