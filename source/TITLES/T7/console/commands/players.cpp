#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using namespace t7_cmd;

static constexpr int BOTS_ALL = 18;
static constexpr size_t CLIENT_NAME = 0x55A0;
static constexpr size_t CLIENT_NAME_MAX = 32;
static constexpr size_t TELL_MAX = 256;

static void mute_command(const console_args_t& args)
{
    const bool mute = !strcasecmp(args.argv[0], "muteclient");

    const char* const value = console_arg(args, 1);
    char* end = nullptr;
    const long client = strtol(value, &end, 10);

    if (!value[0] || (end && *end) || client < 0 || client >= MUTE_SLOTS)
    {
        log_info(args.argv[0], "usage: %s <num>, 0 to %d, see status", args.argv[0], MUTE_SLOTS - 1);
        return;
    }

    g_muted[client] = mute;
    log_info(args.argv[0], "Client %ld is %s.", client, mute ? "muted" : "unmuted");
}

static void bot_command(const console_args_t& args)
{
    if (!hosting("spawnBot"))
        return;

    const char* const value = console_arg(args, 1);
    const int count = !value[0] ? 1 : !strcasecmp(value, "all") ? BOTS_ALL : atoi(value);

    if (count <= 0)
    {
        log_info("spawnBot", "usage: spawnBot [count|all]");
        return;
    }

    g_bots_wanted = count;
}

static void remove_bot_command(const console_args_t& args)
{
    if (!hosting("removeBot"))
        return;

    const char* const value = console_arg(args, 1);
    const int count = !value[0] ? 1 : !strcasecmp(value, "all") ? CLIENT_SLOTS : atoi(value);

    if (count <= 0)
    {
        log_info("removeBot", "usage: removeBot [count|all]");
        return;
    }

    g_bots_unwanted = count;
}

static uintptr_t client_of(int slot)
{
    const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);

    if (!clients || slot < 0 || slot >= MUTE_SLOTS || !entity_client(slot))
        return 0;

    const uintptr_t client = clients + SERVER_CLIENT_SIZE * (uintptr_t)slot;

    return *(const int32_t*)client ? client : 0;
}

static void status_command(const console_args_t&)
{
    if (!hosting("status"))
        return;

    int players = 0;

    log_info("status", "map: %s", t7_dvar_text("mapname"));
    log_info("status", "num  type  name");

    for (int slot = 0; slot < MUTE_SLOTS; ++slot)
    {
        const uintptr_t client = client_of(slot);

        if (!client)
            continue;

        const bool bot = *(const uint64_t*)(player_entity(slot) + ENTITY_BOT_POINTER) != 0;

        log_info("status", "%3d  %-5s %.*s", slot, bot ? "bot" : "human", (int)CLIENT_NAME_MAX, (const char*)(client + CLIENT_NAME));
        ++players;
    }

    log_info("status", "%d player(s)", players);
}

static void tell_command(const console_args_t& args)
{
    if (!hosting("tell"))
        return;

    char message[TELL_MAX];
    const int slot = atoi(console_arg(args, 1));

    if (args.argc < 3 || !console_join(args, 2, message, sizeof(message)))
    {
        log_error("tell", "usage: tell <num> <message>");
        return;
    }

    if (!client_of(slot))
    {
        log_error("tell", "no player in slot %d", slot);
        return;
    }

    log_info("tell", "console -> %d:", slot);
    game_message(slot, "tell", message);
}

struct player_command_t
{
    const char*       name;
    console_handler_t handler;
};

static constexpr player_command_t PLAYER_COMMANDS[] = {
    { "muteclient", mute_command },
    { "unmuteclient", mute_command },
    { "spawnBot", bot_command },
    { "removeBot", remove_bot_command },
    { "status", status_command },
    { "tell", tell_command },
};

void t7_players_commands_register()
{
    for (const player_command_t& command : PLAYER_COMMANDS)
    {
        t7_command(command.name, command.handler);
        t7_command_game(command.name);
    }
}
