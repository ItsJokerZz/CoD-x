#include "TITLES/H1/includes.hpp"

static constexpr int FRAMES_TO_SETTLE = 60;
static constexpr int FRAMES_BEFORE_GIVING_UP = 600;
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
static constexpr size_t CLIENT_ACTIVE_SIZE = 36992;
static constexpr size_t CLIENT_SNAPSHOT_BUFFERS = 36856;

struct client_field_t
{
    size_t offset;
    size_t size;
};

static constexpr client_field_t CLIENT_HUNK_FIELDS[] = {
    { 0, 20 },
    { 32, 24 },
    { 64, 4 },
    { 72, 12 },
    { 88, 8 },
};

static constexpr size_t MAP_ENTRY_SIZE = 16;
static constexpr size_t MAP_ENTRY_PACK = 12;
static constexpr int MAP_ENTRIES_MAX = 64;
static constexpr uint32_t BASE_GAME_PACKS = 0xC3FFFF;
static constexpr uint32_t INSTALL_PACK_FIRST = 11;
static constexpr uint32_t INSTALL_PACK_LAST = 15;
static constexpr uint32_t PACK_BITS = 32;
static constexpr size_t DLC_ENTRY_SIZE = 156;
static constexpr size_t DLC_ENTRY_MOUNTED = 4;
static constexpr size_t DLC_ENTRY_READY = 24;
static constexpr int DLC_ENTRIES_MAX = 256;
static constexpr char MISSING_MAP_POPUP[] = "codx_missing_map_popmenu";
static constexpr int32_t MAX_LOCAL_CLIENTS = 2;
static const char* const PURE_COMMANDS[] = { "ffcs", "cp" };

static const char* const PARTY_COMMANDS[] = {
    "set onlinegame 1\n",
    "xstartprivateparty\n",
    "set xblive_privatematch 1\n",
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
static void* StringTable_SetDvarFromRandomRow_s = nullptr;
static h1_netadr_t g_peer = {};
static const char* volatile g_blocked_popup = nullptr;
static bool g_was_connected = false;
static int g_waited = 0;
static int g_settle = 0;
static uint32_t g_pure_for = 0;

int32_t h1_connection_state()
{
    return *(const int32_t*)(g_base + h1_addr::net::clientConnectionState);
}

bool h1_join_refused(bool other_client, const char* mod)
{
    if (!other_client && !mod[0])
        return false;

    log_info("connect", "%s", other_client ? "Horizon Modern Warfare servers are not supported yet" : "Servers that need a mod are not supported yet");
    g_blocked_popup = other_client ? "codx_hmw_popmenu" : "codx_pc_mod_popmenu";
    return true;
}

static bool dlc_mounted(uint32_t pack)
{
    int32_t count = *(const int32_t*)(g_base + h1_addr::content::contentDlcCount);

    if (count > DLC_ENTRIES_MAX)
        count = DLC_ENTRIES_MAX;

    for (int32_t i = 0; i < count; ++i)
    {
        const uintptr_t entry = g_base + h1_addr::content::contentDlcTable + (size_t)i * DLC_ENTRY_SIZE;

        if (*(const uint32_t*)entry == pack && *(const uint8_t*)(entry + DLC_ENTRY_MOUNTED) && *(const int32_t*)(entry + DLC_ENTRY_READY))
            return true;
    }

    return false;
}

static bool map_installed(const char* map)
{
    for (int i = 0; i < MAP_ENTRIES_MAX; ++i)
    {
        const uintptr_t entry = g_base + h1_addr::content::mapTable + (size_t)i * MAP_ENTRY_SIZE;
        const char* const name = *(const char* const*)entry;

        if (!name || !*name)
            break;

        if (strcasecmp(name, map))
            continue;

        const uint32_t pack = *(const uint32_t*)(entry + MAP_ENTRY_PACK);

        if (pack >= INSTALL_PACK_FIRST && pack <= INSTALL_PACK_LAST)
        {
            if (!((bool (*)())(g_base + h1_addr::content::Content_IsInstallComplete))())
                return false;
        }
        else if (pack < PACK_BITS && ((BASE_GAME_PACKS >> pack) & 1))
        {
            return true;
        }

        return dlc_mounted(pack);
    }

    return true;
}

static void prepare()
{
    if (!map_installed(g_join.map))
    {
        const console_reply_t reply;

        log_info("connect", "Map %s is not installed", g_join.map);
        h1_lui_open(MISSING_MAP_POPUP);
        g_join.phase = IW_JOIN_IDLE;
        return;
    }

    iw_join_open_identity();

    for (const char* command : PARTY_COMMANDS)
        iw_cbuf_add(command);

    g_settle = 0;
    g_join.phase = IW_JOIN_SETTLE;
}

static void finish(bool was_connected)
{
    h1_netfields_pc(false);
    h1_netconst_pc(false, nullptr);
    h1_wire_close();
    g_pure_for = 0;
    g_join.phase = IW_JOIN_IDLE;
    iw_join_ended(was_connected);
}

static void connect_now()
{
    ((void (*)())(g_base + h1_addr::net::SV_KillLocalServer))();

    if (!h1_wire_open(g_join.target, &g_peer))
    {
        output_connect_failed();
        g_join.phase = IW_JOIN_IDLE;
        return;
    }

    if (!h1_netfields_pc(true))
    {
        finish(false);
        return;
    }

    h1_netconst_pc(true, g_join.map);
    g_was_connected = false;
    g_waited = 0;
    g_join.phase = IW_JOIN_ACTIVE;

    memset(g_session, 0, sizeof(g_session));
    ((connect_and_preload_t)(g_base + h1_addr::net::CL_ConnectAndPreloadMap))(0, g_session, g_join.map, g_join.gametype, g_peer);
}

void h1_join_party_tick()
{
    if (g_join.phase == IW_JOIN_START)
        connect_now();
}

static void watch_connection()
{
    if (h1_connection_state())
    {
        g_was_connected = true;
        return;
    }

    if (!g_was_connected && ++g_waited < FRAMES_BEFORE_GIVING_UP)
        return;

    finish(g_was_connected);
}

static int g_pc_server_published = 0;
static char g_private_before[8] = "";

static void publish_pc_server()
{
    const int on = g_join.phase == IW_JOIN_ACTIVE ? 1 : 0;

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

    iw_join_raise_packets();
    publish_pc_server();

    if (const char* const popup = g_blocked_popup)
    {
        g_blocked_popup = nullptr;
        h1_lui_open(popup);
    }

    iw_join_frame();

    switch (g_join.phase)
    {
    case IW_JOIN_PREPARE:
        prepare();
        break;

    case IW_JOIN_SETTLE:
        if (++g_settle >= FRAMES_TO_SETTLE)
            g_join.phase = IW_JOIN_CONNECT;
        break;

    case IW_JOIN_CONNECT:
        g_join.phase = IW_JOIN_START;
        break;

    case IW_JOIN_ACTIVE:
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
}

static uint64_t CL_WritePacket_d(HOOK_ARGS)
{
    if (g_join.phase == IW_JOIN_ACTIVE && (int32_t)a1 == 0)
    {
        if (h1_connection_state() >= STATE_CONNECTED)
            announce_pure();
        else
            g_pure_for = 0;
    }

    return ((hook_passthrough_t)CL_WritePacket_s)(HOOK_FORWARD);
}

static void Live_ActivateLoadout_d(uint32_t client)
{
    if (g_join.phase == IW_JOIN_ACTIVE && client == 0 && h1_connection_state() == STATE_STATS)
        return;

    ((activate_loadout_t)Live_ActivateLoadout_s)(client);
}

static const char* CL_GetConfigString_d(uint32_t index)
{
    const char* const text = ((const char* (*)(uint32_t))CL_GetConfigString_s)(index);

    return text || g_join.phase != IW_JOIN_ACTIVE ? text : "";
}

static void keep_local_client_active()
{
    uint8_t* const first = (uint8_t*)(g_base + h1_addr::net::clientUIActives);
    const uint8_t* const second = first + CLIENT_UI_STRIDE;

    if (g_join.phase != IW_JOIN_ACTIVE || *first || *second)
        return;

    *first = 1;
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

    if (g_join.phase != IW_JOIN_ACTIVE)
        return 0;

    if (!*(const uintptr_t*)(g_base + h1_addr::net::clientConnections))
        ((void (*)(int))(g_base + h1_addr::net::CL_AllocateConnections))(1);

    if (*(const uintptr_t*)(g_base + h1_addr::net::clientConnections))
        *(uint8_t*)(g_base + h1_addr::net::clientUIActives) = 1;

    return 0;
}

static void StringTable_SetDvarFromRandomRow_d(const char* table, uint32_t column, const char* dvar)
{
    if (const char* const tip = iw_join_load_tip(dvar, IW_JOIN_PREPARE))
    {
        h1_dvar_set_string(dvar, tip);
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
        for (const client_field_t& field : CLIENT_HUNK_FIELDS)
            memset((void*)(clients + (size_t)i * CLIENT_ACTIVE_SIZE + CLIENT_SNAPSHOT_BUFFERS + field.offset), 0, field.size);

    return 0;
}

bool h1_join_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool wire = h1_wire_install() && h1_netfields_install() && h1_netconst_install();
    const bool hosting = h1_host_install() && h1_serve_install();
    const bool pure = HOOK(CL_WritePacket, g_base + h1_addr::net::CL_WritePacket);
    const bool loadout = HOOK(Live_ActivateLoadout, g_base + h1_addr::net::Live_ActivateLoadout);

    const bool strings = HOOK(CL_GetConfigString, g_base + h1_addr::net::CL_GetConfigString);
    const bool clients = HOOK(CL_UpdateActiveLocalClients, g_base + h1_addr::net::CL_UpdateActiveLocalClients) && HOOK(CG_SetupLocalClientSlots, g_base + h1_addr::net::CG_SetupLocalClientSlots) && HOOK(CL_AllocateConnections, g_base + h1_addr::net::CL_AllocateConnections);
    const bool active = hook_mid("CL_ConnectAndPreloadMap_activeCheck", g_base + h1_addr::net::CL_ConnectAndPreloadMap_activeCheck, connect_active_check);
    const bool rotation = hook_mid("Com_Restart_freeServerHunkUser", g_base + h1_addr::net::Com_Restart_freeServerHunkUser, release_snapshot_buffers);
    const bool motd = HOOK(StringTable_SetDvarFromRandomRow, g_base + h1_addr::net::StringTable_SetDvarFromRandomRow);

    if (!wire || !pure || !loadout || !motd || !strings || !clients || !active)
        log_warning("connect", "joining PC servers may not work, some game functions could not be hooked");

    if (!rotation)
        log_warning("connect", "a server's map change can crash, the map change could not be hooked");

    if (!hosting)
        log_warning("connect", "PC players may not be able to join your matches, some game functions could not be hooked");

    return wire && pure && loadout;
}
