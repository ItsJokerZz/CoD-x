#include "TITLES/S1/includes.hpp"

static void connect_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        console_error("connect", "usage: connect <ip>[:port] [password]");
        return;
    }

    s1_join_password_set(args.argc > 2 ? console_arg(args, 2) : "");
    s1_join_start(console_arg(args, 1));
}

static void reconnect_command(const console_args_t&)
{
    const char* const last = s1_join_last_address();

    if (!last[0])
    {
        console_error("reconnect", "no server was joined yet");
        return;
    }

    console_reply("reconnect", "reconnecting to %s", last);
    s1_join_reconnect();
}

void s1_network_commands_register()
{
    console_command("connect", connect_command);
    console_command("reconnect", reconnect_command);
}
