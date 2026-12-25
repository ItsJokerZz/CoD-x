#include "TITLES/T7/includes.hpp"

static constexpr size_t PLAYER_NAME_MAX = 64;
static constexpr size_t CLAN_TAG_MAX = 16;

static bool name_command(const console_args_t& args, const char*)
{
    const int player = console_player();

    if (player <= 0 || player >= LOCAL_PLAYERS)
        return false;

    const int at = console_set_target(args);
    char shown[PLAYER_NAME_MAX];

    if (args.argc <= at + 1)
    {
        t7_name_get(player, shown, sizeof(shown));
        log_info("name", "name is \"%s\" for player %d", shown, player + 1);
        return true;
    }

    t7_name_set(player, console_arg(args, at + 1), shown, sizeof(shown));

    if (shown[0])
        log_info("name", "name is \"%s\" for player %d", shown, player + 1);
    else
        log_info("name", "Player %d uses the PlayStation name again.", player + 1);

    return true;
}

static void clanname_command(const console_args_t& args)
{
    int player = console_player();

    if (player < 0 || player >= LOCAL_PLAYERS)
        player = 0;

    if (args.argc < 2)
    {
        char tag[CLAN_TAG_MAX];

        t7_clanname_get(player, tag, sizeof(tag));
        log_info("clanname", "clanname is \"%s\" for player %d", tag, player + 1);
        return;
    }

    char typed[CONSOLE_LINE_MAX];

    console_join(args, 1, typed, sizeof(typed));
    t7_clanname_set(player, typed);
}

void t7_profile_commands_register()
{
    t7_command_dvar("name", name_command);
    t7_command("clanname", clanname_command);
    t7_command_hidden("setClanName", clanname_command);
    t7_command_game("clanname");
}
