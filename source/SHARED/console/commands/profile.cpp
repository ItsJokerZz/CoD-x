#include "includes.hpp"
#include "SHARED/game/clan.hpp"
#include "SHARED/console/commands/profile.hpp"

static void clanname_command(const console_args_t& args)
{
    const int player = iw_console_player();

    if (args.argc < 2)
    {
        iw_clan_show(player);
        return;
    }

    char typed[CONSOLE_LINE_MAX];

    console_join(args, 1, typed, sizeof(typed));
    iw_clan_set(player, typed);
}

void iw_profile_commands_register()
{
    console_command_value("clanname", clanname_command, iw_clan_value, IW_CLAN_DEFAULT);
    console_command_value("setClanName", clanname_command, iw_clan_value, IW_CLAN_DEFAULT);
}
