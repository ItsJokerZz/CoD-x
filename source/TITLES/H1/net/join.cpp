#include "TITLES/H1/includes.hpp"

static constexpr uint16_t DEFAULT_PORT = 27016;
static constexpr unsigned QUERY_TIMEOUT_MS = 3000;
static constexpr size_t QUERY_STACK = 64 * 1024;
static constexpr int FRAMES_TO_SETTLE = 60;
static constexpr int FRAMES_BEFORE_GIVING_UP = 600;
static constexpr int IDENTITY_SLOT = 0;
static constexpr int32_t STATE_STATS = 6;
static constexpr size_t CLIENT_UI_STRIDE = 283 * sizeof(int32_t);
static constexpr int32_t STATE_CONNECTED = 9;
static constexpr size_t CLIENT_ACTIVE_SERVERID = 0x4B20;
static constexpr size_t CLC_RELIABLE_SEQ = 0x130;
static constexpr size_t CLC_RELIABLE_ACK = 0x134;
static constexpr size_t CLC_RELIABLE_CMDS = 0x138;
static constexpr size_t CLC_RELIABLE_CMD_SIZE = 1024;
static constexpr int32_t CLC_RELIABLE_CMD_MASK = 255;
static constexpr int32_t RELIABLE_ROOM = 253;
static constexpr char LOAD_TIP_DVAR[] = "didyouknow";
static constexpr size_t CLIENT_ACTIVE_SIZE = 36992;
static constexpr size_t CLIENT_SNAPSHOT_BUFFERS = 36856;
static constexpr size_t CLIENT_SNAPSHOT_BUFFERS_SIZE = 96;
static constexpr int32_t MAX_LOCAL_CLIENTS = 2;
static const char* const PURE_COMMANDS[] = { "ffcs", "cp" };

static const char* const PARTY_COMMANDS[] = {
    "set onlinegame 1\n",
    "xstartprivateparty\n",
    "set xblive_privatematch 1\n",
};

enum join_phase_t : int
{
    JOIN_IDLE,
    JOIN_QUERYING,
    JOIN_PREPARE,
    JOIN_SETTLE,
    JOIN_CONNECT,
    JOIN_START,
    JOIN_ACTIVE,
};

using connect_and_preload_t = void (*)(int client, void* session, const char* map, const char* gametype, h1_netadr_t address);

static constexpr size_t SESSION_SIZE = 256;
alignas(16) static uint8_t g_session[SESSION_SIZE] = {};
using activate_loadout_t = void (*)(uint32_t client);

static uintptr_t g_base = 0;
static void* CL_WritePacket_s = nullptr;
static void* Live_ActivateLoadout_s = nullptr;
static void* CL_GetConfigString_s = nullptr;
static void* CL_UpdateActiveLocalClients_s = nullptr;
static void* CG_SetupLocalClientSlots_s = nullptr;
static void* CL_AllocateConnections_s = nullptr;
static bool g_active_reported = false;
static void* StringTable_SetDvarFromRandomRow_s = nullptr;
static h1_netadr_t g_peer = {};
static volatile int g_phase = JOIN_IDLE;
static net_adr_t g_target = {};
static char g_address[32];
static const char* volatile g_blocked_popup = nullptr;
static char g_map[64];
static char g_gametype[32];
static char g_motd[192];
static ScePthread g_query_thread;
static char g_last_address[32] = {};
static char g_password[64] = {};
static volatile bool g_reconnect = false;
static bool g_identity_tried = false;
static bool g_was_connected = false;
static int g_waited = 0;
static int g_settle = 0;
static int32_t g_last_state = -1;
static uint32_t g_pure_for = 0;

static int32_t connection_state()
{
    return *(const int32_t*)(g_base + h1_addr::net::clientConnectionState);
}

static void open_identity()
{
    if (g_identity_tried && identity_ready(IDENTITY_SLOT))
        return;

    g_identity_tried = true;

    char path[256];
    const uint32_t user = h1_user_id();
    const bool keyed = (user && identity_user_path(user, path, sizeof(path)) && identity_open(IDENTITY_SLOT, path, nullptr)) || identity_init();

    if (!keyed)
        printf("[join] identity could not be opened\n");
}

static void* query(void*)
{
    server_list_t* const list = serverlist_find(server_profile(game::H1));
    server_list_t* const hmw_list = serverlist_find(server_profile(game::H1, 1));
    server_entry_t entry;
    bool hmw = false;

    memset(&entry, 0, sizeof(entry));

    if (!list || !serverlist_query(list, g_address, &entry, QUERY_TIMEOUT_MS) || !entry.map_name[0])
        hmw = hmw_list && serverlist_query(hmw_list, g_address, &entry, QUERY_TIMEOUT_MS) && entry.map_name[0];

    if (!hmw && !entry.map_name[0])
    {
        printf("[join] %s did not answer, not joining\n", g_address);
        console_reply("connect", "%s did not answer", g_address);
        g_phase = JOIN_IDLE;
        return nullptr;
    }

    if (hmw || entry.mod_name[0])
    {
        printf("[join] %s is %s, not joining\n", g_address, hmw ? "a Horizon MW server" : "running a PC mod");
        console_reply("connect", "%s", hmw ? "Horizon Modern Warfare servers are not supported yet" : "PC mods are not supported yet");
        g_blocked_popup = hmw ? "codx_hmw_popmenu" : "codx_pc_mod_popmenu";
        g_phase = JOIN_IDLE;
        return nullptr;
    }

    str_copy(g_map, sizeof(g_map), entry.map_name);
    str_copy(g_gametype, sizeof(g_gametype), entry.game_type);
    str_copy(g_motd, sizeof(g_motd), entry.motd);
    printf("[join] %s is \"%s\" on %s %s, %d/%d players\n", g_address, entry.host_name, g_map, g_gametype, entry.clients, entry.max_clients);
    console_reply("connect", "joining %s (%s %s)", g_address, g_map, g_gametype);

    __sync_synchronize();
    g_phase = JOIN_PREPARE;
    return nullptr;
}

bool h1_join_start(const char* address)
{
    if (g_phase != JOIN_IDLE)
    {
        console_error("connect", "a join is already running");
        return false;
    }

    net_adr_t target;

    if (!net_adr_parse(address, &target, DEFAULT_PORT))
    {
        console_error("connect", "\"%s\" is not an address", address);
        return false;
    }

    g_target = target;
    str_copy(g_address, sizeof(g_address), net_adr_text(target).text);
    str_copy(g_last_address, sizeof(g_last_address), g_address);
    g_motd[0] = 0;

    g_phase = JOIN_QUERYING;

    if (!thread_start(&g_query_thread, query, "CoD-x join", QUERY_STACK, true))
    {
        printf("[join] the lookup thread could not start\n");
        g_phase = JOIN_IDLE;
        return false;
    }

    return true;
}

void h1_join_password_set(const char* password)
{
    str_copy(g_password, sizeof(g_password), password ? password : "");
}

const char* h1_join_password()
{
    return g_password;
}

const char* h1_join_last_address()
{
    return g_last_address;
}

void h1_join_reconnect()
{
    if (connection_state())
    {
        iw_cbuf_add("disconnect\n");
        g_reconnect = true;
        return;
    }

    h1_join_start(g_last_address);
}

void h1_browser_connect(const char* address, const char* password)
{
    h1_join_password_set(password);
    h1_join_start(address);
}

static void prepare()
{
    open_identity();

    for (const char* command : PARTY_COMMANDS)
        iw_cbuf_add(command);

    g_settle = 0;
    g_phase = JOIN_SETTLE;
}

static void finish(const char* why)
{
    h1_netfields_pc(false);
    h1_netconst_pc(false, nullptr);
    h1_wire_close();
    g_pure_for = 0;
    g_phase = JOIN_IDLE;
    printf("[join] %s %s\n", g_address, why);
}

static void connect_now()
{
    printf("[join] connecting to %s (%s %s)\n", g_address, g_map, g_gametype);
    ((void (*)())(g_base + h1_addr::net::SV_KillLocalServer))();

    if (!h1_wire_open(g_target, &g_peer))
    {
        printf("[join] the join socket could not be opened\n");
        g_phase = JOIN_IDLE;
        return;
    }

    if (!h1_netfields_pc(true))
    {
        finish("could not be joined, the PC server patches failed");
        return;
    }

    h1_netconst_pc(true, g_map);
    g_was_connected = false;
    g_active_reported = false;
    g_waited = 0;
    g_last_state = -1;
    g_phase = JOIN_ACTIVE;

    memset(g_session, 0, sizeof(g_session));
    ((connect_and_preload_t)(g_base + h1_addr::net::CL_ConnectAndPreloadMap))(0, g_session, g_map, g_gametype, g_peer);
    printf("[join] connect started, state %d\n", connection_state());
}

void h1_join_party_tick()
{
    if (g_phase == JOIN_START)
        connect_now();
}

static void watch_connection()
{
    const int32_t state = connection_state();

    if (state != g_last_state)
    {
        printf("[join] connection state %d -> %d\n", g_last_state, state);
        g_last_state = state;
    }

    if (state)
    {
        g_was_connected = true;
        return;
    }

    if (!g_was_connected && ++g_waited < FRAMES_BEFORE_GIVING_UP)
        return;

    finish(g_was_connected ? "connection ended" : "never started connecting");
}

static constexpr char MAXPACKETS_DVAR[] = "cl_maxpackets";
static constexpr int32_t MAXPACKETS = 1000;
static bool g_maxpackets_set = false;

static void raise_maxpackets()
{
    if (g_maxpackets_set)
        return;

    const uintptr_t dvar = iw_dvar_find(MAXPACKETS_DVAR);

    if (!dvar || *(const int8_t*)(dvar + iw_dvar_type_at()) != IW_DVAR_INT)
        return;

    *(int32_t*)(dvar + IW_DVAR_DOMAIN_MAX) = MAXPACKETS;

    for (const size_t slot : { IW_DVAR_CURRENT, IW_DVAR_LATCHED, IW_DVAR_RESET })
        *(int32_t*)(dvar + slot) = MAXPACKETS;

    g_maxpackets_set = true;
}

static int g_pc_server_published = 0;
static char g_private_before[8] = "";

static void publish_pc_server()
{
    const int on = g_phase == JOIN_ACTIVE ? 1 : 0;

    if (on == g_pc_server_published)
        return;

    g_pc_server_published = on;

    if (on)
    {
        const uintptr_t dvar = iw_dvar_find("xblive_privatematch");

        if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, g_private_before, sizeof(g_private_before)))
            g_private_before[0] = 0;

        iw_cbuf_add("set codx_pc_server 1; set xblive_privatematch 0\n");
        return;
    }

    char command[96];

    snprintf(command, sizeof(command), "set codx_pc_server 0; set xblive_privatematch %s\n", g_private_before[0] ? g_private_before : "0");
    iw_cbuf_add(command);
}

void h1_join_frame()
{
    if (!iw_console_ready())
        return;

    raise_maxpackets();
    publish_pc_server();

    if (const char* const popup = g_blocked_popup)
    {
        g_blocked_popup = nullptr;
        h1_lui_open(popup);
    }

    if (g_reconnect && g_phase == JOIN_IDLE && !connection_state())
    {
        g_reconnect = false;
        h1_join_start(g_last_address);
    }

    switch (g_phase)
    {
    case JOIN_PREPARE:
        prepare();
        break;

    case JOIN_SETTLE:
        if (++g_settle >= FRAMES_TO_SETTLE)
            g_phase = JOIN_CONNECT;
        break;

    case JOIN_CONNECT:
        g_phase = JOIN_START;
        break;

    case JOIN_ACTIVE:
        watch_connection();
        break;

    default:
        break;
    }
}

static void announce_pure()
{
    const uintptr_t active = *(const uintptr_t*)(g_base + h1_addr::net::clientActives);
    const uintptr_t connection = *(const uintptr_t*)(g_base + h1_addr::net::clientConnections);

    if (!active || !connection)
        return;

    const uint32_t server_id = *(const uint32_t*)(active + CLIENT_ACTIVE_SERVERID);

    if (!server_id || server_id == g_pure_for)
        return;

    volatile int32_t* const sequence = (volatile int32_t*)(connection + CLC_RELIABLE_SEQ);
    const int32_t acknowledged = *(const int32_t*)(connection + CLC_RELIABLE_ACK);

    if (*sequence - acknowledged > RELIABLE_ROOM)
        return;

    g_pure_for = server_id;

    for (const char* name : PURE_COMMANDS)
    {
        const int32_t next = *sequence + 1;
        char* const slot = (char*)(connection + CLC_RELIABLE_CMDS + (uintptr_t)(next & CLC_RELIABLE_CMD_MASK) * CLC_RELIABLE_CMD_SIZE);

        snprintf(slot, CLC_RELIABLE_CMD_SIZE, "%s %u", name, server_id);
        *sequence = next;
    }

    printf("[join] told the server our files match (server id %u)\n", server_id);
}

static uint64_t CL_WritePacket_d(HOOK_ARGS)
{
    if (g_phase == JOIN_ACTIVE && (int32_t)a1 == 0)
    {
        if (connection_state() >= STATE_CONNECTED)
            announce_pure();
        else
            g_pure_for = 0;
    }

    return ((hook_passthrough_t)CL_WritePacket_s)(HOOK_FORWARD);
}

static void Live_ActivateLoadout_d(uint32_t client)
{
    if (g_phase == JOIN_ACTIVE && client == 0 && connection_state() == STATE_STATS)
        return;

    ((activate_loadout_t)Live_ActivateLoadout_s)(client);
}

static const char* CL_GetConfigString_d(uint32_t index)
{
    const char* const text = ((const char* (*)(uint32_t))CL_GetConfigString_s)(index);

    return text || g_phase != JOIN_ACTIVE ? text : "";
}

static void keep_local_client_active()
{
    uint8_t* const first = (uint8_t*)(g_base + h1_addr::net::clientUIActives);
    const uint8_t* const second = first + CLIENT_UI_STRIDE;

    if (g_phase != JOIN_ACTIVE || *first || *second)
        return;

    *first = 1;

    if (!g_active_reported)
    {
        g_active_reported = true;
        printf("[join] no local client was marked active during the load, the first one was\n");
    }
}

static uint64_t CL_UpdateActiveLocalClients_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)CL_UpdateActiveLocalClients_s)(HOOK_FORWARD);

    keep_local_client_active();
    return result;
}

static uint64_t CL_AllocateConnections_d(HOOK_ARGS)
{
    keep_local_client_active();
    return ((hook_passthrough_t)CL_AllocateConnections_s)(HOOK_FORWARD);
}

static uint64_t CG_SetupLocalClientSlots_d(HOOK_ARGS)
{
    keep_local_client_active();
    return ((hook_passthrough_t)CG_SetupLocalClientSlots_s)(HOOK_FORWARD);
}

static uintptr_t connect_active_check(hook_context_t* context)
{
    (void)context;

    if (g_phase != JOIN_ACTIVE)
        return 0;

    if (!*(const uintptr_t*)(g_base + h1_addr::net::clientConnections))
    {
        printf("[join] the client connection was not set up, CoD-x set it up\n");
        ((void (*)(int))(g_base + h1_addr::net::CL_AllocateConnections))(1);
    }

    if (*(const uintptr_t*)(g_base + h1_addr::net::clientConnections))
        *(uint8_t*)(g_base + h1_addr::net::clientUIActives) = 1;

    return 0;
}

static void StringTable_SetDvarFromRandomRow_d(const char* table, uint32_t column, const char* dvar)
{
    if (g_phase >= JOIN_PREPARE && g_motd[0] && dvar && !strcmp(dvar, LOAD_TIP_DVAR))
    {
        h1_dvar_set_string(dvar, g_motd);
        return;
    }

    ((void (*)(const char*, uint32_t, const char*))StringTable_SetDvarFromRandomRow_s)(table, column, dvar);
}

static uintptr_t release_snapshot_buffers(hook_context_t* context)
{
    (void)context;

    const uintptr_t clients = *(const uintptr_t*)(g_base + h1_addr::net::clientActives);
    const int32_t count = *(const int32_t*)(g_base + h1_addr::net::localClientCount);

    if (!clients || count <= 0)
        return 0;

    for (int32_t i = 0; i < count && i < MAX_LOCAL_CLIENTS; ++i)
        memset((void*)(clients + (size_t)i * CLIENT_ACTIVE_SIZE + CLIENT_SNAPSHOT_BUFFERS), 0, CLIENT_SNAPSHOT_BUFFERS_SIZE);

    return 0;
}

bool h1_join_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool wire = h1_wire_install() && h1_netfields_install() && h1_netconst_install();
    const bool hosting = h1_host_install() && h1_serve_install();
    const bool pure = HOOK(CL_WritePacket, g_base + h1_addr::net::CL_WritePacket);
    const bool loadout = HOOK(Live_ActivateLoadout, g_base + h1_addr::net::Live_ActivateLoadout);

    if (!HOOK(CL_GetConfigString, g_base + h1_addr::net::CL_GetConfigString))
        printf("[join] the config string lookup could not be hooked, a missing net constant string will crash the load\n");

    if (!HOOK(CL_UpdateActiveLocalClients, g_base + h1_addr::net::CL_UpdateActiveLocalClients) || !HOOK(CG_SetupLocalClientSlots, g_base + h1_addr::net::CG_SetupLocalClientSlots) || !HOOK(CL_AllocateConnections, g_base + h1_addr::net::CL_AllocateConnections))
        printf("[join] the local client hooks could not be installed, PC map loads may crash\n");

    if (!hook_mid("CL_ConnectAndPreloadMap_activeCheck", g_base + h1_addr::net::CL_ConnectAndPreloadMap_activeCheck, connect_active_check))
        printf("[join] the connect hook could not be installed, PC joins will not start\n");

    if (!hook_mid("Com_Restart_freeServerHunkUser", g_base + h1_addr::net::Com_Restart_freeServerHunkUser, release_snapshot_buffers))
        printf("[join] the map change hook could not be installed, a server map rotation can crash\n");

    const bool motd = HOOK(StringTable_SetDvarFromRandomRow, g_base + h1_addr::net::StringTable_SetDvarFromRandomRow);

    if (wire && pure && loadout && motd)
        printf("[join] PC server joins on\n");
    else
        printf("[join] PC server joins: wire %s, pure %s, loadout skip %s, load screen message %s\n", wire ? "on" : "FAILED", pure ? "on" : "FAILED", loadout ? "on" : "FAILED", motd ? "on" : "FAILED");

    printf("[join] hosting PCs in a private match %s\n", hosting ? "on" : "FAILED");

    return wire && pure && loadout;
}
