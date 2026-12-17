#include "TITLES/H1/includes.hpp"

static void clanname_command(const console_args_t& args)
{
    int player = console_player();

    if (player < 0 || player >= LOCAL_PLAYERS)
        player = 0;

    if (args.argc < 2)
    {
        h1_clanname_show(player);
        return;
    }

    char typed[CONSOLE_LINE_MAX];

    console_join(args, 1, typed, sizeof(typed));
    h1_clanname_set(player, typed);
}

void h1_profile_commands_register()
{
    console_command_value("clanname", clanname_command, h1_clanname_value, "xCoD");
    console_command_value("setClanName", clanname_command, h1_clanname_value, "xCoD");
}
