#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/console/cheats.hpp"

static constexpr int QUEUE_SLOTS = 16;
static constexpr size_t SERVER_LINE = 512;
static constexpr size_t CLIENT_NAME_MAX = 32;
static constexpr char CHAT_PREFIX = 'T';
static constexpr char DEFAULT_SAY_NAME[] = "console";
static constexpr char TEAM_CHAT_TAG[] = "^5[Team] ^7";
static constexpr int HOST_SLOT = 0;
static constexpr char DEFAULT_KICK_REASON[] = "EXE_PLAYERKICKED";
static constexpr int BOTS_MAX = 17;
static constexpr int BOT_TEAM_MAX = 9;
static constexpr int BOT_TEAMS = 2;
static constexpr char CHEATS_DVAR[] = "sv_cheats";
static constexpr uint32_t DVAR_FLAG_WRITE = 0x800;
static constexpr uint32_t DVAR_FLAG_READ = 0x2000;
static constexpr int SOURCE_INTERNAL = 0;

using register_bool_t = uintptr_t (*)(const char* name, bool value, uint32_t flags);
using set_variant_t = uint64_t (*)(uintptr_t dvar, uint64_t value, int source, double high);
using reset_t = void (*)(uintptr_t dvar, int source);
using set_bool_t = void (*)(uintptr_t dvar, bool value, int source);
using register_string_t = uintptr_t (*)(const char* name, const char* value, uint32_t flags);
using kick_t = void (*)(int client, const char* reason);
using send_command_t = void (*)(int client, int type, const char* text);
using bot_limit_get_t = int (*)(int team);
using bot_limit_set_t = void (*)(int team, int limit);
using bot_connect_set_t = void (*)(uint32_t type);

static uintptr_t g_base = 0;
static char g_queue[QUEUE_SLOTS][SERVER_LINE] = {};
static volatile int g_head = 0;
static volatile int g_tail = 0;
static bool g_registered = false;
static char g_pending_map[64] = {};
static int g_rotation_index = 0;
static uintptr_t g_cheats = 0;
static volatile bool g_ready = false;
static void* Dvar_SetVariant_s = nullptr;
static char g_rotation_seen[SERVER_LINE] = {};

static bool hosting()
{
    if (!g_base || !g_iw->sv_running)
        return false;

    const uintptr_t dvar = *(const uintptr_t*)(g_base + g_iw->sv_running);

    if (!dvar || !*(const uint8_t*)(dvar + IW_DVAR_CURRENT))
        return false;

    return !g_iw->hosting_match || g_iw->hosting_match();
}

static bool in_match()
{
    return g_iw->in_match();
}

static int client_count()
{
    const int count = *(const int*)(g_base + g_iw->svs_clientCount);
    return hosting() && count > 0 && count <= 18 ? count : 0;
}

static void send_command(int client, int type, const char* text)
{
    if (g_iw->send_server_command)
        g_iw->send_server_command(client, type, text);
    else
        ((send_command_t)(g_base + g_iw->SV_GameSendServerCommand))(client, type, text);
}

static uintptr_t client_at(int slot)
{
    if (slot < 0 || slot >= client_count())
        return 0;

    const uintptr_t clients = *(const uintptr_t*)(g_base + g_iw->svs_clients);
    return clients ? clients + g_iw->client_stride * (size_t)slot : 0;
}

static bool client_active(uintptr_t client)
{
    return client && *(const int*)client != 0;
}

static void client_name(uintptr_t client, char* out, size_t size)
{
    const char* const name = (const char*)(client + g_iw->client_name);
    size_t used = 0;

    for (size_t i = 0; i < CLIENT_NAME_MAX && name[i] && used + 1 < size; ++i)
        out[used++] = name[i];

    out[used] = 0;
}

static void clean_name(const char* text, char* out, size_t size)
{
    size_t used = 0;

    for (const char* at = text; *at && used + 1 < size; ++at)
    {
        if (*at == '^' && at[1])
        {
            ++at;
            continue;
        }

        out[used++] = *at;
    }

    out[used] = 0;
}

static void dvar_value(const char* name, char* out, size_t size)
{
    out[0] = 0;
    iw_dvar_text(iw_dvar_find(name), IW_DVAR_CURRENT, out, size);
}

static void add_text(const char* text)
{
    iw_cbuf_add(text);
}

static void drop_quotes(char* text)
{
    for (char* at = text; *at; ++at)
        if (*at == '"')
            *at = '\'';
}

static bool need_host(const char* command)
{
    if (hosting())
        return true;

    log_info(command, "Server is not running");
    return false;
}

void iw_server_status(const console_args_t&)
{
    if (!need_host("status"))
        return;

    char map[64];
    dvar_value("mapname", map, sizeof(map));
    log_info("status", "map: %s", map);
    log_info("status", "num  type  name");

    int shown = 0;

    for (int slot = 0; slot < client_count(); ++slot)
    {
        const uintptr_t client = client_at(slot);

        if (!client_active(client))
            continue;

        char name[CLIENT_NAME_MAX + 1];
        client_name(client, name, sizeof(name));
        log_info("status", "%3d  %-5s %s", slot, *(const int*)(client + g_iw->client_bot) ? "bot" : "human", name);
        ++shown;
    }

    log_info("status", "%d player(s)", shown);
}

static void kick_slot(int slot, const char* reason)
{
    ((kick_t)(g_base + g_iw->SV_KickClientNum))(slot, reason);
}

void iw_server_clientkick(const console_args_t& args)
{
    if (!need_host("clientkick"))
        return;

    if (args.argc < 2)
    {
        log_info("clientkick", "usage: clientkick <num>, <reason>(optional)");
        return;
    }

    char reason[SERVER_LINE];
    const int slot = atoi(console_arg(args, 1));

    if (!client_active(client_at(slot)))
    {
        log_info("clientkick", "no player in slot %d", slot);
        return;
    }

    if (args.argc < 3 || !console_join(args, 2, reason, sizeof(reason)))
        str_copy(reason, sizeof(reason), DEFAULT_KICK_REASON);

    kick_slot(slot, reason);
    log_info("clientkick", "kicked slot %d", slot);
}

void iw_server_kick(const console_args_t& args)
{
    if (!need_host("kick"))
        return;

    if (args.argc < 2)
    {
        log_info("kick", "usage: kick <name>, <reason>(optional)");
        return;
    }

    char reason[SERVER_LINE];
    const char* const wanted = console_arg(args, 1);
    const bool all = str_equals_nocase(wanted, "all");
    int kicked = 0;

    if (args.argc < 3 || !console_join(args, 2, reason, sizeof(reason)))
        str_copy(reason, sizeof(reason), DEFAULT_KICK_REASON);

    for (int slot = 0; slot < client_count(); ++slot)
    {
        const uintptr_t client = client_at(slot);

        if (!client_active(client) || (all && slot == 0))
            continue;

        char name[CLIENT_NAME_MAX + 1];
        char clean[CLIENT_NAME_MAX + 1];
        client_name(client, name, sizeof(name));
        clean_name(name, clean, sizeof(clean));

        if (all || str_equals_nocase(clean, wanted))
        {
            kick_slot(slot, reason);
            ++kicked;
        }
    }

    if (kicked)
        log_info("kick", "kicked %d player(s)", kicked);
    else
        log_info("kick", "no player named %s", wanted);
}

static void chat(const console_args_t& args, int slot, int first)
{
    char message[SERVER_LINE];
    char name[64];
    char text[SERVER_LINE + 96];

    if (!console_join(args, first, message, sizeof(message)) || !message[0])
        return;

    drop_quotes(message);
    dvar_value("sv_sayName", name, sizeof(name));

    snprintf(text, sizeof(text), "%c \"%s: %s\"", CHAT_PREFIX, name[0] ? name : DEFAULT_SAY_NAME, message);

    send_command(slot, 0, text);
    log_info(console_arg(args, 0), "%s", text + 3);
}

static void forward_chat(const console_args_t& args)
{
    const char* const command = console_arg(args, 0);

    if (!in_match())
    {
        log_info(command, "you are not in a match");
        return;
    }

    char message[SERVER_LINE];

    if (args.argc < 2 || !console_join(args, 1, message, sizeof(message)) || !message[0])
    {
        log_info(command, "usage: %s <message>", command);
        return;
    }

    drop_quotes(message);

    for (char* p = message; *p; ++p)
    {
        if (*p == '"')
            *p = '\'';
        else if ((uint8_t)*p < 0x20)
            *p = ' ';
    }

    char line[SERVER_LINE + 32];
    snprintf(line, sizeof(line), "%s \"%s\"\n", str_equals_nocase(command, "say_team") ? "say_team" : "say", message);
    add_text(line);
}

static void player_chat(int slot, bool team, char* message)
{
    char name[64];
    char text[SERVER_LINE + 96];

    for (char* p = message; *p; ++p)
    {
        if (*p == '"')
            *p = '\'';
        else if ((uint8_t)*p < 0x20)
            *p = ' ';
    }

    const uintptr_t client = client_at(slot);

    name[0] = 0;

    if (client_active(client))
        client_name(client, name, sizeof(name));

    snprintf(text, sizeof(text), "%c \"%s%s^7: %s\"", CHAT_PREFIX, team ? TEAM_CHAT_TAG : "", name[0] ? name : DEFAULT_SAY_NAME, message);
    send_command(-1, 0, text);
}

static const char* client_command_arg(int index)
{
    return iw_command_arg(g_base + g_iw->sv_cmd_args, index);
}

static void* ClientCommand_s = nullptr;

static size_t join_client_command(int first, char* out, size_t size)
{
    size_t used = 0;

    out[0] = 0;

    for (int i = first; const char* const word = client_command_arg(i); ++i)
    {
        const int written = snprintf(out + used, size - used, "%s%s", used ? " " : "", word);

        if (written < 0 || (size_t)written >= size - used)
            break;

        used += (size_t)written;
    }

    return used;
}

static void ClientCommand_d(int slot)
{
    const char* const command = client_command_arg(0);

    if (command && (str_equals_nocase(command, "say") || str_equals_nocase(command, "say_team")))
    {
        char message[SERVER_LINE];

        if (iw_player_muted(slot))
            return;

        join_client_command(1, message, sizeof(message));
        drop_quotes(message);

        if (message[0])
            player_chat(slot, str_equals_nocase(command, "say_team"), message);

        return;
    }

    char line[SERVER_LINE];

    if (command && join_client_command(0, line, sizeof(line)) && iw_cheats_from_player(slot, line))
        return;

    ((void (*)(int))ClientCommand_s)(slot);
}

static bool host_chat(const console_args_t& args)
{
    if (!hosting() || !in_match())
        return false;

    char message[SERVER_LINE];

    if (args.argc < 2 || !console_join(args, 1, message, sizeof(message)) || !message[0])
    {
        log_info(console_arg(args, 0), "usage: %s <message>", console_arg(args, 0));
        return true;
    }

    drop_quotes(message);

    if (iw_console_player())
    {
        char line[SERVER_LINE + 16];

        snprintf(line, sizeof(line), "%s \"%s\"", console_arg(args, 0), message);
        iw_server_forward_second(line);
        return true;
    }

    player_chat(HOST_SLOT, str_equals_nocase(console_arg(args, 0), "say_team"), message);

    return true;
}

void iw_server_say_team(const console_args_t& args)
{
    if (!host_chat(args))
        forward_chat(args);
}

void iw_server_say(const console_args_t& args)
{
    if (host_chat(args))
        return;

    if (!hosting() || in_match())
    {
        forward_chat(args);
        return;
    }

    if (args.argc < 2)
    {
        log_info(console_arg(args, 0), "usage: %s <message>", console_arg(args, 0));
        return;
    }

    chat(args, -1, 1);
}

void iw_server_tell(const console_args_t& args)
{
    if (!need_host(console_arg(args, 0)))
        return;

    const int slot = args.argc >= 3 ? atoi(console_arg(args, 1)) : -1;

    if (!client_active(client_at(slot)))
    {
        log_info(console_arg(args, 0), "usage: %s <num> <message>", console_arg(args, 0));
        return;
    }

    chat(args, slot, 2);
}

static void start_map(const char* map, bool cheats)
{
    if (g_iw->map_from_lobby && !hosting() && !iw_dvar_on("xblive_privatematch", false))
    {
        log_info("map", "open a private match lobby first");
        return;
    }

    if (g_cheats && g_iw->Dvar_SetBoolFromSource)
        ((set_bool_t)(g_base + g_iw->Dvar_SetBoolFromSource))(g_cheats, cheats, SOURCE_INTERNAL);
    else if (g_cheats && g_iw->set_dvar_string)
        g_iw->set_dvar_string(CHEATS_DVAR, cheats ? "1" : "0");

    char current[64];
    dvar_value("mapname", current, sizeof(current));

    if (hosting() && str_equals_nocase(current, map))
    {
        g_iw->map_restart(true);
        output_map_restarting(map);
        return;
    }

    output_map_starting(map);

    if (g_iw->map_from_lobby && !hosting())
    {
        char line[128];
        snprintf(line, sizeof(line), "set ui_mapname %s\nxupdatepartystate\nxpartygo\n", map);
        add_text(line);
        return;
    }

    if (!g_iw->map_from_lobby)
        add_text("onlinegame 1\nxblive_privatematch 1\n");

    str_copy(g_pending_map, sizeof(g_pending_map), map);
}

void iw_server_map(const console_args_t& args)
{
    char name[64];

    if (args.argc != 2)
    {
        log_info(console_arg(args, 0), "usage: %s <mapname>", console_arg(args, 0));
        return;
    }

    str_copy(name, sizeof(name), console_arg(args, 1));

    for (char* at = name; *at; ++at)
        *at = (char)tolower((unsigned char)*at);

    start_map(name, str_equals_nocase(console_arg(args, 0), "devmap"));
}

void iw_server_map_restart(const console_args_t& args)
{
    if (!need_host(console_arg(args, 0)))
        return;

    char map[64];

    dvar_value("mapname", map, sizeof(map));
    output_map_restarting(map);
    g_iw->map_restart(!str_equals_nocase(console_arg(args, 0), "fast_restart"));
}

void iw_server_map_rotate(const console_args_t&)
{
    if (!need_host("map_rotate"))
        return;

    char current[SERVER_LINE];
    char rotation[SERVER_LINE];
    char random[8];

    dvar_value("sv_mapRotationCurrent", current, sizeof(current));
    dvar_value("sv_mapRotation", rotation, sizeof(rotation));
    dvar_value("sv_randomMapRotation", random, sizeof(random));

    const char* const data = current[0] ? current : rotation;
    console_args_t words;

    if (!data[0] || !console_tokenize(data, &words) || words.argc < 2 || words.argc % 2)
    {
        log_info("map_rotate", "set sv_mapRotation to pairs like: gametype war %s", g_iw->example_rotation);
        return;
    }

    log_info("map_rotate", "Rotating map...");

    if (current[0] || strcmp(g_rotation_seen, data))
    {
        g_rotation_index = 0;
        str_copy(g_rotation_seen, sizeof(g_rotation_seen), data);
    }

    if (current[0])
        add_text("set sv_mapRotationCurrent \"\"\n");

    const int pairs = words.argc / 2;

    if (!strcmp(random, "1"))
        g_rotation_index = rand() % pairs;

    for (int visited = 0; visited < pairs; ++visited)
    {
        const int pair = g_rotation_index++ % pairs;
        const char* const key = console_arg(words, pair * 2);
        const char* const value = console_arg(words, pair * 2 + 1);

        if (str_equals_nocase(key, "map"))
        {
            start_map(value, false);
            return;
        }

        if (str_equals_nocase(key, "gametype"))
        {
            char line[128];
            snprintf(line, sizeof(line), "set g_gametype %s\n", value);
            add_text(line);
        }
    }

    log_info("map_rotate", "the rotation has no map entry");
}

static int bot_limit(int team)
{
    if (g_iw->bot_limit_get)
        return g_iw->bot_limit_get(team);

    return ((bot_limit_get_t)(g_base + g_iw->BotSettings_GetTeamLimit))(team);
}

static void set_bot_limit(int team, int limit)
{
    if (g_iw->bot_limit_set)
        g_iw->bot_limit_set(team, limit);
    else
        ((bot_limit_set_t)(g_base + g_iw->BotSettings_SetTeamLimit))(team, limit);
}

void iw_server_spawn_bot(const console_args_t& args)
{
    if (!need_host("spawnBot"))
        return;

    int wanted = args.argc >= 2 ? atoi(console_arg(args, 1)) : 1;

    if (wanted < 1)
        wanted = 1;

    int limits[BOT_TEAMS] = { bot_limit(0), bot_limit(1) };
    int added = 0;

    if (g_iw->bots_clamp_connected)
    {
        int connected = 0;

        for (int slot = 0; slot < client_count(); ++slot)
        {
            const uintptr_t client = client_at(slot);

            if (client_active(client) && *(const int*)(client + g_iw->client_bot))
                ++connected;
        }

        if (limits[0] + limits[1] > connected)
        {
            limits[0] = (connected + 1) / 2;
            limits[1] = connected / 2;
        }
    }

    for (int i = 0; i < wanted && limits[0] + limits[1] < BOTS_MAX; ++i)
    {
        const int team = limits[0] <= limits[1] ? 0 : 1;

        if (limits[team] >= BOT_TEAM_MAX)
            break;

        ++limits[team];
        ++added;
    }

    for (int team = 0; team < BOT_TEAMS; ++team)
        set_bot_limit(team, limits[team]);

    if (g_iw->bot_connect_set)
        g_iw->bot_connect_set(limits[0] + limits[1] > 0 ? 1 : 0);
    else if (g_iw->BotSettings_SetConnectType)
        ((bot_connect_set_t)(g_base + g_iw->BotSettings_SetConnectType))(limits[0] + limits[1] > 0 ? 1 : 0);

    log_info("spawnBot", "added %d bot(s)", added);
}

void iw_server_remove_bot(const console_args_t& args)
{
    if (!need_host("removeBot"))
        return;

    const char* const value = console_arg(args, 1);
    const int wanted = !value[0] ? 1 : str_equals_nocase(value, "all") ? BOTS_MAX : atoi(value);

    if (wanted < 1)
    {
        log_info("removeBot", "usage: removeBot [count|all]");
        return;
    }

    int limits[BOT_TEAMS] = { bot_limit(0), bot_limit(1) };

    for (int i = 0; i < wanted && limits[0] + limits[1] > 0; ++i)
        --limits[limits[0] >= limits[1] ? 0 : 1];

    for (int team = 0; team < BOT_TEAMS; ++team)
        set_bot_limit(team, limits[team]);

    int removed = 0;

    for (int slot = client_count() - 1; slot >= 0 && removed < wanted; --slot)
    {
        const uintptr_t client = client_at(slot);

        if (!client_active(client) || !*(const int*)(client + g_iw->client_bot))
            continue;

        kick_slot(slot, DEFAULT_KICK_REASON);
        ++removed;
    }

    log_info("removeBot", "removed %d bot(s)", removed);
}

void iw_server_queue(const console_args_t& args)
{
    const int next = (g_head + 1) % QUEUE_SLOTS;

    if (next == g_tail || !console_join(args, 0, g_queue[g_head], SERVER_LINE))
    {
        log_warning(console_arg(args, 0), "too many server commands waiting");
        return;
    }

    __sync_synchronize();
    g_head = next;
}

static server_runner_t g_runner = nullptr;

void iw_server_set_runner(server_runner_t runner)
{
    g_runner = runner;
}

static void run(const char* line)
{
    const console_reply_t reply;
    console_args_t args;

    if (g_runner && console_tokenize(line, &args) && args.argc >= 1)
        g_runner(args);
}

static bool cheats_on()
{
    return g_cheats && *(const uint8_t*)(g_cheats + IW_DVAR_CURRENT);
}

bool iw_server_cheats()
{
    return cheats_on();
}

bool iw_server_match()
{
    return hosting() && in_match();
}

bool iw_server_player(int slot)
{
    return client_active(client_at(slot));
}

bool iw_server_forward(const char* line)
{
    if (hosting() || !in_match())
        return false;

    char text[SERVER_LINE];

    snprintf(text, sizeof(text), "%s\n", line);
    add_text(text);
    return true;
}

void iw_server_forward_second(const char* line)
{
    char text[SERVER_LINE + 32];

    if (snprintf(text, sizeof(text), "cmd %s\n", line) < (int)sizeof(text))
        iw_cbuf_add_for(1, text);
}

void iw_server_send(int slot, const char* text)
{
    send_command(slot, 0, text);
}

static void unmute_gone()
{
    for (int slot = 0; slot < IW_PLAYERS; ++slot)
        if (iw_player_muted(slot) && !iw_server_player(slot))
            iw_player_mute(slot, false);
}

static void reset_cheat_dvar(const char* name, void*)
{
    const uintptr_t dvar = iw_dvar_find(name);

    if (dvar && g_iw->Dvar_Reset && (*(const uint32_t*)(dvar + iw_dvar_flags_at()) & DVAR_FLAG_CHEAT))
        ((reset_t)(g_base + g_iw->Dvar_Reset))(dvar, SOURCE_INTERNAL);
}

static uint64_t Dvar_SetVariant_d(uintptr_t dvar, uint64_t value, int source, double high)
{
    if (dvar && dvar == g_cheats && cheats_on() && !(uint8_t)value)
    {
        const uint64_t result = ((set_variant_t)Dvar_SetVariant_s)(dvar, value, source, high);
        iw_dvar_each(reset_cheat_dvar, nullptr);
        return result;
    }

    return ((set_variant_t)Dvar_SetVariant_s)(dvar, value, source, high);
}

bool iw_cheat_refused(const char* line)
{
    console_args_t args;

    if (!line || !console_tokenize(line, &args) || args.argc < 2)
        return false;

    const char* name = console_arg(args, 0);

    if (str_equals_nocase(name, "set") || str_equals_nocase(name, "seta") || str_equals_nocase(name, "sets") || str_equals_nocase(name, "toggle") || str_equals_nocase(name, "togglep"))
        name = console_arg(args, 1);

    const uintptr_t dvar = iw_dvar_find(name);

    if (!dvar)
        return false;

    const uint32_t flags = *(const uint32_t*)(dvar + iw_dvar_flags_at());
    const char* const known = iw_dvar_name(dvar);
    const char* const real = known ? known : name;
    const char* reason = nullptr;

    if (flags & DVAR_FLAG_WRITE)
        reason = "is write protected";
    else if (flags & DVAR_FLAG_READ)
        reason = "is read only";
    else if ((flags & DVAR_FLAG_REPLICATED) && iw_dvar_on("cl_ingame", false) && !hosting())
        reason = "can only be changed by the server";
    else if ((flags & DVAR_FLAG_CHEAT) && g_cheats && !cheats_on())
        reason = "is cheat protected";

    if (!reason)
        return false;

    const console_reply_t reply;

    log_info("dvar", "%s %s", real, reason);
    return true;
}

bool iw_server_ready()
{
    return g_ready;
}

static void register_dvars()
{
    const register_string_t reg = g_iw->register_string ? g_iw->register_string : (register_string_t)(g_base + g_iw->Dvar_RegisterString);
    static const char* const DVARS[][2] = {
        { "sv_sayName", DEFAULT_SAY_NAME },
        { "sv_mapRotation", "" },
        { "sv_mapRotationCurrent", "" },
        { "sv_randomMapRotation", "0" },
    };

    for (const auto& dvar : DVARS)
        if (!iw_dvar_find(dvar[0]))
            reg(dvar[0], dvar[1], 0);

    g_cheats = iw_dvar_find(CHEATS_DVAR);

    if (!g_cheats)
        g_cheats = g_iw->register_bool ? g_iw->register_bool(CHEATS_DVAR, false, DVAR_FLAG_REPLICATED) : ((register_bool_t)(g_base + g_iw->Dvar_RegisterBool))(CHEATS_DVAR, false, DVAR_FLAG_REPLICATED);

    iw_cheats_register_dvars();

    __sync_synchronize();
    g_ready = true;
}

static int g_cheats_seen = -1;

static void save_cheats()
{
    if (!g_cheats || !iw_console_ready())
        return;

    const int now = cheats_on() ? 1 : 0;

    if (now == g_cheats_seen)
        return;

    const bool first = g_cheats_seen < 0;
    g_cheats_seen = now;

    if (first)
        return;

    char path[256];
    char line[32];
    snprintf(line, sizeof(line), "%s %d", CHEATS_DVAR, now);

    if (!iw_user_config(path, sizeof(path)) || !console_config_set_in(path, CHEATS_DVAR, line))
        log_warning("server", "%s could not be saved to config.cfg", CHEATS_DVAR);
}

void iw_server_frame()
{
    if (!iw_console_ready())
        return;

    if (!g_registered)
    {
        g_registered = true;
        register_dvars();

        for (int i = 0; i < g_iw->uncheated_count; ++i)
        {
            const uintptr_t dvar = iw_dvar_find(g_iw->uncheated_dvars[i]);

            if (dvar)
                *(uint32_t*)(dvar + iw_dvar_flags_at()) &= ~DVAR_FLAG_CHEAT;
        }
    }

    save_cheats();
    iw_cheats_frame();
    unmute_gone();

    if (g_pending_map[0])
    {
        char map[64];
        str_copy(map, sizeof(map), g_pending_map);
        g_pending_map[0] = 0;

        g_iw->start_party_map(map, hosting());
    }

    while (g_tail != g_head)
    {
        char line[SERVER_LINE];
        str_copy(line, sizeof(line), g_queue[g_tail]);
        __sync_synchronize();
        g_tail = (g_tail + 1) % QUEUE_SLOTS;
        run(line);
    }
}

bool iw_server_install()
{
    g_base = (uintptr_t)get_base_address();

    if (g_iw->Dvar_SetVariant && !HOOK(Dvar_SetVariant, g_base + g_iw->Dvar_SetVariant))
        log_warning("server", "the dvar setter could not be hooked, sv_cheats does not protect cheat dvars");

    if (g_iw->ClientCommand && !HOOK(ClientCommand, g_base + g_iw->ClientCommand))
        log_warning("server", "ClientCommand could not be hooked, chat from players in your match is not shown");

    return true;
}
