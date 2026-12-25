#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using namespace t7_cmd;

using add_text_t = void (*)(int, const char*);

static constexpr char FRONTEND_GAMETYPE[] = "frontend";
static constexpr char LAUNCH_COMMAND[] = "lobbyLaunchGame 0 0\n";
static constexpr char DEFAULT_ZM_GAMETYPE[] = "zclassic";
static constexpr char DEFAULT_MP_GAMETYPE[] = "tdm";
static constexpr char DEFAULT_CP_GAMETYPE[] = "coop";
static constexpr char CUSTOM_LOBBY_DVAR[] = "codx_custom_lobby";
static constexpr int32_t LOBBY_HOSTED_TYPE = 2;
static constexpr int CUSTOM_LOBBY_TIMEOUT_FRAMES = 900;
static constexpr int CUSTOM_LOBBY_SETTLE_FRAMES = 20;
static constexpr size_t GAME_SETTINGS_SIZE = 49152;

static char g_devmap_queue[64] = {};
static volatile bool g_devmap_queued = false;
static bool g_devmap_cheats = true;
static char g_launch_wait_map[64] = {};
static bool g_launch_wait_cheats = false;
static bool g_launch_waiting = false;
static int g_launch_wait_frames = 0;
static int g_launch_hosted_frames = 0;
static uint8_t g_settings_copy[GAME_SETTINGS_SIZE];

static void* Com_GetBspPath_s = nullptr;
static void* LobbyHost_AddLocalClients_s = nullptr;
static void* CL_ParseGameSettings_s = nullptr;

static const char* mode_label(int32_t mode)
{
    return mode == SESSION_MODE_ZM ? "Zombies" : mode == SESSION_MODE_MP ? "Multiplayer" : mode == SESSION_MODE_CP ? "Campaign" : "no mode";
}

static bool mode_map(const char* map)
{
    return map && readable((uintptr_t)map, 4) && (!strncasecmp(map, "zm_", 3) || !strncasecmp(map, "mp_", 3) || !strncasecmp(map, "cp_", 3));
}

bool t7_launch_lobby()
{
    const uintptr_t level = *(const uintptr_t*)game_offset(t7_addr::client::dvarUiLevelSv);

    return level && t7_dvar_get_bool(level) && (*(const uint8_t*)game_offset(t7_addr::client::listenServer) & 1);
}

static void write_dvar_text(uintptr_t global, const char* value)
{
    const uintptr_t dvar = *(const uintptr_t*)game_offset(global);

    if (!dvar)
        return;

    uint32_t* const flags = (uint32_t*)(dvar + T7_DVAR_FLAGS);
    const uint32_t saved = *flags;

    *flags = saved & ~T7_DVAR_PROTECTED;
    t7_dvar_set_string(dvar, value);
    *flags = saved;
}

static const char* read_dvar_text(uintptr_t global)
{
    const uintptr_t dvar = *(const uintptr_t*)game_offset(global);

    return dvar ? t7_dvar_string(dvar) : nullptr;
}

static const char* devmap_gametype(const char* map)
{
    const char* const lobby = read_dvar_text(t7_addr::client::dvarLaunchGametype);

    if (lobby && lobby[0] && strcasecmp(lobby, FRONTEND_GAMETYPE))
        return lobby;

    return !strncasecmp(map, "mp_", 3) ? DEFAULT_MP_GAMETYPE : !strncasecmp(map, "cp_", 3) ? DEFAULT_CP_GAMETYPE : DEFAULT_ZM_GAMETYPE;
}

static bool lobby_hosted()
{
    return *(const uint32_t*)game_offset(t7_addr::client::lobbyHostActive) != 0 && *(const int32_t*)game_offset(t7_addr::client::lobbyHostType) == LOBBY_HOSTED_TYPE;
}

static void custom_lobby_request(int value)
{
    t7_dvar_register_int(CUSTOM_LOBBY_DVAR, 0, 0, 2);

    char text[4];

    snprintf(text, sizeof(text), "%d", value);
    t7_dvar_set(CUSTOM_LOBBY_DVAR, text);
}

static void start_devmap(const char* map, bool cheats)
{
    if (t7_launch_lobby() && !lobby_hosted())
    {
        const int32_t mode = *(const int32_t*)game_offset(t7_addr::console::sessionModeState) & SESSION_MODE_BITS;

        if (mode == SESSION_MODE_MP && !g_launch_waiting)
        {
            str_copy(g_launch_wait_map, sizeof(g_launch_wait_map), map);
            g_launch_wait_cheats = cheats;
            g_launch_wait_frames = 0;
            g_launch_hosted_frames = 0;
            g_launch_waiting = true;
            custom_lobby_request(1);
            log_info(cheats ? "devmap" : "map", "Opening Custom Games to start %s.", map);
            return;
        }

        log_warning(cheats ? "devmap" : "map", "There is no lobby you host, %s may not start.", map);
    }

    if (!t7_launch_lobby())
    {
        if (!server_running() || on_frontend())
        {
            log_error("devmap", "Start %s from a lobby or a match you host.", map);
            return;
        }

        char line[96];

        g_cheats = true;
        force_cheats(1);
        t7_usermaps_pick(map);
        snprintf(line, sizeof(line), "map %s\n", map);
        ((add_text_t)game_offset(t7_addr::console::Cbuf_AddText))(0, line);
        return;
    }

    char gametype[32];

    str_copy(gametype, sizeof(gametype), devmap_gametype(map));

    if (cheats)
    {
        g_cheats = true;
        force_cheats(1);
    }
    else if (g_cheats || cheats_on())
    {
        g_cheats = false;
        force_cheats(0);
    }

    t7_usermaps_pick(map);
    write_dvar_text(t7_addr::client::dvarLaunchMap, map);
    write_dvar_text(t7_addr::client::dvarLaunchGametype, gametype);
    ((add_text_t)game_offset(t7_addr::console::Cbuf_AddText))(0, LAUNCH_COMMAND);
}

static void launch_wait_frame()
{
    if (!g_launch_waiting)
        return;

    ++g_launch_wait_frames;

    if (lobby_hosted())
    {
        if (++g_launch_hosted_frames < CUSTOM_LOBBY_SETTLE_FRAMES)
            return;

        g_launch_waiting = false;
        custom_lobby_request(0);
        start_devmap(g_launch_wait_map, g_launch_wait_cheats);
        return;
    }

    g_launch_hosted_frames = 0;

    if (g_launch_wait_frames < CUSTOM_LOBBY_TIMEOUT_FRAMES)
        return;

    g_launch_waiting = false;
    custom_lobby_request(0);

    const console_reply_t reply;

    log_warning(g_launch_wait_cheats ? "devmap" : "map", "The Custom Games lobby did not open, open it and try again.");
}

bool t7_launch_map(const char* map, bool cheats)
{
    if (!map[0] || !mode_map(map))
        return false;

    const char* const verb = cheats ? "devmap" : "map";

    for (const char* c = map; *c; ++c)
        if (!((*c >= 'a' && *c <= 'z') || (*c >= 'A' && *c <= 'Z') || (*c >= '0' && *c <= '9') || *c == '_'))
            return false;

    const int32_t mode = *(const int32_t*)game_offset(t7_addr::console::sessionModeState) & SESSION_MODE_BITS;

    if (mode == SESSION_MODE_NONE)
    {
        log_warning(verb, "Open the Zombies or Multiplayer lobby first to start %s.", map);
        return true;
    }

    const int32_t wanted = !strncasecmp(map, "mp_", 3) ? SESSION_MODE_MP : !strncasecmp(map, "cp_", 3) ? SESSION_MODE_CP : SESSION_MODE_ZM;

    if (mode != wanted)
    {
        log_warning(verb, "%s needs the %s lobby.", map, mode_label(wanted));
        return true;
    }

    char reason[192];
    const int state = t7_usermaps_known(map) ? t7_usermaps_state(map, reason, sizeof(reason)) : T7_USERMAP_READY;

    if (state == T7_USERMAP_CHECKING)
    {
        log_info(verb, "%s is still being checked, try again in a moment.", map);
        return true;
    }

    if (state == T7_USERMAP_BROKEN)
    {
        log_error(verb, "%s can't load: %s", map, reason[0] ? reason : "it did not pass the load check.");
        return true;
    }

    if (g_devmap_queued)
    {
        log_warning(verb, "A map is already starting.");
        return true;
    }

    str_copy(g_devmap_queue, sizeof(g_devmap_queue), map);
    __sync_synchronize();
    g_devmap_cheats = cheats;
    g_devmap_queued = true;

    return true;
}

void t7_launch_frame()
{
    launch_wait_frame();

    if (!g_devmap_queued)
        return;

    const console_reply_t reply;

    __sync_synchronize();
    start_devmap(g_devmap_queue, g_devmap_cheats);
    g_devmap_queued = false;
}

static uint64_t Com_GetBspPath_d(HOOK_ARGS)
{
    char* const out = (char*)a1;
    const int size = (int)a2;
    const char* const map = (const char*)a3;

    if (t7_launch_lobby() && out && size > 0 && mode_map(map))
    {
        snprintf(out, (size_t)size, "maps/%.2s/%s.d3dbsp", map, map);
        return 0;
    }

    return ((hook_passthrough_t)Com_GetBspPath_s)(HOOK_FORWARD);
}

static uint64_t LobbyHost_AddLocalClients_d(HOOK_ARGS)
{
    if (!*(const uintptr_t*)game_offset(t7_addr::client::connections))
        return 0;

    return ((hook_passthrough_t)LobbyHost_AddLocalClients_s)(HOOK_FORWARD);
}

static uint64_t CL_ParseGameSettings_d(HOOK_ARGS)
{
    uint8_t* const settings = (uint8_t*)game_offset(t7_addr::client::gameSettingsBuffer);

    memcpy(g_settings_copy, settings, sizeof(g_settings_copy));

    const uint64_t result = ((hook_passthrough_t)CL_ParseGameSettings_s)(HOOK_FORWARD);

    if ((uint8_t)result)
        return result;

    memcpy(settings, g_settings_copy, sizeof(g_settings_copy));

    log_warning("server", "The match's game settings could not be read, your own are used.");

    return 1;
}

bool t7_launch_install()
{
    const bool paths = HOOK(Com_GetBspPath, game_offset(t7_addr::console::Com_GetBspPath));
    const bool lobby = HOOK(LobbyHost_AddLocalClients, game_offset(t7_addr::client::LobbyHost_AddLocalClients));
    const bool settings = HOOK(CL_ParseGameSettings, game_offset(t7_addr::client::CL_ParseGameSettings));

    return paths && lobby && settings;
}
