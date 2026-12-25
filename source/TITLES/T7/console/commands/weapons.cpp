#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using namespace t7_cmd;

static void queue_weapon_command(bool give, const console_args_t& args)
{
    const char* const name = console_arg(args, 1);
    int entity = 0;
    uintptr_t client = 0;

    if (!cheats_ok(give ? "give" : "take", &entity, &client))
        return;

    if (give && !name[0])
    {
        log_info("give", "usage: give <weapon|item|ammo|allammo|health|all> [amount]");
        return;
    }

    if (g_pending_ready[entity])
        return;

    g_pending[entity].give = give;
    str_copy(g_pending[entity].name, sizeof(g_pending[entity].name), name);
    g_pending[entity].amount = atoi(console_arg(args, 2));
    __sync_synchronize();
    g_pending_ready[entity] = true;
}

static void give_command(const console_args_t& args)
{
    queue_weapon_command(true, args);
}

static void take_command(const console_args_t& args)
{
    queue_weapon_command(false, args);
}

static void drop_command(const console_args_t& args)
{
    int entity = 0;
    uintptr_t client = 0;

    if (cheats_ok("drop", &entity, &client))
        g_drop_ready[entity] = !strcasecmp(console_arg(args, 1), "all") ? DROP_ALL : DROP_ONE;
}

void t7_weapons_commands_register()
{
    t7_command("give", give_command);
    t7_command("take", take_command);
    t7_command("drop", drop_command);
    t7_command_game("give");
    t7_command_game("take");
    t7_command_game("drop");
}
