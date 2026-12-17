#include "TITLES/IW6/includes.hpp"

static void clanname_command(const console_args_t& args)
{
    int player = console_player();

    if (player < 0 || player >= LOCAL_PLAYERS)
        player = 0;

    if (args.argc < 2)
    {
        iw6_clanname_show(player);
        return;
    }

    char typed[CONSOLE_LINE_MAX];

    console_join(args, 1, typed, sizeof(typed));
    iw6_clanname_set(player, typed);
}

void iw6_profile_commands_register()
{
    console_command_value("clanname", clanname_command, iw6_clanname_value, "xCoD");
    console_command_value("setClanName", clanname_command, iw6_clanname_value, "xCoD");
}
