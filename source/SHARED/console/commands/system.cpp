#include "includes.hpp"
#include "SHARED/console/commands/dumpfile.hpp"
#include "SHARED/console/commands/log.hpp"

static constexpr char EXIT_TARGET[] = "exit";

void system_exit()
{
    log_info("system", "quitting...");

    sceSystemServiceLoadExec(EXIT_TARGET, nullptr);
}

static void exit_command(const console_args_t& args)
{
    (void)args;

    system_exit();
}

static constexpr char APP_FOLDER[] = "/app0/";
static constexpr size_t RESTART_PATH_SIZE = 128;
static module_table_t g_restart_modules;

static void vid_restart_command(const console_args_t&)
{
    modules_collect(&g_restart_modules);

    const module_range_t* const game = module_find(g_restart_modules, get_base_address());

    if (!game || !game->name[0])
    {
        log_warning("system", "vid_restart: the game's executable was not found");
        return;
    }

    static char path[RESTART_PATH_SIZE];
    snprintf(path, sizeof(path), "%s%s", APP_FOLDER, game->name);

    log_info("system", "restarting the game");

    sceSystemServiceLoadExec(path, nullptr);
}

static bool launch_mp_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", launch_mp_enabled() ? 1 : 0) > 0;
}

static void launch_mp_command(const console_args_t& args)
{
    const char* value = console_arg(args, 1);

    if (!value[0])
    {
        log_info("launch_mp", "launch_mp is \"%d\"", launch_mp_enabled() ? 1 : 0);
        return;
    }

    const bool enabled = atoi(value) != 0;

    if (enabled != launch_mp_enabled() && !launch_mp_set(enabled))
        log_warning("system", "launch_mp could not be saved to config.cfg");

    if (g_iw)
        iw_cbuf_add(enabled ? "set codx_launch_mp 1\n" : "set codx_launch_mp 0\n");
}

static bool auto_update_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", update_enabled() ? 1 : 0) > 0;
}

static void auto_update_command(const console_args_t& args)
{
    const char* const value = console_arg(args, 1);

    if (!value[0])
        log_info("update", "%s is \"%d\"", UPDATE_SETTING, update_enabled() ? 1 : 0);
    else if (!update_enable(atoi(value) != 0))
        log_warning("update", "%s could not be saved", UPDATE_SETTING);
}

static void player_command(const console_args_t& args)
{
    const char* value = console_arg(args, 1);
    char text[64];
    int64_t number = 0;

    if (!value[0])
    {
        snprintf(text, sizeof(text), "the console is for player %d", console_player() + 1);
    }
    else if (!parse_int(value, 1, LOCAL_PLAYERS, &number))
    {
        snprintf(text, sizeof(text), "player takes a number from 1 to %d", LOCAL_PLAYERS);
    }
    else
    {
        console_set_player((int)number - 1);
        snprintf(text, sizeof(text), "the console is for player %d now", (int)number);
    }

    log_info("system", "%s", text);
}

static void clear_command(const console_args_t&)
{
    overlay_clear();
    edit_history_clear();
    log_ring_clear();
}

void system_commands_register()
{
    console_command("clear", clear_command);
    console_command("quit", exit_command);
    console_command("vid_restart", vid_restart_command);
    console_command("player", player_command);
    console_command_value(UPDATE_SETTING, auto_update_command, auto_update_value, "1");

    if (g_game != game::T7)
        console_command_value("launch_mp", launch_mp_command, launch_mp_value, "0");

    dumpfile_command_register();
    log_commands_register();
}
