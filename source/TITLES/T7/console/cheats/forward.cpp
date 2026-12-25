#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
using add_reliable_t = uint64_t (*)(int32_t, const char*, double, uint64_t, uint64_t, int32_t, int32_t);

static constexpr char FORWARD_COMMAND[] = "codx_cheat";
static constexpr const char* FORWARDED_CHEATS[] = { "god", "demigod", "notarget", "noclip", "ufo", "kill" };
static constexpr size_t FORWARD_LINE = 256;
static constexpr const char* CHAT_COMMANDS[] = { "say", "say_team", "chat" };
static constexpr char MENU_RESPONSE[] = "mr";

volatile bool g_muted[MUTE_SLOTS] = {};

static void* ClientCommand_s = nullptr;

static bool forwarded_verb(const char* verb)
{
    for (const char* const known : FORWARDED_CHEATS)
        if (verb && !strcasecmp(verb, known))
            return true;

    return false;
}

bool cheat_forwarded(const console_args_t& args)
{
    if (server_running() || !t7_join_in_match() || !forwarded_verb(args.argv[0]))
        return false;

    char line[FORWARD_LINE];
    size_t used = (size_t)snprintf(line, sizeof(line), "%s", FORWARD_COMMAND);

    for (int i = 0; i < args.argc && used < sizeof(line); ++i)
        used += (size_t)snprintf(line + used, sizeof(line) - used, " %s", args.argv[i]);

    if (used >= sizeof(line))
        return true;

    const int local = command_player();

    ((add_reliable_t)game_offset(t7_addr::client::CL_AddReliableCommand))(local, line, 0.0, 0, 0, 0, 0);
    log_info(args.argv[0], "Sent to the host.");
    return true;
}

static bool cheat_remote(int client)
{
    const char* const verb = t7_server_arg(1);

    if (client < 0 || client >= CLIENT_SLOTS || !forwarded_verb(verb))
        return true;

    char line[FORWARD_LINE];
    size_t used = 0;

    line[0] = 0;

    for (int i = 1; const char* const word = t7_server_arg(i); ++i)
    {
        const int wrote = snprintf(line + used, sizeof(line) - used, "%s%s", used ? " " : "", word);

        if (wrote < 0 || (size_t)wrote >= sizeof(line) - used)
            break;

        used += (size_t)wrote;
    }

    const int previous = g_command_player;

    g_command_player = client;
    log_info("cheats", "Player %d runs %s", client + 1, line);
    t7_commands_run(line);
    g_command_player = previous;
    return true;
}

static uint64_t ClientCommand_d(HOOK_ARGS)
{
    const int client = (int)(int32_t)a1;
    const char* const command = t7_server_arg(0);

    if (command && client >= 0 && client < MUTE_SLOTS && g_muted[client])
        for (const char* const chat : CHAT_COMMANDS)
            if (!strcasecmp(command, chat))
                return 0;

    if (command && !strcasecmp(command, MENU_RESPONSE) && t7_bgb_remote(client, t7_server_arg(3)))
        return 0;

    if (command && !strcasecmp(command, FORWARD_COMMAND) && cheat_remote(client))
        return 0;

    return ((hook_passthrough_t)ClientCommand_s)(HOOK_FORWARD);
}

bool forward_install()
{
    return HOOK(ClientCommand, game_offset(t7_addr::server::ClientCommand));
}
}
