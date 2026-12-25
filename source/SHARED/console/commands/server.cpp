#include "includes.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/console/commands/server.hpp"

struct host_command_t
{
    const char*       name;
    console_handler_t handler;
};

static const host_command_t HOST_COMMANDS[] = {
    { "status", iw_server_status },
    { "clientkick", iw_server_clientkick },
    { "kick", iw_server_kick },
    { "say", iw_server_say },
    { "say_team", iw_server_say_team },
    { "tell", iw_server_tell },
    { "map", iw_server_map },
    { "devmap", iw_server_map },
    { "map_restart", iw_server_map_restart },
    { "fast_restart", iw_server_map_restart },
    { "map_rotate", iw_server_map_rotate },
    { "spawnBot", iw_server_spawn_bot },
    { "removeBot", iw_server_remove_bot },
};

static void run_host_command(const console_args_t& args)
{
    for (const host_command_t& command : HOST_COMMANDS)
    {
        if (str_equals_nocase(command.name, console_arg(args, 0)))
        {
            command.handler(args);
            return;
        }
    }
}

void iw_server_commands_register()
{
    bool all = true;

    for (const host_command_t& command : HOST_COMMANDS)
        all = console_command(command.name, iw_server_queue) && all;

    iw_server_set_runner(run_host_command);

    if (!all)
        log_warning("server", "some host commands could not be registered");
}
