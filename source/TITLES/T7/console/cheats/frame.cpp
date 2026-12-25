#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"
#include "TITLES/T7/console/commands/ui.hpp"

using namespace t7_cmd;

bool t7_commands_install()
{
    const bool launch = t7_launch_install();
    const bool think = think_install();
    const bool move = move_install();
    const bool damage = damage_install();
    const bool forward = forward_install();

    if (!think || !move || !damage || !forward)
        log_error("cheats", "Some cheat commands do not work, a hook failed.");

    if (!ranking_install())
        log_warning("cheats", "Matches with cheats on still count for your stats, a hook failed.");

    return launch && think && move && damage && forward;
}

void t7_commands_tick()
{
    if (g_cheats)
        force_cheats(1);

    players_tick();
}

void t7_commands_frame()
{
    t7_commands_add_to_game();
    reset_cheat_dvars();
    match_exit_tick();
    t7_launch_frame();
    t7_ui_commands_frame();
    weapon_limit_tick();
    publish_cheated();
}
