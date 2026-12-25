#include "TITLES/T7/includes.hpp"

using notify_t = void (*)(uintptr_t, int64_t, int32_t, int32_t*);
using client_ui_state_t = void (*)(int32_t, int64_t);
static constexpr size_t UI_STRIDE = 0x1078;
static constexpr size_t CONNECTION_STRIDE = 152448;
static constexpr size_t ACTIVE_STRIDE = 1669696;
static constexpr size_t CONN_QPORT = 0;
static constexpr size_t CONN_SERVER_ADDR = 16;
static constexpr size_t CONN_PACKET_COUNT = 36;
static constexpr size_t CONN_MAP_LOADED = 0x2454D;
static constexpr size_t CONN_CLIENT_NUM = 4;
static constexpr size_t CONN_RELIABLE_SEQUENCE = 304;
static constexpr size_t CONN_RELIABLE_ACKNOWLEDGE = 308;
static constexpr size_t CONN_RELIABLE_COMMANDS = 312;
static constexpr size_t CG_STRIDE = 3418304;
static constexpr size_t WEAPON_SLOTS_OFFSET = 888;
static constexpr size_t WEAPON_SLOT_STRIDE = 48;
static constexpr int WEAPON_SLOT_COUNT = 15;
static constexpr uint64_t WEAPON_INDEX_MASK = 0x1FF;
static constexpr size_t WEAPON_INFO_OFFSET = 24;
static constexpr size_t WEAPON_CLASS_OFFSET = 144;
static constexpr uint64_t WEAPON_SLOT_NONE = 3;
static constexpr int32_t MAX_PACKETS = 100;
static constexpr size_t LUI_NOTIFY_STRIDE = 1032;
static constexpr int LUI_NOTIFY_MAX = 256;
static constexpr size_t LUI_NOTIFY_NAME = 1024;
static constexpr int DLC_PACKS = 13;
static constexpr size_t DLC_PACK_STRIDE = 18;
static constexpr size_t DLC_PACK_OWNED = 17;
static constexpr int DLC_COUNT_REFRESH = 300;
static constexpr size_t DVAR_TYPE = 20;
static constexpr size_t DVAR_VALUE = 32;
static constexpr int32_t DVAR_TYPE_MODES = 15;
static constexpr int DVAR_MODES = 4;
static constexpr char OPEN_MENU_EVENT[] = "open_ingame_menu";
static constexpr size_t MENU_STRIDE = 1032;
static constexpr int32_t MENU_MAX = 64;
static constexpr size_t RELIABLE_TEXT_MAX = 1024;
static constexpr char CLASS_MENU[] = "ChooseClass_InGame";
static constexpr size_t CG_INGAME_MENU = 0x2E0D64;
static constexpr size_t CG_INGAME_MENU_SIZE = 256;
static constexpr int32_t UIMENU_INGAME = 3;
static constexpr size_t CALL_SIZE = 5;
static constexpr uint64_t CLASS_MENU_DELAY_US = 1000ull * 1000;
static constexpr size_t ACTIVE_RESET = 128;
static constexpr size_t ACTIVE_SERVER_ID = 0xB684;
static constexpr size_t PLATFORM_USER_ID = 396;
static constexpr size_t SNAPSHOT_SIZE = 46544;
static constexpr size_t LOCAL_CLIENT_STRIDE = 32;
static constexpr size_t INPUT_STRIDE = 0x2BC0;
static constexpr uint32_t CINEMATIC_HOLD = 0x100;
static constexpr int32_t ADDRESS_RAW_IP = 3;
static constexpr int32_t NET_SRC_SERVER = 4;
static constexpr int32_t MODE_ZOMBIES = 0;
static constexpr int32_t MODE_MULTIPLAYER = 1;
static constexpr int32_t MODE_CAMPAIGN = 2;
static constexpr int32_t STATE_STALE_ID_MAX = 8;
static constexpr uint64_t CHALLENGE_TIMEOUT_US = 15ull * 1000 * 1000;
static constexpr uint64_t FROZEN_GAP_US = 1ull * 1000 * 1000;
static uint64_t g_follow_last = 0;
static constexpr uint64_t CONNECT_TIMEOUT_US = 20ull * 1000 * 1000;
static constexpr uint64_t GAMESTATE_WAIT_US = 20ull * 1000 * 1000;
static constexpr uint64_t INTRO_WINDOW_US = 30ull * 1000 * 1000;
static constexpr uint64_t INTRO_START_WAIT_US = 20ull * 1000 * 1000;
static constexpr uint64_t HOLD_WAIT_US = 1000ull * 1000;
static constexpr int HIDE_ATTEMPTS = 30;
static constexpr int LAUNCH_WAIT_FRAMES = 600;
static constexpr int32_t COMMAND_RING = 128;
static constexpr int RESTORE_EVERY = 15;
static constexpr uint32_t PORT_CHECK_FRAMES = 30;
static constexpr int CHAT_SEEN = 16;
static constexpr uint64_t CHAT_TWIN_US = 2ull * 1000 * 1000;
static constexpr uint32_t CHAT_HASH_MIX = 16777619u;
static constexpr int RESTORE_MAX = 15 * 600;
static constexpr uint32_t GAME_MODE_SHIFT = 14;
static constexpr uint32_t GAME_MODE_MASK = 0xFu << GAME_MODE_SHIFT;
static constexpr int32_t GAME_MODE_PLAYLIST = 0;
static constexpr int32_t GAME_MODE_MANUAL = 1;
static constexpr int32_t GAME_MODE_DEFAULT = 2;
static constexpr int32_t GAME_MODE_LEAGUE = 3;
static constexpr int32_t GAME_MODE_MANUAL_PLAYLIST = 6;

enum phase_t : int32_t
{
    PHASE_IDLE,
    PHASE_REQUESTED,
    PHASE_HIDING,
    PHASE_LAUNCHING,
    PHASE_JOINING
};

enum intro_t : int32_t
{
    INTRO_OFF,
    INTRO_WAIT_LOAD_START,
    INTRO_WAIT_LOADED
};

struct target_t
{
    uint8_t  ip[4];
    uint16_t port;
    int32_t  mode;
    char     address[24];
    char     map[32];
    char     game_type[32];
    char     host[64];
    char     password[64];
};

static uintptr_t g_base = 0;
static target_t g_pending = {};
static target_t g_target = {};
static volatile int32_t g_phase = PHASE_IDLE;
static char g_name[32] = "CoD-x";
static int32_t g_local_client = 0;
static int32_t g_last_state = -1;
static int32_t g_highest_state = 0;
static uint64_t g_state_since = 0;
static uint64_t g_launch_time = 0;
static uint64_t g_server_low = 0;
static uint64_t g_server_high = 0;
static bool g_reached_connect = false;
static bool g_menus_hidden = false;
static bool g_restore_menus = false;
static int g_restore_tries = 0;
static int g_hide_tries = 0;
static int g_launch_waits = 0;
static uint64_t g_played_us = 0;
static uint64_t g_played_stamp = 0;
static int32_t g_published_played = -1;
static int32_t g_published_joined = -1;
static bool g_was_active = false;
static constexpr char MATCH_DVAR_JOINED[] = "codx_joined";
static constexpr char MATCH_DVAR_PLAYED[] = "codx_played";
static constexpr char MATCH_DVAR_CLIENT[] = "codx_client";
static constexpr char MATCH_DVAR_PLAYED_DONE[] = "codx_played_done";
static constexpr char MATCH_DVAR_SCORE_DONE[] = "codx_score_done";
static constexpr char MATCH_DVAR_KILLS_DONE[] = "codx_kills_done";
static constexpr char MATCH_DVAR_DEATHS_DONE[] = "codx_deaths_done";
static constexpr char MATCH_DVAR_ENDED[] = "codx_ended";
static constexpr char MATCH_DVAR_LEFT[] = "codx_left";
static constexpr char MATCH_DVAR_CUSTOM[] = "codx_joined_custom";
static constexpr char FIRST_GUM_FREE_DVAR[] = "scr_firstGumFree";
static int32_t g_menu_checked[LOCAL_PLAYERS] = {};
static void* CL_WritePacket_s = nullptr;
static void* CG_ServerCommand_s = nullptr;
static char g_menu_argument[16];
static int32_t g_last_menu[LOCAL_PLAYERS] = {};
static bool g_class_menu_early[LOCAL_PLAYERS] = {};
static bool g_class_chosen[LOCAL_PLAYERS] = {};
static void* CL_Frame_s = nullptr;
static void* ErrorDialog_s = nullptr;
static void* CG_PlayAnimNotetracks_s = nullptr;
static void* HudClientUpdate_s = nullptr;
static void* WeaponSlotFind_s = nullptr;
static uint32_t g_port_checks = 0;

struct chat_seen_t
{
    uint32_t hash;
    uint64_t at;
    int32_t  client;
};

static chat_seen_t g_chat_seen[CHAT_SEEN] = {};
static int g_chat_seen_next = 0;
static int32_t g_intro = INTRO_OFF;
static uint64_t g_intro_since = 0;
static uint64_t g_active_since = 0;
static uint64_t g_hold_since = 0;
static uint64_t g_hold_cleared = 0;
static bool g_baseline_made = false;
static bool g_rechallenged = false;
static int32_t g_stale_server_id = -1;
static int32_t g_saved_game_mode = -1;
static int32_t g_wanted_game_mode = -1;

int32_t* t7_join_ui_field(int32_t local_client, size_t field)
{
    return (int32_t*)(g_base + t7_addr::client::clientUi + (size_t)local_client * UI_STRIDE + field);
}

int32_t t7_join_local_client()
{
    return g_local_client;
}

uint8_t* t7_join_connection(int32_t local_client)
{
    const uintptr_t connections = *(const uintptr_t*)(g_base + t7_addr::client::connections);

    return connections ? (uint8_t*)(connections + (size_t)local_client * CONNECTION_STRIDE) : nullptr;
}

static uint8_t* active_of(int32_t local_client)
{
    const uintptr_t actives = *(const uintptr_t*)(g_base + t7_addr::client::clientActives);

    return actives ? (uint8_t*)(actives + (size_t)local_client * ACTIVE_STRIDE) : nullptr;
}

static uintptr_t dvar_of(uintptr_t pointer)
{
    return *(const uintptr_t*)(g_base + pointer);
}

static bool dvar_on(uintptr_t pointer)
{
    const uintptr_t dvar = dvar_of(pointer);

    return dvar && t7_dvar_get_bool(dvar);
}

static void make_name(char* out, size_t capacity, const char* source)
{
    if (!name_filter(out, capacity, source, 0, true))
        snprintf(out, capacity, "CoD-x");
}

static void load_name(int32_t controller)
{
    int32_t user_id = -1;

    if (controller >= 0 && controller < LOCAL_PLAYERS)
    {
        const uintptr_t user = *(const uintptr_t*)(g_base + t7_addr::account::platformUsers + (size_t)controller * sizeof(uintptr_t));

        if (user && readable(user + PLATFORM_USER_ID, sizeof(int32_t)))
            user_id = *(const int32_t*)(user + PLATFORM_USER_ID);
    }

    if (user_id < 0)
        sceUserServiceGetInitialUser(&user_id);

    char name[32] = { 0 };

    sceUserServiceGetUserName(user_id, name, sizeof(name));
    make_name(g_name, sizeof(g_name), t7_name_override() ? t7_name_override() : name);
}

static bool parse_address(const char* text, uint8_t ip[4], uint16_t* port)
{
    unsigned a = 0, b = 0, c = 0, d = 0, p = 0;

    if (sscanf(text, "%u.%u.%u.%u:%u", &a, &b, &c, &d, &p) != 5 || a > 255 || b > 255 || c > 255 || d > 255 || !p || p > 65535)
        return false;

    ip[0] = (uint8_t)a;
    ip[1] = (uint8_t)b;
    ip[2] = (uint8_t)c;
    ip[3] = (uint8_t)d;
    *port = (uint16_t)p;

    return true;
}

static uint32_t* session_state()
{
    return (uint32_t*)(g_base + t7_addr::client::sessionModes);
}

static int32_t game_mode_now()
{
    return (int32_t)((*session_state() & GAME_MODE_MASK) >> GAME_MODE_SHIFT);
}

static void set_game_mode(int32_t mode)
{
    uint32_t* const state = session_state();

    *state = (*state & ~GAME_MODE_MASK) | (((uint32_t)mode << GAME_MODE_SHIFT) & GAME_MODE_MASK);
}

static bool mirrorable(int32_t mode)
{
    return mode == GAME_MODE_PLAYLIST || mode == GAME_MODE_MANUAL || mode == GAME_MODE_DEFAULT || mode == GAME_MODE_LEAGUE || mode == GAME_MODE_MANUAL_PLAYLIST;
}

static void match_server_game_mode()
{
    const int32_t server = t7_servers_game_mode(g_target.address);
    const int32_t current = game_mode_now();

    g_wanted_game_mode = -1;
    t7_lua_dvar(MATCH_DVAR_CUSTOM, server == GAME_MODE_MANUAL ? "1" : "0");

    if (g_target.mode == MODE_ZOMBIES)
        t7_dvar_set(FIRST_GUM_FREE_DVAR, "1");

    if (g_target.mode != MODE_MULTIPLAYER || !mirrorable(server) || server == current)
        return;

    g_wanted_game_mode = server;

    if (g_saved_game_mode < 0)
        g_saved_game_mode = current;

    set_game_mode(server);
}

static void keep_server_game_mode()
{
    if (g_wanted_game_mode < 0)
        return;

    if (game_mode_now() != g_wanted_game_mode)
        set_game_mode(g_wanted_game_mode);
}

static void restore_game_mode()
{
    g_wanted_game_mode = -1;

    if (g_saved_game_mode < 0)
        return;

    set_game_mode(g_saved_game_mode);
    g_saved_game_mode = -1;
}

static void stop(const char* why)
{
    g_follow_last = 0;

    if (t7_wire_password_refused())
    {
        password_forget(g_target.address);
        why = "Invalid password.";
    }

    t7_wire_end();
    restore_game_mode();
    t7_lua_dvar(MATCH_DVAR_CUSTOM, "0");

    if (g_was_active)
    {
        g_was_active = false;
        t7_lua_dvar(MATCH_DVAR_LEFT, g_target.mode == MODE_ZOMBIES ? "zm" : g_target.mode == MODE_CAMPAIGN ? "cp" : "mp");
    }

    g_phase = PHASE_IDLE;
    g_last_state = -1;
    g_intro = INTRO_OFF;

    if (g_menus_hidden)
    {
        g_restore_menus = true;
        g_restore_tries = 0;
    }

    const console_reply_t reply;

    log_info("join", "%s: %s", g_target.address, why);
}

static void reset_class_flags()
{
    for (int32_t client = 0; client < LOCAL_PLAYERS; ++client)
    {
        g_class_menu_early[client] = false;
        g_class_chosen[client] = false;
    }
}

static void reset_client_menus()
{
    reset_class_flags();

    for (int32_t client = 0; client < LOCAL_PLAYERS; ++client)
    {
        g_menu_checked[client] = 0;
        g_last_menu[client] = -1;
    }
}

static bool on_target(int32_t client)
{
    const uint8_t* const connection = t7_join_connection(client);

    if (!connection)
        return false;

    uint64_t low = 0;
    uint64_t high = 0;

    memcpy(&low, connection + CONN_SERVER_ADDR, sizeof(low));
    memcpy(&high, connection + CONN_SERVER_ADDR + 8, sizeof(high));

    return (low & 0xFFFFFFFFFFFFull) == (g_server_low & 0xFFFFFFFFFFFFull) && (uint32_t)high == (uint32_t)g_server_high;
}

static void clear_input(int32_t local_client)
{
    *(int32_t*)(g_base + t7_addr::input::inputKeyCatcher) = -1;
    *(uint8_t*)(g_base + t7_addr::input::inputChatFlag) = 0;
    memset((void*)(g_base + t7_addr::input::inputChatLines), 0, 8 * 32);
    *(uint32_t*)(g_base + t7_addr::input::inputChatA) = 0;
    *(uint32_t*)(g_base + t7_addr::input::inputChatB) = 0;
    *(uint32_t*)(g_base + t7_addr::input::inputChatC) = 0x100;
    *(uint16_t*)(g_base + t7_addr::input::inputChatShort) = 0;
    *(uint64_t*)(g_base + t7_addr::input::inputChatWide) = 0;

    const uintptr_t input = g_base + t7_addr::input::inputState + (size_t)local_client * INPUT_STRIDE;

    for (const size_t offset : { 0x130A8u, 0x130E8u, 0x13128u, 0x13168u, 0x13BA8u })
        memset((void*)(input + offset), 0, 16);
}

static void validate()
{
    g_target = g_pending;

    const uint32_t modes = *(const uint32_t*)(g_base + t7_addr::client::sessionModes);
    const int32_t mode = (int32_t)(modes << 28) >> 28;
    const int32_t controller = *(const int32_t*)(g_base + t7_addr::client::localClients + 8);
    const uint8_t local_flags = *(const uint8_t*)(g_base + t7_addr::client::localClients);

    output_connecting(g_target.address);

    if (!identity_ready(t7_user_joining_identity()))
    {
        stop("No player identity, cannot connect.");
        return;
    }

    if (!(local_flags & 1) || controller < 0 || controller >= LOCAL_PLAYERS)
    {
        stop("No player is signed in, cannot connect.");
        return;
    }

    if (mode != g_target.mode)
    {
        stop(mode == 0 || mode == 1 || mode == 2 ? "The server runs a different mode, open the server browser from that mode's lobby." : "Open the server browser from a Zombies or Multiplayer lobby.");
        return;
    }

    g_hide_tries = 0;
    g_restore_menus = false;
    g_phase = PHASE_HIDING;
}

static bool hide_menus()
{
    if (g_menus_hidden)
        return true;

    if (t7_lua_menus(false))
    {
        g_menus_hidden = true;
        return true;
    }

    return ++g_hide_tries >= HIDE_ATTEMPTS;
}

static void launch()
{
    g_phase = PHASE_JOINING;

    const int32_t controller = *(const int32_t*)(g_base + t7_addr::client::localClients + 8);

    load_name(controller);

    g_last_state = -1;
    g_highest_state = 0;
    g_intro = (g_target.mode == MODE_ZOMBIES || g_target.mode == MODE_CAMPAIGN) ? INTRO_WAIT_LOAD_START : INTRO_OFF;
    g_intro_since = sceKernelGetProcessTime();
    g_active_since = 0;
    g_launch_time = g_intro_since;
    g_hold_since = 0;
    g_hold_cleared = 0;
    g_baseline_made = false;
    g_rechallenged = false;
    g_stale_server_id = -1;
    g_played_us = 0;
    g_played_stamp = 0;
    g_published_played = -1;
    t7_lua_dvar(MATCH_DVAR_PLAYED_DONE, "0");
    t7_lua_dvar(MATCH_DVAR_SCORE_DONE, "0");
    t7_lua_dvar(MATCH_DVAR_KILLS_DONE, "0");
    t7_lua_dvar(MATCH_DVAR_DEATHS_DONE, "0");
    t7_lua_dvar(MATCH_DVAR_ENDED, "0");
    t7_lua_dvar(MATCH_DVAR_LEFT, "");
    g_was_active = false;
    t7_statsync_reset();
    t7_join_maps_reset();
    reset_client_menus();
    t7_bgcache_begin(g_target.mode);

    if (dvar_on(t7_addr::client::dvarUiLevelSv) && (*(const uint8_t*)(g_base + t7_addr::client::listenServer) & 1))
        ((void (*)())(g_base + t7_addr::client::KillLocalServer))();

    ((void (*)())(g_base + t7_addr::client::CompactLocalClients))();

    for (int32_t slot = 0; slot < LOCAL_PLAYERS; ++slot)
        *(int32_t*)(g_base + t7_addr::client::localClients + (size_t)slot * LOCAL_CLIENT_STRIDE + 12) = slot;

    ((void (*)())(g_base + t7_addr::client::SyncLocalClients))();

    int32_t local_client = t7_user_local_client_of(controller);

    if (local_client < 0 || local_client >= LOCAL_PLAYERS)
        local_client = 0;

    int32_t notice = 0;

    ((notify_t)(g_base + t7_addr::client::Notify))(g_base + t7_addr::client::notifyQueue, 9, 4, &notice);
    ((void (*)())(g_base + t7_addr::client::NotifyFlush))();

    const client_ui_state_t ui_state = (client_ui_state_t)(g_base + t7_addr::client::ClientUiState);

    for (int32_t i = 0; i < LOCAL_PLAYERS; ++i)
        ui_state(i, 0);

    const bool server_running = dvar_on(t7_addr::client::dvarSvRunning);

    if (server_running)
        *(uint8_t*)(g_base + t7_addr::client::demoPending) = 1;

    *(uint8_t*)(g_base + t7_addr::client::localConnect) = 0;

    ((void (*)(int32_t))(g_base + t7_addr::client::DemoShutdown))(0);
    ((bool (*)(int32_t))(g_base + t7_addr::client::AllocLocalClients))(0);
    t7_snapshot_fix_records();

    if (*t7_join_ui_field(local_client, JOIN_UI_FLAGS) & 2)
        clear_input(local_client);

    snprintf((char*)(g_base + t7_addr::client::serverName), 1024, "%s", g_target.address);

    const bool load_on_connect = dvar_on(t7_addr::client::dvarLoadOnConnect);
    const uint64_t low = (uint64_t)g_target.ip[0] | (uint64_t)g_target.ip[1] << 8 | (uint64_t)g_target.ip[2] << 16 | (uint64_t)g_target.ip[3] << 24 | (uint64_t)g_target.port << 32;
    const uint64_t high = (uint32_t)ADDRESS_RAW_IP | (uint64_t)(uint32_t)NET_SRC_SERVER << 32;

    g_local_client = local_client;
    g_server_low = low;
    g_server_high = high;
    g_reached_connect = false;

    match_server_game_mode();
    t7_wire_begin(g_target.ip, g_target.port, g_target.address, g_name, g_target.password);

    const auto disconnect = (void (*)(int32_t, int32_t))(g_base + t7_addr::client::CL_Disconnect);

    if (const uintptr_t dvar = dvar_of(t7_addr::client::dvarMaxPackets))
    {
        t7_dvar_set_int(dvar, MAX_PACKETS);
    }

    const int32_t max_local = *(const int32_t*)(g_base + t7_addr::client::maxLocalClients);

    for (int32_t i = 0; i < max_local && i < LOCAL_PLAYERS; ++i)
    {
        int32_t* const flags = t7_join_ui_field(i, JOIN_UI_FLAGS);

        if (!(*flags & 1))
            continue;

        disconnect(i, 0);

        if (!(*flags & 1))
        {
            *flags |= 1;

            int32_t active = 0;

            for (int32_t j = 0; j < LOCAL_PLAYERS; ++j)
                active += *t7_join_ui_field(j, JOIN_UI_FLAGS) & 1;

            if (const uintptr_t dvar = dvar_of(t7_addr::client::dvarLocalClients))
                t7_dvar_set_int(dvar, active ? active : 1);
        }

        *t7_join_ui_field(i, JOIN_UI_CONN_STATE) = JOIN_STATE_CHALLENGING;
        *t7_join_ui_field(local_client, JOIN_UI_FLAGS) |= 4;

        if (uint8_t* const connection = t7_join_connection(i))
        {
            *(int32_t*)(connection + CONN_QPORT) = i + *(const int32_t*)(g_base + t7_addr::network::qportBase);
            memcpy(connection + CONN_SERVER_ADDR, &low, sizeof(low));
            memcpy(connection + CONN_SERVER_ADDR + 8, &high, sizeof(high));
        }

        ui_state(i, 0);

        if (const uintptr_t dvar = dvar_of(t7_addr::client::dvarConnectText1))
            t7_dvar_set_string(dvar, "");

        if (const uintptr_t dvar = dvar_of(t7_addr::client::dvarConnectText2))
            t7_dvar_set_string(dvar, "");

        *t7_join_ui_field(i, JOIN_UI_KEY_CATCHERS) &= 1;
        *flags = load_on_connect ? (*flags | 8) : (*flags & ~8);

        if (uint8_t* const connection = t7_join_connection(i))
        {
            *(int32_t*)(connection + JOIN_CONN_CONNECT_TIME) = -99999;
            *(int32_t*)(connection + CONN_PACKET_COUNT) = 0;
        }

        if (uint8_t* const active = active_of(i))
            *(int32_t*)(active + ACTIVE_RESET) = 0;
    }

    ui_state(local_client, 0);

    memset((void*)(g_base + t7_addr::client::baselineSnapshot), 0, SNAPSHOT_SIZE);
    *(int32_t*)(g_base + t7_addr::client::parsedSnapshot) = 0;
    *(int32_t*)(g_base + t7_addr::client::parsedSnapshot + 8) = 0;

    if (load_on_connect && !server_running)
        ((void (*)(int32_t, const char*, const char*))(g_base + t7_addr::client::StartMapLoad))(local_client, g_target.map, g_target.game_type);
}

static void leave(const char* why)
{
    for (int32_t i = 0; i < LOCAL_PLAYERS; ++i)
    {
        int32_t* const state = t7_join_ui_field(i, JOIN_UI_CONN_STATE);

        if (*state == JOIN_STATE_CHALLENGING || *state == JOIN_STATE_CONNECTING)
            *state = JOIN_STATE_DISCONNECTED;
    }

    stop(why);

    ((void (*)(int32_t, const char*))(g_base + t7_addr::console::Cbuf_AddText))(0, "disconnect\n");
}

static bool database_ready()
{
    return t7_database_idle() && ((float (*)())(g_base + t7_addr::assets::DB_GetLoadedFraction))() >= 1.0f;
}

static bool cinematic_playing()
{
    return (*(const int32_t*)(g_base + t7_addr::client::cinematicPlayingA) | *(const int32_t*)(g_base + t7_addr::client::cinematicPlayingB)) != 0;
}

static bool loading_held()
{
    return (*(const uint32_t*)(g_base + t7_addr::client::cinematicFlags) & CINEMATIC_HOLD) && dvar_on(t7_addr::client::dvarLoadingHold);
}

static void skip_intro(int32_t state, uint64_t now)
{
    switch (g_intro)
    {
    case INTRO_WAIT_LOAD_START:
        if (!database_ready())
        {
            g_intro = INTRO_WAIT_LOADED;
        }
        else if (now - g_intro_since > INTRO_START_WAIT_US)
        {
            g_intro = INTRO_WAIT_LOADED;
        }

        return;

    case INTRO_WAIT_LOADED:
        if (state == JOIN_STATE_ACTIVE && g_active_since && now - g_active_since > INTRO_WINDOW_US)
        {
            g_intro = INTRO_OFF;
            return;
        }

        if (!cinematic_playing() || !database_ready())
            return;

        ((void (*)(uint64_t, bool))(g_base + t7_addr::client::Cinematic_StopPlayback))(0, true);
        g_intro = INTRO_OFF;

        return;

    default:
        return;
    }
}

static void release_hold(int32_t state, uint64_t now)
{
    const uint8_t* const connection = t7_join_connection(g_local_client);

    if (state != JOIN_STATE_LOADING || !connection || !connection[CONN_MAP_LOADED])
        return;

    if (!loading_held())
    {
        if (g_hold_since)
        {
            g_hold_since = 0;
        }

        return;
    }

    if (!g_hold_since)
    {
        g_hold_since = now;
        g_hold_cleared = 0;

        if (const uintptr_t dvar = dvar_of(t7_addr::client::dvarLoadingHold))
            t7_dvar_set_bool(dvar, false);

        return;
    }

    if (now - g_hold_since < HOLD_WAIT_US || cinematic_playing() || (g_hold_cleared && now - g_hold_cleared < HOLD_WAIT_US))
        return;

    *(uint32_t*)(g_base + t7_addr::client::cinematicFlags) &= ~CINEMATIC_HOLD;

    g_hold_cleared = now;
}

static void make_baseline(int32_t state)
{
    if (state != JOIN_STATE_LOADING || g_baseline_made)
        return;

    const int32_t* const parsed = (const int32_t*)(g_base + t7_addr::client::parsedSnapshot);
    int32_t* const baseline = (int32_t*)(g_base + t7_addr::client::baselineSnapshot);

    if (baseline[0] || parsed[0] != 1 || parsed[5] > 0 || (parsed[1] & 0x10))
        return;

    memset(baseline, 0, SNAPSHOT_SIZE);
    baseline[0] = 1;
    g_baseline_made = true;
}

static void clear_stale_server_id(int32_t state)
{
    if (state < JOIN_STATE_CHALLENGING || state > STATE_STALE_ID_MAX)
        return;

    uint8_t* const active = active_of(g_local_client);

    if (!active)
        return;

    int32_t* const id = (int32_t*)(active + ACTIVE_SERVER_ID);

    if (*id == 0)
        return;

    if (*id != g_stale_server_id)
    {
        g_stale_server_id = *id;
    }

    *id = 0;
}

static void rechallenge_if_stuck(int32_t state, uint64_t now)
{
    if (state != JOIN_STATE_CONNECTED || now - g_state_since < GAMESTATE_WAIT_US)
        return;

    if (g_rechallenged)
    {
        leave("The server never sent its map, try another server.");
        return;
    }

    g_rechallenged = true;
    g_highest_state = 0;
    g_reached_connect = false;
    t7_wire_forget_challenge();

    *t7_join_ui_field(g_local_client, JOIN_UI_CONN_STATE) = JOIN_STATE_CHALLENGING;

    if (uint8_t* const connection = t7_join_connection(g_local_client))
        *(int32_t*)(connection + JOIN_CONN_CONNECT_TIME) = -99999;
}

static const char* menu_name(int32_t index)
{
    if (index < 0 || index >= MENU_MAX)
        return "";

    const uintptr_t name = g_base + t7_addr::lua::menuNames + (size_t)index * MENU_STRIDE;

    return readable(name, 1) ? (const char*)name : "";
}

static int32_t console_menu_index(const char* name)
{
    for (int32_t i = 1; i < MENU_MAX; ++i)
    {
        if (strcmp(menu_name(i), name) == 0)
            return i;
    }

    return -1;
}

static void fix_menu_responses(int32_t local_client)
{
    uint8_t* const connection = t7_join_connection(local_client);

    if (!connection)
        return;

    const int32_t sequence = *(const int32_t*)(connection + CONN_RELIABLE_SEQUENCE);
    const int32_t acknowledge = *(const int32_t*)(connection + CONN_RELIABLE_ACKNOWLEDGE);

    if (g_menu_checked[local_client] < acknowledge || g_menu_checked[local_client] > sequence)
        g_menu_checked[local_client] = acknowledge;

    const int32_t first = g_menu_checked[local_client] + 1;

    g_menu_checked[local_client] = sequence;

    for (int32_t i = first; i <= sequence && sequence - i < COMMAND_RING; ++i)
    {
        char* const text = *(char**)(connection + CONN_RELIABLE_COMMANDS + (size_t)(i & (COMMAND_RING - 1)) * sizeof(uintptr_t));

        if (!text || !readable((uintptr_t)text, 4) || strncmp(text, "mr ", 3) != 0)
            continue;

        char* end = nullptr;
        const long server_id = strtol(text + 3, &end, 10);

        if (!end || *end != ' ')
            continue;

        const long menu = strtol(end + 1, &end, 10);

        if (!end || *end != ' ')
            continue;

        const char* const name = menu_name((int32_t)menu);

        if (strcmp(name, CLASS_MENU) == 0)
            g_class_chosen[local_client] = true;

        const int32_t server_menu = t7_bgcache_menu_index(name);

        if (server_menu < 0 || server_menu == menu)
            continue;

        char fixed[RELIABLE_TEXT_MAX];
        const int length = snprintf(fixed, sizeof(fixed), "mr %ld %d %s", server_id, (int)server_menu, end + 1);
        const size_t old_length = strlen(text);

        if (length <= 0 || (size_t)length > old_length || !writable((uintptr_t)text, old_length + 1))
            continue;

        memcpy(text, fixed, (size_t)length + 1);
    }
}

struct menu_open_t
{
    uintptr_t cg;
    int32_t local_client;
};

static void open_ingame_menu(void* context)
{
    const menu_open_t* const open = (const menu_open_t*)context;
    char* const name = (char*)(open->cg + CG_INGAME_MENU);
    char saved[CG_INGAME_MENU_SIZE];

    memcpy(saved, name, sizeof(saved));
    snprintf(name, CG_INGAME_MENU_SIZE, "%s", CLASS_MENU);
    ((void (*)(int32_t, int32_t))(g_base + t7_addr::client::UI_SetActiveMenu))(open->local_client, UIMENU_INGAME);
    memcpy(name, saved, sizeof(saved));
}

static bool class_menu_early(int32_t client)
{
    return !g_active_since || g_menus_hidden || sceKernelGetProcessTime() - g_active_since < CLASS_MENU_DELAY_US || *t7_join_ui_field(client, JOIN_UI_CONN_STATE) != JOIN_STATE_ACTIVE;
}

static void open_class_menu(uint64_t now)
{
    const uintptr_t cg_base = *(const uintptr_t*)(g_base + t7_addr::client::cgArray);

    if (!cg_base)
        return;

    for (int32_t client = 0; client < LOCAL_PLAYERS; ++client)
    {
        if (!g_class_menu_early[client] || g_class_chosen[client] || class_menu_early(client))
            continue;

        menu_open_t open = { cg_base + (size_t)client * CG_STRIDE, client };

        if (!t7_lua_locked(open_ingame_menu, &open))
            continue;

        g_class_menu_early[client] = false;
    }
}

static void follow()
{
    const int32_t state = *t7_join_ui_field(g_local_client, JOIN_UI_CONN_STATE);
    const uint64_t now = sceKernelGetProcessTime();

    if (g_follow_last && now - g_follow_last > FROZEN_GAP_US)
        g_state_since += now - g_follow_last;

    g_follow_last = now;

    keep_server_game_mode();

    if (state != g_last_state)
    {
        g_last_state = state;
        g_state_since = now;

        if (state >= JOIN_STATE_CONNECTED)
            g_reached_connect = true;

        if (state != JOIN_STATE_ACTIVE && g_active_since)
        {
            g_active_since = 0;
            reset_class_flags();
            g_intro = (g_target.mode == MODE_ZOMBIES || g_target.mode == MODE_CAMPAIGN) ? INTRO_WAIT_LOAD_START : INTRO_OFF;
            g_intro_since = now;
            g_hold_since = 0;
            g_hold_cleared = 0;
            g_baseline_made = false;
            t7_lua_dvar(MATCH_DVAR_ENDED, "0");
        }

        if (state == JOIN_STATE_ACTIVE && !g_active_since)
        {
            g_active_since = now;
            g_was_active = true;

            const console_reply_t reply;

            log_info("join", "Connected to %s", g_target.address);
        }

        if (state > g_highest_state)
            g_highest_state = state;
    }

    if (state == JOIN_STATE_DISCONNECTED)
    {
        stop(g_reached_connect ? "Disconnected." : "Cannot connect to server.");
        return;
    }

    if (!on_target(g_local_client))
    {
        stop("Disconnected.");
        return;
    }

    if (g_highest_state >= JOIN_STATE_CONNECTED && state < JOIN_STATE_CONNECTED)
    {
        stop("Connection lost.");
        return;
    }

    if (state == JOIN_STATE_CHALLENGING && now - g_state_since > CHALLENGE_TIMEOUT_US)
    {
        leave("Cannot connect to server, it did not answer.");
        return;
    }

    if (state == JOIN_STATE_CONNECTING && now - g_state_since > CONNECT_TIMEOUT_US)
    {
        leave("Cannot connect to server, connection timed out.");
        return;
    }

    clear_stale_server_id(state);

    if (t7_wire_bad_signature())
    {
        g_highest_state = 0;
        g_reached_connect = false;
        t7_wire_forget_challenge();
        *t7_join_ui_field(g_local_client, JOIN_UI_CONN_STATE) = JOIN_STATE_CHALLENGING;

        if (uint8_t* const connection = t7_join_connection(g_local_client))
            *(int32_t*)(connection + JOIN_CONN_CONNECT_TIME) = -99999;
    }

    rechallenge_if_stuck(state, now);

    if (g_phase != PHASE_JOINING)
        return;

    skip_intro(state, now);
    release_hold(state, now);
    make_baseline(state);

    if (g_menus_hidden && state == JOIN_STATE_ACTIVE && t7_lua_menus(true))
    {
        g_menus_hidden = false;
    }

    open_class_menu(now);
}

static void publish_match()
{
    const uint64_t now = sceKernelGetProcessTime();
    const bool joined = g_phase == PHASE_JOINING && g_active_since != 0;
    char text[16];

    if (joined && g_played_stamp)
        g_played_us += now - g_played_stamp;

    g_played_stamp = joined ? now : 0;

    if ((int32_t)joined != g_published_joined)
    {
        if (joined)
        {
            const uint8_t* const connection = t7_join_connection(g_local_client);

            if (connection)
            {
                snprintf(text, sizeof(text), "%d", *(const int32_t*)(connection + CONN_CLIENT_NUM));
                t7_lua_dvar(MATCH_DVAR_CLIENT, text);
            }
        }

        if (t7_lua_dvar(MATCH_DVAR_JOINED, joined ? "1" : "0"))
            g_published_joined = joined ? 1 : 0;
    }

    const int32_t played = (int32_t)(g_played_us / 1000000);

    if (played != g_published_played)
    {
        snprintf(text, sizeof(text), "%d", played);

        if (t7_lua_dvar(MATCH_DVAR_PLAYED, text))
            g_published_played = played;
    }
}

static void unlock_dlc()
{
    static int s_count_frames = 0;
    const uintptr_t count = *(const uintptr_t*)(g_base + t7_addr::maps::dlcPackCount);

    if (count && s_count_frames-- <= 0)
    {
        s_count_frames = DLC_COUNT_REFRESH;

        if (*(const int32_t*)(count + DVAR_TYPE) == DVAR_TYPE_MODES)
        {
            for (int m = 0; m < DVAR_MODES; ++m)
            {
                const uintptr_t mode = *(const uintptr_t*)(count + DVAR_VALUE + sizeof(uintptr_t) * (size_t)m);

                if (mode)
                    *(int32_t*)(mode + DVAR_VALUE) = DLC_PACKS;
            }
        }
        else
        {
            *(int32_t*)(count + DVAR_VALUE) = DLC_PACKS;
        }
    }

    uint8_t* const packs = (uint8_t*)(g_base + t7_addr::maps::dlcPacks);

    for (int i = 1; i < DLC_PACKS; ++i)
    {
        if (!packs[i * DLC_PACK_STRIDE + DLC_PACK_OWNED])
            packs[i * DLC_PACK_STRIDE + DLC_PACK_OWNED] = 1;
    }
}

static constexpr char MAXPACKETS_DVAR[] = "cl_maxpackets";
static constexpr int32_t MAXPACKETS = 1000;
static bool g_maxpackets_set = false;

static void raise_maxpackets()
{
    if (g_maxpackets_set)
        return;

    const uintptr_t dvar = t7_dvar_find(MAXPACKETS_DVAR);

    if (!dvar || *(const int32_t*)(dvar + T7_DVAR_TYPE) != T7_DVAR_INT)
        return;

    *(int32_t*)(dvar + T7_DVAR_DOMAIN_MAX) = MAXPACKETS;

    for (const size_t slot : { T7_DVAR_CURRENT, T7_DVAR_LATCHED, T7_DVAR_RESET })
        *(int32_t*)(dvar + slot) = MAXPACKETS;

    g_maxpackets_set = true;
}

void t7_join_frame()
{
    if (!g_base)
        return;

    raise_maxpackets();
    unlock_dlc();

    switch (g_phase)
    {
    case PHASE_REQUESTED:
        validate();
        break;

    case PHASE_HIDING:
        if (hide_menus())
        {
            g_launch_waits = 0;
            g_phase = PHASE_LAUNCHING;
        }

        break;

    case PHASE_LAUNCHING:
        if (++g_launch_waits > LAUNCH_WAIT_FRAMES)
            stop("Cannot connect to server, the game did not respond.");

        break;

    case PHASE_JOINING:
        follow();
        break;

    default:
        if (g_restore_menus && (++g_restore_tries % RESTORE_EVERY) == 0)
        {
            if (t7_lua_menus(true))
            {
                g_restore_menus = false;
                g_menus_hidden = false;
            }
            else if (g_restore_tries > RESTORE_MAX)
            {
                g_restore_menus = false;
            }
        }

        if ((++g_port_checks % PORT_CHECK_FRAMES) == 1 && !t7_host_active())
            t7_wire_use_pc_port();

        break;
    }

    publish_match();
}

bool t7_join_request(const char* address, int32_t session_mode, const char* map_name, const char* game_type, const char* host_name, const char* password)
{
    const console_reply_t reply;

    if (!g_base || !address)
    {
        output_connect_failed();
        return false;
    }

    if (map_name && !strcmp(map_name, "core_frontend"))
    {
        log_warning("join", "%s is at its main menu, there is no game to join yet.", address);
        notify("CoD-x: that server is at its main menu, start a game on it first");
        return false;
    }

    if (t7_download_before_join(address, session_mode, map_name, game_type, host_name, password))
        return false;

    if (g_phase == PHASE_JOINING && !on_target(g_local_client))
        stop("Disconnected.");

    if (g_phase != PHASE_IDLE)
    {
        log_warning("join", "Already connecting to %s.", g_target.address);
        return false;
    }

    target_t target = {};

    if (!parse_address(address, target.ip, &target.port))
    {
        log_error("join", "\"%s\" is not an address.", address);
        return false;
    }

    target.mode = session_mode;
    snprintf(target.address, sizeof(target.address), "%s", address);
    snprintf(target.map, sizeof(target.map), "%s", map_name ? map_name : "");
    snprintf(target.game_type, sizeof(target.game_type), "%s", game_type ? game_type : "");
    snprintf(target.host, sizeof(target.host), "%s", host_name ? host_name : "");
    snprintf(target.password, sizeof(target.password), "%s", password ? password : "");

    g_pending = target;
    __sync_synchronize();
    g_phase = PHASE_REQUESTED;

    t7_servers_remember(address, session_mode);

    return true;
}

static uint64_t CL_Frame_d(HOOK_ARGS)
{
    if (g_phase == PHASE_LAUNCHING && (int32_t)a1 == 0)
        launch();

    if ((int32_t)a1 > 0 && !*(const uintptr_t*)(g_base + t7_addr::client::connections))
        return 0;

    return ((hook_passthrough_t)CL_Frame_s)(HOOK_FORWARD);
}

static uint64_t CL_WritePacket_d(HOOK_ARGS)
{
    const int32_t client = (int32_t)a1;
    const bool remote = g_phase == PHASE_JOINING && client >= 0 && client < LOCAL_PLAYERS && on_target(client);

    t7_usercmd_pc_format(remote);

    if (remote)
        fix_menu_responses(client);

    return ((hook_passthrough_t)CL_WritePacket_s)(HOOK_FORWARD);
}

static char** command_values(int32_t* count)
{
    t7_game_args_t args;

    if (!t7_game_args(&args) || args.count <= 0 || !args.values[0])
        return nullptr;

    *count = args.count;
    return (char**)args.values;
}

static bool is_command(char** values, char letter)
{
    return values[0][0] == letter && !values[0][1];
}

static char* ui_event_name(int32_t event)
{
    if (event <= 0 || event >= LUI_NOTIFY_MAX)
        return nullptr;

    const uintptr_t name = g_base + t7_addr::lua::luiNotifyNames + (size_t)event * LUI_NOTIFY_STRIDE;

    return readable(name, LUI_NOTIFY_STRIDE) ? (char*)name : nullptr;
}

static const char* server_event_name(int32_t event)
{
    const char* const own = ui_event_name(event);

    return own && *own ? own : t7_bgcache_event(event);
}

static const char* server_menu_name(int32_t menu)
{
    if (const char* const known = t7_bgcache_menu(menu))
        return known;

    const char* const own = menu_name(menu);

    return *own ? own : nullptr;
}

static bool chat_twin(int32_t client, const char* command, const char* text)
{
    uint32_t hash = fnv1a(command, strlen(command));

    hash ^= fnv1a(text, strlen(text)) * CHAT_HASH_MIX;

    const uint64_t now = sceKernelGetProcessTime();

    for (chat_seen_t& seen : g_chat_seen)
    {
        if (seen.at && seen.hash == hash && seen.client != client && now - seen.at < CHAT_TWIN_US)
        {
            seen.at = 0;
            return true;
        }
    }

    g_chat_seen[g_chat_seen_next] = { hash, now, client };
    g_chat_seen_next = (g_chat_seen_next + 1) % CHAT_SEEN;

    return false;
}

static long command_number(char** values, int32_t count, int32_t index)
{
    return index < count && values[index] ? strtol(values[index], nullptr, 10) : -1;
}

static uint64_t CG_ServerCommand_d(HOOK_ARGS)
{
    char** slot = nullptr;
    char* saved = nullptr;
    char* planted = nullptr;
    char lent[LUI_NOTIFY_NAME];
    bool drop = false;
    const int32_t client = (int32_t)a1;
    const bool remote = g_phase == PHASE_JOINING && client >= 0 && client < LOCAL_PLAYERS && on_target(client);

    if (client == g_local_client || (client >= 0 && client < LOCAL_PLAYERS && on_target(client)))
    {
        int32_t chat_count = 0;
        char** const chat_values = command_values(&chat_count);

        for (int32_t i = 0; chat_values && i < chat_count && !drop; ++i)
            drop = chat_values[i] && (t7_bgb_server_reply(chat_values[i]) || t7_cheats_server_reply(chat_values[i]));

        if (!drop && chat_values && chat_count >= 2 && chat_values[0] && chat_values[1] && !chat_twin(client, chat_values[0], chat_values[1]))
        {
            if (is_command(chat_values, '+') || is_command(chat_values, 'j'))
                t7_chat_receive(is_command(chat_values, 'j'), chat_values[1]);
            else if (is_command(chat_values, 'v'))
                t7_chat_receive_extended(chat_values[1]);
            else if (chat_values[1][0] == 0x14 && !strncmp(chat_values[1] + 1, "GAME_CHAT_MESSAGE", 17))
                t7_chat_receive(false, chat_values[1]);
        }
    }

    if (remote)
    {
        int32_t count = 0;
        char** const values = command_values(&count);
        const int32_t last_menu = g_last_menu[client];

        g_last_menu[client] = -1;

        if (values && is_command(values, 'N') && count >= 2 && values[1])
        {
            const int32_t menu = (int32_t)strtol(values[1], nullptr, 10);
            const char* const name = server_menu_name(menu);
            const int32_t local = name ? console_menu_index(name) : -1;

            g_last_menu[client] = menu;

            if (local < 0)
            {
                drop = true;
            }
            else if (local != menu)
            {
                snprintf(g_menu_argument, sizeof(g_menu_argument), "%d", local);
                slot = &values[1];
                saved = values[1];
                values[1] = g_menu_argument;
            }
        }

        if (values && is_command(values, 'D') && count >= 2 && values[1])
        {
            const int32_t event = (int32_t)strtol(values[1], nullptr, 10);
            const long menu = command_number(values, count, 3);

            if (last_menu >= 0 && command_number(values, count, 2) == 1 && menu == last_menu)
                t7_bgcache_learn_open_event(event);

            const char* const name = server_event_name(event);
            char* const entry = ui_event_name(event);

            if (!name || !entry)
            {
                drop = true;
            }
            else if (strcmp(name, OPEN_MENU_EVENT) == 0)
            {
                const char* const menu_text = server_menu_name((int32_t)menu);
                const int32_t local = menu_text ? console_menu_index(menu_text) : -1;

                if (local < 0)
                {
                    drop = true;
                }
                else if (class_menu_early(client) && strcmp(menu_text, CLASS_MENU) == 0)
                {
                    drop = true;
                    g_class_menu_early[client] = true;
                }
                else if (local != menu && count >= 4 && values[3])
                {
                    snprintf(g_menu_argument, sizeof(g_menu_argument), "%d", local);
                    slot = &values[3];
                    saved = values[3];
                    values[3] = g_menu_argument;
                }
            }

            if (!drop && entry && strcmp(entry, name) != 0)
            {
                memcpy(lent, entry, sizeof(lent));
                snprintf(entry, sizeof(lent), "%s", name);
                planted = entry;
            }
        }
    }

    const uint64_t result = drop ? 0 : ((hook_passthrough_t)CG_ServerCommand_s)(HOOK_FORWARD);

    if (slot)
        *slot = saved;

    if (planted)
        memcpy(planted, lent, sizeof(lent));

    return result;
}

static uint64_t ErrorDialog_d(HOOK_ARGS)
{
    if (a2)
        log_error("game", "%.300s", (const char*)a2);

    return ((hook_passthrough_t)ErrorDialog_s)(HOOK_FORWARD);
}

static uint64_t HudClientUpdate_d(HOOK_ARGS)
{
    const int32_t client = (int32_t)a1;

    if (client > 0 && client < LOCAL_PLAYERS && g_phase != PHASE_IDLE)
    {
        const int32_t state = *t7_join_ui_field(client, JOIN_UI_CONN_STATE);

        if (state != JOIN_STATE_ACTIVE)
            return 0;
    }

    t7_snapshot_clean_view(client);

    return ((hook_passthrough_t)HudClientUpdate_s)(HOOK_FORWARD);
}

static bool weapon_slots_valid(uintptr_t slots)
{
    const uintptr_t table = g_base + t7_addr::client::weaponTable;

    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
    {
        const uintptr_t at = slots + WEAPON_SLOTS_OFFSET + (size_t)i * WEAPON_SLOT_STRIDE;

        if (!readable(at, sizeof(uint64_t)))
            return false;

        const uint64_t index = *(const uint64_t*)at & WEAPON_INDEX_MASK;

        if (!index)
            continue;

        const uintptr_t entry = *(const uintptr_t*)(table + index * sizeof(uintptr_t));

        if (!entry || !readable(entry + WEAPON_INFO_OFFSET, sizeof(uintptr_t)))
            return false;

        const uintptr_t info = *(const uintptr_t*)(entry + WEAPON_INFO_OFFSET);

        if (!info || !readable(info + WEAPON_CLASS_OFFSET, sizeof(int32_t)))
            return false;
    }

    return true;
}

static uint64_t WeaponSlotFind_d(HOOK_ARGS)
{
    if (a1 && !weapon_slots_valid((uintptr_t)a1))
        return WEAPON_SLOT_NONE;

    return ((hook_passthrough_t)WeaponSlotFind_s)(HOOK_FORWARD);
}

static uint64_t CG_PlayAnimNotetracks_d(HOOK_ARGS)
{
    if (!a2)
        return 0;

    return ((hook_passthrough_t)CG_PlayAnimNotetracks_s)(HOOK_FORWARD);
}

static uintptr_t NotetrackWeaponCheck_mid(hook_context_t* context)
{
    if (context->r15)
        return 0;

    return g_base + t7_addr::client::CG_NotetrackWeaponSkip;
}

uint64_t t7_join_in_match()
{
    return g_phase == PHASE_JOINING ? g_active_since : 0;
}

bool t7_join_loading_map()
{
    return g_phase == PHASE_LAUNCHING || g_phase == PHASE_JOINING;
}

bool t7_join_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!t7_wire_install())
    {
        g_base = 0;
        log_error("join", "Joining servers is off, the game socket could not be hooked.");
        return false;
    }

    if (!HOOK(CL_Frame, g_base + t7_addr::client::CL_Frame) || !HOOK(CL_WritePacket, g_base + t7_addr::client::CL_WritePacket) || !HOOK(CG_ServerCommand, g_base + t7_addr::client::CG_ServerCommand) ||
        !HOOK(ErrorDialog, g_base + t7_addr::console::ErrorDialog))
    {
        g_base = 0;
        log_error("join", "Joining servers is off, a client hook failed.");
        return false;
    }

    t7_usercmd_install();
    t7_bgorder_install();

    if (!HOOK(CG_PlayAnimNotetracks, g_base + t7_addr::client::CG_PlayAnimNotetracks))
        log_warning("join", "The missing animation guard could not be added.");

    if (!hook_mid("NotetrackWeaponCheck", g_base + t7_addr::client::CG_NotetrackWeaponCheck, NotetrackWeaponCheck_mid))
        log_warning("join", "The missing weapon guard could not be added.");

    if (!t7_join_maps_install())
        log_warning("join", "Maps this console does not own stay refused, a hook failed.");

    if (!HOOK(HudClientUpdate, g_base + t7_addr::client::HudClientUpdate))
        log_warning("join", "A second player may crash the game while joining, a hook failed.");

    if (!HOOK(WeaponSlotFind, g_base + t7_addr::client::WeaponSlotFind))
        log_warning("join", "A second player may crash the game while loading, a hook failed.");

    t7_snapshot_install();

    if (!t7_backlog_install())
        log_warning("join", "Maps that send many HUD updates may drop you while they load, a hook failed.");

    size_t applied = 0;

    if (patch_value<uint8_t>(g_base + t7_addr::client::CG_Init_scriptChecksumBranch, 0xEB))
        ++applied;

    if (patch_value<uint8_t>(g_base + t7_addr::client::Frame_bgCacheBranch, 0xEB))
        ++applied;

    if (patch_fill(g_base + t7_addr::client::CG_ProcessEntity_weaponModelError, 0x90, CALL_SIZE))
        ++applied;

    if (patch_value<uint16_t>(g_base + t7_addr::client::Gamestate_configstringBranch, 0x4CEB))
        ++applied;

    if (applied != 4)
        log_warning("join", "Joining may fail, only %zu of 4 patches were applied.", applied);

    return applied == 4;
}

struct password_request_t
{
    int32_t session_mode;
    char    map[32];
    char    game_type[32];
    char    host[64];
};

static bool password_join(const char* address, const char* password, const void* request)
{
    const password_request_t* const join = (const password_request_t*)request;

    return t7_join_request(address, join->session_mode, join->map, join->game_type, join->host, password);
}

bool t7_password_ask(const char* address, int32_t session_mode, const char* map_name, const char* game_type, const char* host_name)
{
    password_request_t request = {};

    request.session_mode = session_mode;
    snprintf(request.map, sizeof(request.map), "%s", map_name ? map_name : "");
    snprintf(request.game_type, sizeof(request.game_type), "%s", game_type ? game_type : "");
    snprintf(request.host, sizeof(request.host), "%s", host_name ? host_name : "");

    return password_ask(address, password_join, &request, sizeof(request));
}
