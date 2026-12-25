#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr char NO_USER[] = "That player has no saved settings yet.";
static constexpr char UNLOCK_NAMES[] = "unlock: purchases, slots, outfits, attachments_*, camos_*, reticles_*, cards_* (cp, mp or zm), loot_mp or loot_zm";

static void unlockall_command(const console_args_t& args)
{
    const char* value = console_arg(args, 1);
    const bool on = !value[0] || parse_bool_or(value, true);
    const int player = t7_cmd::command_player();

    if (!t7_unlock_set_all(player, on))
    {
        log_error("unlock", "%s", NO_USER);
        return;
    }

    if (on)
    {
        char command[128];

        snprintf(command, sizeof(command), "set codx_stats_max_mp %d; set codx_stats_max_zm %d; set codx_stats_max_cp %d\n", player, player, player);
        ((void (*)(int, const char*))game_offset(t7_addr::console::Cbuf_AddText))(0, command);
        log_info("unlockall", "Everything is unlocked, each mode reaches its top level the next time you play it.");
    }
}

static void unlock_command(const console_args_t& args)
{
    const char* name = console_arg(args, 1);

    if (!name[0])
    {
        t7_unlock_report();
        return;
    }

    const int result = t7_unlock_set(t7_cmd::command_player(), name, console_arg(args, 2));

    if (result == T7_UNLOCK_NO_USER)
        log_error("unlock", "%s", NO_USER);
    else if (result == T7_UNLOCK_UNKNOWN)
        log_info("unlock", "%s", UNLOCK_NAMES);
}

void t7_stats_commands_register()
{
    t7_command("unlockall", unlockall_command);
    t7_command("unlock", unlock_command);
}
