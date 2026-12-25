#include "TITLES/T7/includes.hpp"

static constexpr const char* CHAT_COMMANDS[] = { "say", "say_team", "say_party" };

static void connect_command(const console_args_t& args)
{
    t7_servers_connect(console_arg(args, 1), console_arg(args, 2));
}

static bool say_command(const console_args_t& args, const char* text)
{
    int32_t channel = 0;

    return t7_chat_channel(args.argv[0], &channel) && t7_chat_send(channel, text);
}

void t7_network_commands_register()
{
    t7_command("connect", connect_command);

    for (const char* const name : CHAT_COMMANDS)
        t7_command_line(name, say_command);
}
