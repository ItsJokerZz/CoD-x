#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/commands/network.hpp"

static void connect_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        log_info("connect", "usage: connect <ip>[:port] [password]");
        return;
    }

    iw_join_connect(console_arg(args, 1), args.argc > 2 ? console_arg(args, 2) : "");
}

static void reconnect_command(const console_args_t&)
{
    if (!iw_join_last_address()[0])
    {
        log_info("reconnect", "no server was joined yet");
        return;
    }

    iw_join_reconnect();
}

void iw_network_commands_register()
{
    console_command("connect", connect_command);
    console_command("reconnect", reconnect_command);
}
