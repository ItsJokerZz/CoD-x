#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using namespace t7_cmd;

static constexpr char SUSTAIN_NAME[] = "player_sustainAmmo";

static bool toggle_value(const console_args_t& args, const char* tag, bool* on)
{
    const char* const value = console_arg(args, 1);

    if (!value[0])
        return true;

    if (!strcasecmp(value, "on") || !strcasecmp(value, "true") || !strcmp(value, "1"))
    {
        *on = true;
        return true;
    }

    if (!strcasecmp(value, "off") || !strcasecmp(value, "false") || !strcmp(value, "0"))
    {
        *on = false;
        return true;
    }

    log_info(tag, "usage: %s [on|off]", tag);
    return false;
}

static void god_command(const console_args_t& args)
{
    if (cheat_forwarded(args))
        return;

    int entity = 0;
    uintptr_t client = 0;

    if (!cheats_ok("god", &entity, &client))
        return;

    uint32_t* const flags = (uint32_t*)(client + CLIENT_OTHER_FLAGS);
    bool on = !(*flags & OTHER_FLAG_GOD);

    if (!toggle_value(args, "god", &on))
        return;

    *flags = on ? *flags | OTHER_FLAG_GOD : *flags & ~OTHER_FLAG_GOD;
    g_move_god[entity] = false;
    g_god_before[entity] = on;
    game_message(entity, "god", *flags & OTHER_FLAG_GOD ? "godmode ON" : "godmode OFF");
}

static void demigod_command(const console_args_t& args)
{
    if (cheat_forwarded(args))
        return;

    int entity = 0;
    uintptr_t client = 0;

    if (!cheats_ok("demigod", &entity, &client))
        return;

    bool on = !g_demigod[entity];

    if (!toggle_value(args, "demigod", &on))
        return;

    g_demigod[entity] = on;
    game_message(entity, "demigod", on ? "demigod mode ON" : "demigod mode OFF");
}

static void notarget_command(const console_args_t& args)
{
    if (cheat_forwarded(args))
        return;

    int entity = 0;
    uintptr_t client = 0;

    if (!cheats_ok("notarget", &entity, &client))
        return;

    bool on = !g_notarget[entity];

    if (!toggle_value(args, "notarget", &on))
        return;

    g_notarget[entity] = on;
    g_notarget_clear[entity] = !on;
    game_message(entity, "notarget", on ? "notarget ON" : "notarget OFF");
}

static void kill_command(const console_args_t& args)
{
    if (cheat_forwarded(args))
        return;

    if (!hosting("kill"))
        return;

    const int entity = command_player();

    if (entity < 0 || entity >= CLIENT_SLOTS || !entity_client(entity) || *health_of(entity) <= 0)
    {
        log_warning("kill", "Player %d is not alive in the match.", entity + 1);
        return;
    }

    g_kill_pending[entity] = true;
}

static void move_command(const console_args_t& args)
{
    const bool noclip = !strcasecmp(args.argv[0], "noclip");

    if (cheat_forwarded(args))
        return;

    int entity = 0;
    uintptr_t client = 0;

    if (!cheats_ok(args.argv[0], &entity, &client))
        return;

    const move_mode_t mode = noclip ? MOVE_NOCLIP : MOVE_UFO;
    bool on = g_move[entity] != mode;

    if (!toggle_value(args, args.argv[0], &on))
        return;

    g_move[entity] = on ? mode : MOVE_NORMAL;

    uint32_t* const flags = (uint32_t*)(client + CLIENT_OTHER_FLAGS);

    if (on)
    {
        g_god_before[entity] = (*flags & OTHER_FLAG_GOD) != 0;

        if (!g_god_before[entity])
        {
            *flags |= OTHER_FLAG_GOD;
            g_move_god[entity] = true;
        }
    }
    else
    {
        if (g_god_before[entity])
            *flags |= OTHER_FLAG_GOD;
        else if (g_move_god[entity])
            *flags &= ~OTHER_FLAG_GOD;

        g_move_god[entity] = false;
    }

    game_message(entity, args.argv[0], noclip ? (g_move[entity] == mode ? "noclip ON" : "noclip OFF") : (g_move[entity] == mode ? "ufo ON" : "ufo OFF"));
}

static bool cheats_command(const console_args_t& args, const char*)
{
    const char* const value = console_arg(args, console_set_target(args) + 1);
    bool on = false;

    if (!value[0])
        log_info("cheats", "%s is \"%d\" default: \"0\"", CHEATS_NAME, cheats_on() ? 1 : 0);
    else if (!parse_bool(value, &on))
        log_info("cheats", "usage: %s <0|1>", CHEATS_NAME);
    else
        set_cheats(on);

    return true;
}

static bool sustain_command(const console_args_t& args, const char*)
{
    const char* const value = console_arg(args, console_set_target(args) + 1);
    bool on = false;

    if (!value[0])
    {
        log_info("cheats", "%s is \"%d\" default: \"0\"", SUSTAIN_NAME, g_sustain ? 1 : 0);
        return true;
    }

    if (!parse_bool(value, &on))
    {
        log_info("cheats", "usage: %s <0|1>", SUSTAIN_NAME);
        return true;
    }

    if (on && !cheats_on())
    {
        log_error("dvar", "%s is cheat protected", SUSTAIN_NAME);
        return true;
    }

    g_sustain = on;
    log_info("cheats", "%s is %d", SUSTAIN_NAME, on ? 1 : 0);
    return true;
}

struct cheat_t
{
    const char*       name;
    console_handler_t handler;
};

static constexpr cheat_t CHEATS[] = {
    { "god", god_command },
    { "demigod", demigod_command },
    { "notarget", notarget_command },
    { "noclip", move_command },
    { "ufo", move_command },
    { "kill", kill_command },
};

void t7_cheats_commands_register()
{
    for (const cheat_t& cheat : CHEATS)
    {
        t7_command(cheat.name, cheat.handler);
        t7_command_game(cheat.name);
    }

    t7_command_dvar(CHEATS_NAME, cheats_command);
    t7_command_dvar(SUSTAIN_NAME, sustain_command);
    t7_command_game(CHEATS_NAME);
    t7_command_game(SUSTAIN_NAME);
}
