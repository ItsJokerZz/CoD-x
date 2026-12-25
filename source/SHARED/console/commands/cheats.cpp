#include "includes.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/console/cheats.hpp"
#include "SHARED/console/commands/cheats.hpp"

static void mute_command(const console_args_t& args)
{
    const bool mute = str_equals_nocase(console_arg(args, 0), "muteclient");
    const char* const value = console_arg(args, 1);
    char* end = nullptr;
    const long client = strtol(value, &end, 10);

    if (!value[0] || (end && *end) || client < 0 || client >= IW_PLAYERS)
    {
        log_info(console_arg(args, 0), "usage: %s <num>, 0 to %d, see status", console_arg(args, 0), IW_PLAYERS - 1);
        return;
    }

    if (!iw_server_player((int)client))
    {
        log_info(console_arg(args, 0), "no player in slot %ld", client);
        return;
    }

    iw_player_mute((int)client, mute);
    log_info(console_arg(args, 0), "Client %ld is %s.", client, mute ? "muted" : "unmuted");
}

void iw_cheat_commands_register()
{
    static const char* const CHEATS[] = { "god", "demigod", "notarget", "noclip", "ufo", "give", "take", "drop", "kill" };

    if (iw_cheats_install())
        for (const char* const name : CHEATS)
            console_command(name, iw_cheats_queue);

    console_command("muteclient", mute_command);
    console_command("unmuteclient", mute_command);
}
