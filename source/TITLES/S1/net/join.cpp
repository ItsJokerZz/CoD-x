#include "TITLES/S1/includes.hpp"

static constexpr uint32_t VEHICLE_SLOTS = 64;
static constexpr int VEHICLE_CONFIGSTRINGS = 0x8D9;
static constexpr int VEHICLE_ASSET_TYPE = 0x36;
static constexpr size_t VEHICLE_STAND_IN_SIZE = 0x2000;
static constexpr size_t VEHICLE_INDEX = 4;
static constexpr uint32_t CONFIGSTRING_COUNT = 0x1463;
static constexpr uintptr_t CONFIGSTRING_OFFSETS = 0x41E18;
static constexpr uintptr_t CONFIGSTRING_DATA = 0x46FA4;
static constexpr uintptr_t CONFIGSTRING_USED = 0x56FA4;
static constexpr size_t CONFIGSTRING_DATA_MAX = 0x10001;
static constexpr uint8_t CONFIG_TYPE_PLAIN = 0xFF;
static constexpr uint16_t DEFAULT_PORT = 27016;
static constexpr unsigned QUERY_TIMEOUT_MS = 3000;
static constexpr size_t QUERY_STACK = 64 * 1024;
static constexpr size_t SESSION_SIZE = 256;
static constexpr int32_t NETADR_IP = 3;
static constexpr size_t NETADR_SIZE = 20;
static constexpr size_t NETADR_TYPE = 0;
static constexpr size_t NETADR_ADDRESS = 4;
static constexpr size_t NETADR_PORT = 8;
static constexpr size_t NETADR_HANDLE = 16;
static constexpr size_t CLIENT_UI_CONNECTION_STATE = 112;
static constexpr int MODE_CORE = 1;
static constexpr int MODE_ZOMBIES = 5;
static constexpr int FRAMES_AFTER_LOBBY = 3;
static constexpr int FRAMES_PER_LOBBY_KILL = 30;
static constexpr char VLOBBY_ZONE[] = "mp_vlobby_room";
static constexpr int FRAMES_BEFORE_GIVING_UP = 600;
static constexpr int IDENTITY_SLOT = 0;
static constexpr char ZOMBIES_GAMETYPE[] = "zombies";
static constexpr char LOAD_TIP_DVAR[] = "didyouknow";

static constexpr int32_t STATE_CONNECTED = 5;
static constexpr size_t CLIENT_ACTIVE_SERVERID = 21024;
static constexpr size_t CLIENT_ACTIVE_NEW_SNAPSHOTS = 21020;
static constexpr int32_t STATE_PRIMED = 10;
static constexpr size_t CLC_RELIABLE_SEQ = 304;
static constexpr size_t CLC_RELIABLE_ACK = 308;
static constexpr size_t CLC_RELIABLE_CMDS = 312;
static constexpr size_t CLC_RELIABLE_CMD_SIZE = 1024;
static constexpr int32_t CLC_RELIABLE_CMD_MASK = 127;
static const char* const PURE_COMMANDS[] = { "ffcs", "cp" };
static constexpr int RETIRE_AFTER_SENDS = 3;
static constexpr size_t PACKET_COMMAND_BYTES = 0x401;
static constexpr size_t COMMAND_OVERHEAD = 6;
static constexpr uint8_t CHECKSUM_SKIP[] = { 0xEB };
static constexpr uint8_t CHECKSUM_CHECK[] = { 0x74 };
static constexpr uint8_t FRAGMENT_SIZE_PC[] = { 0xDE };
static constexpr uint8_t FRAGMENT_SIZE_CONSOLE[] = { 0xDF };

static const uintptr_t FRAGMENT_SITES[] = {
    s1_addr::net::Netchan_fragmentSize1, s1_addr::net::Netchan_fragmentSize2, s1_addr::net::Netchan_fragmentSize3,
    s1_addr::net::Netchan_fragmentSize4, s1_addr::net::Netchan_fragmentSize5, s1_addr::net::Netchan_fragmentSize6,
};

static const char* const PARTY_COMMANDS[] = {
    "onlinegame 1\n",
    "xstartprivateparty\n",
    "xblive_privatematch 1\n",
    "startentitlements\n",
};

enum join_phase_t : int
{
    JOIN_IDLE,
    JOIN_QUERYING,
    JOIN_PREPARE,
    JOIN_SETTLE,
    JOIN_CONNECT,
    JOIN_ACTIVE,
};

using connect_from_party_t = void (*)(int64_t client, void* session, const char* map, const char* gametype, int64_t unused1, int64_t unused2, uint64_t address_low, uint64_t address_high, int32_t handle);
using open_ip_t = void (*)();
using cbuf_add_text_t = void (*)(int client, const char* text);
using vlobby_kill_t = void (*)();
using random_row_t = void (*)(const char* table, uint32_t column, const char* dvar);
using set_string_t = void (*)(const char* dvar, const char* value);
using check_activation_t = uint64_t (*)(int client);
using db_finished_t = bool (*)();
using stream_ready_t = uint64_t (*)();

static uintptr_t g_base = 0;
static void* StringTable_SetDvarFromRandomRow_s = nullptr;
static void* CL_SyncDataPending_s = nullptr;
static void* NetConstStrings_Mismatch_s = nullptr;
using get_configstring_t = const char* (*)(int);
using vehicle_find_t = uintptr_t (*)(int, const char*, int);
static uint32_t g_pure_for = 0;
static int32_t g_sequence_history[RETIRE_AFTER_SENDS];
static int g_history_frames = 0;
static void* CL_GamestateDone_s = nullptr;
static void* CL_WritePacket_s = nullptr;
static void* CL_CheckActivation_s = nullptr;
static void* R_StreamReadyForActivation_s = nullptr;
static uint64_t g_stream_wait_from = 0;
static constexpr uint64_t STREAM_WAIT_MAX_MS = 2000;
static constexpr uint64_t MICROSECONDS_PER_MS = 1000;

static volatile int g_phase = JOIN_IDLE;
static net_adr_t g_target = {};
static char g_address[32];
static char g_map[64];
static char g_gametype[32];
static char g_motd[192];
static uint8_t g_session[SESSION_SIZE];
static bool g_was_connected = false;
static int g_waited = 0;
static int g_settle = 0;
static int g_lobby_wait = 0;
static ScePthread g_query_thread;
static char g_last_address[32] = {};
static char g_password[64] = {};
static volatile bool g_reconnect = false;
static bool g_identity_tried = false;

static void add_text(const char* text)
{
    ((cbuf_add_text_t)(g_base + s1_addr::console::Cbuf_AddText))(0, text);
}

static int32_t connection_state()
{
    return *(const int32_t*)(g_base + s1_addr::vlobby::clientUIActives + CLIENT_UI_CONNECTION_STATE);
}

static bool vlobby_running()
{
    return *(const uint16_t*)(g_base + s1_addr::vlobby::vlobbyFlags + 1) != 0;
}

static void open_identity()
{
    if (g_identity_tried && identity_ready(IDENTITY_SLOT))
        return;

    g_identity_tried = true;

    char path[256];
    const uint32_t user = s1_user_id();
    const bool keyed = (user && identity_user_path(user, path, sizeof(path)) && identity_open(IDENTITY_SLOT, path, nullptr)) || identity_init();

    if (!keyed)
        printf("[join] identity could not be opened, the connect goes out unsigned\n");
}

bool s1_join_target(net_adr_t* out)
{
    if (g_phase < JOIN_CONNECT)
        return false;

    if (out)
        *out = g_target;

    return true;
}

static void* query(void*)
{
    server_list_t* const list = serverlist_find(server_profile(game::S1));
    server_entry_t entry;

    if (!list || !serverlist_query(list, g_address, &entry, QUERY_TIMEOUT_MS) || !entry.map_name[0])
    {
        printf("[join] %s did not answer, not joining\n", g_address);
        console_reply("connect", "%s did not answer", g_address);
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

bool s1_join_start(const char* address)
{
    if (g_phase != JOIN_IDLE && g_phase != JOIN_ACTIVE)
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
    g_motd[0] = 0;
    str_copy(g_address, sizeof(g_address), net_adr_text(target).text);
    str_copy(g_last_address, sizeof(g_last_address), g_address);
    g_phase = JOIN_QUERYING;

    if (!thread_start(&g_query_thread, query, "CoD-x join", QUERY_STACK, true))
    {
        printf("[join] the lookup thread could not start\n");
        g_phase = JOIN_IDLE;
        return false;
    }

    return true;
}

void s1_join_password_set(const char* password)
{
    str_copy(g_password, sizeof(g_password), password ? password : "");
}

const char* s1_join_password()
{
    return g_password;
}

const char* s1_join_last_address()
{
    return g_last_address;
}

void s1_join_reconnect()
{
    if (connection_state())
    {
        add_text("disconnect\n");
        g_reconnect = true;
        return;
    }

    s1_join_start(g_last_address);
}

static void prepare()
{
    open_identity();

    const int wanted = !strcmp(g_gametype, ZOMBIES_GAMETYPE) ? MODE_ZOMBIES : MODE_CORE;

    if (s1_mode_current() != wanted)
    {
        printf("[join] switching to %s for %s\n", wanted == MODE_ZOMBIES ? "Exo Zombies" : "Multiplayer", g_gametype);
        s1_mode_switch(wanted);
    }
    else if (vlobby_running())
        ((vlobby_kill_t)(g_base + s1_addr::vlobby::VirtualLobby_Kill))();

    for (const char* command : PARTY_COMMANDS)
        add_text(command);

    g_settle = 0;
    g_lobby_wait = 0;
    g_phase = JOIN_SETTLE;
}

static void pc_wire(bool on)
{
    s1_wire_huffman(!on);
    s1_netfields_pc(!on);
    s1_omnvars_pc(!on);
    s1_netconst_pc(!on);
    s1_events_pc(!on);
    s1_usercmd_pc(!on);
    add_text(on ? "set force_ranking 0\n" : "set force_ranking 1\n");

    bool patched = patch_code(g_base + s1_addr::net::CG_Init_mapChecksumJz, on ? CHECKSUM_CHECK : CHECKSUM_SKIP, 1);

    for (uintptr_t site : FRAGMENT_SITES)
        patched = patch_code(g_base + site, on ? FRAGMENT_SIZE_CONSOLE : FRAGMENT_SIZE_PC, 1) && patched;

    patched = patch_code(g_base + s1_addr::net::CL_ParseGamestate_checksumJz, on ? CHECKSUM_CHECK : CHECKSUM_SKIP, 1) && patched;

    if (!patched)
        printf("[join] the PC server patches could not be %s\n", on ? "undone" : "applied");
}

static void connect_now()
{
    pc_wire(false);
    ((open_ip_t)(g_base + s1_addr::net::NET_OpenIPIfClosed))();

    uint8_t address[24] = {};

    *(int32_t*)(address + NETADR_TYPE) = NETADR_IP;
    memcpy(address + NETADR_ADDRESS, g_target.ip, sizeof(g_target.ip));
    *(uint16_t*)(address + NETADR_PORT) = sceNetHtons(g_target.port);
    *(int32_t*)(address + NETADR_HANDLE) = *(const int32_t*)(g_base + s1_addr::net::netadr_noHandle);

    memset(g_session, 0, sizeof(g_session));
    g_was_connected = false;
    g_waited = 0;
    g_phase = JOIN_ACTIVE;

    printf("[join] connecting to %s (%s %s)\n", g_address, g_map, g_gametype);

    static_assert(NETADR_SIZE <= sizeof(address), "netadr fits");

    ((connect_from_party_t)(g_base + s1_addr::net::CL_ConnectFromParty))(0, g_session, g_map, g_gametype, 0, 0, *(const uint64_t*)address, *(const uint64_t*)(address + 8), *(const int32_t*)(address + 16));
}

static void announce_pure()
{
    const uintptr_t active = *(const uintptr_t*)(g_base + s1_addr::net::clientActives);
    const uintptr_t connection = *(const uintptr_t*)(g_base + s1_addr::net::clientConnections);

    if (!active || !connection)
        return;

    const uint32_t server_id = *(const uint32_t*)(active + CLIENT_ACTIVE_SERVERID);

    if (!server_id || server_id == g_pure_for)
        return;

    g_pure_for = server_id;

    volatile int32_t* const sequence = (volatile int32_t*)(connection + CLC_RELIABLE_SEQ);

    for (const char* name : PURE_COMMANDS)
    {
        const int32_t next = *sequence + 1;
        char* const slot = (char*)(connection + CLC_RELIABLE_CMDS + (uintptr_t)(next & CLC_RELIABLE_CMD_MASK) * CLC_RELIABLE_CMD_SIZE);

        snprintf(slot, CLC_RELIABLE_CMD_SIZE, "%s %u", name, server_id);
        *sequence = next;
    }

}

static int32_t last_carried(uintptr_t connection)
{
    const int32_t queued = *(const int32_t*)(connection + CLC_RELIABLE_SEQ);
    int32_t at = *(const int32_t*)(connection + CLC_RELIABLE_ACK);
    size_t bytes = 0;

    while (at < queued && bytes < PACKET_COMMAND_BYTES)
    {
        ++at;
        const char* const command = (const char*)(connection + CLC_RELIABLE_CMDS + (uintptr_t)(at & CLC_RELIABLE_CMD_MASK) * CLC_RELIABLE_CMD_SIZE);

        if (command[0] == 1)
            break;

        bytes += strnlen(command, CLC_RELIABLE_CMD_SIZE) + COMMAND_OVERHEAD;
    }

    return at;
}

static void retire_sent(uintptr_t connection, int32_t carried)
{
    const int32_t sent_before = g_sequence_history[0];

    for (int i = 0; i + 1 < RETIRE_AFTER_SENDS; ++i)
        g_sequence_history[i] = g_sequence_history[i + 1];

    g_sequence_history[RETIRE_AFTER_SENDS - 1] = carried;

    if (g_history_frames < RETIRE_AFTER_SENDS)
    {
        ++g_history_frames;
        return;
    }

    volatile int32_t* const acknowledged = (volatile int32_t*)(connection + CLC_RELIABLE_ACK);

    if (sent_before <= *acknowledged)
        return;

    *acknowledged = sent_before;
}

static uint64_t CL_WritePacket_d(HOOK_ARGS)
{
    const uintptr_t connection = *(const uintptr_t*)(g_base + s1_addr::net::clientConnections);
    const bool ours = g_phase == JOIN_ACTIVE && connection && (int32_t)a1 == 0 && connection_state() >= STATE_CONNECTED;
    const int32_t carried = ours ? last_carried(connection) : 0;
    const uint64_t result = ((hook_passthrough_t)CL_WritePacket_s)(HOOK_FORWARD);

    if (ours)
        retire_sent(connection, carried);

    return result;
}

static void watch_connection()
{
    const int32_t state = connection_state();

    if (state >= STATE_CONNECTED)
        announce_pure();

    if (state)
    {
        g_was_connected = true;
        return;
    }

    if (!g_was_connected && ++g_waited < FRAMES_BEFORE_GIVING_UP)
        return;

    g_pure_for = 0;
    g_history_frames = 0;
    printf("[join] %s %s\n", g_address, g_was_connected ? "connection ended" : "never started connecting");
    pc_wire(true);
    g_phase = JOIN_IDLE;
}

static void fill_vehicles()
{
    uintptr_t* const defs = (uintptr_t*)(g_base + s1_addr::net::cg_vehicleDefs);
    uintptr_t fallback = 0;

    for (uint32_t i = 1; i < VEHICLE_SLOTS && !fallback; ++i)
        fallback = defs[i];

    for (uint32_t i = 1; i < VEHICLE_SLOTS; ++i)
    {
        if (defs[i])
            continue;

        const char* const name = ((get_configstring_t)(g_base + s1_addr::mode::CL_GetConfigString))(VEHICLE_CONFIGSTRINGS + i);

        if (!name || !name[0])
            continue;

        const uintptr_t found = ((vehicle_find_t)(g_base + s1_addr::drawing::DB_FindXAssetHeader))(VEHICLE_ASSET_TYPE, name, 0);
        const uintptr_t used = found ? found : fallback;

        if (!used)
            continue;

        defs[i] = used;
    }
}

alignas(16) static uint8_t g_vehicle_stand_in[VEHICLE_STAND_IN_SIZE] = {};
static bool g_vehicle_stand_in_logged = false;

static uintptr_t CG_GetVehicleDef_d(uintptr_t state)
{
    uintptr_t* const defs = (uintptr_t*)(g_base + s1_addr::net::cg_vehicleDefs);
    const int32_t index = *(const int32_t*)(state + VEHICLE_INDEX);
    const bool valid = index >= 0 && index < (int32_t)VEHICLE_SLOTS;

    if (valid && defs[index])
        return defs[index];

    fill_vehicles();

    if (valid && defs[index])
        return defs[index];

    for (uint32_t i = 0; i < VEHICLE_SLOTS; ++i)
        if (defs[i])
            return defs[i];

    if (!g_vehicle_stand_in_logged)
    {
        g_vehicle_stand_in_logged = true;
        printf("[join] vehicle %d has no definition and none are loaded, an empty one stands in\n", index);
    }

    return (uintptr_t)g_vehicle_stand_in;
}

static bool replace_vehicle_getter()
{
    uint8_t jump[14] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
    const uintptr_t detour = (uintptr_t)&CG_GetVehicleDef_d;

    memcpy(jump + 6, &detour, sizeof(detour));

    return patch_code(g_base + s1_addr::net::CG_GetVehicleDef, jump, sizeof(jump));
}

static constexpr char MAXPACKETS_DVAR[] = "cl_maxpackets";
static constexpr int32_t MAXPACKETS = 1000;
static bool g_maxpackets_set = false;

static constexpr char SNAPSHOT_DVAR[] = "sv_remote_client_snapshot_msec";
static constexpr int32_t SNAPSHOT_MSEC = 33;
static bool g_snapshot_set = false;

static void raise_snapshot_rate()
{
    if (g_snapshot_set)
        return;

    const uintptr_t dvar = iw_dvar_find(SNAPSHOT_DVAR);

    if (!dvar || *(const int8_t*)(dvar + IW_DVAR_TYPE) != IW_DVAR_INT)
        return;

    *(int32_t*)(dvar + IW_DVAR_DOMAIN_MIN) = SNAPSHOT_MSEC;

    for (const size_t slot : { IW_DVAR_CURRENT, IW_DVAR_LATCHED, IW_DVAR_RESET })
        *(int32_t*)(dvar + slot) = SNAPSHOT_MSEC;

    g_snapshot_set = true;
}

static void raise_maxpackets()
{
    if (g_maxpackets_set)
        return;

    const uintptr_t dvar = iw_dvar_find(MAXPACKETS_DVAR);

    if (!dvar || *(const int8_t*)(dvar + IW_DVAR_TYPE) != IW_DVAR_INT)
        return;

    *(int32_t*)(dvar + IW_DVAR_DOMAIN_MAX) = MAXPACKETS;

    for (const size_t slot : { IW_DVAR_CURRENT, IW_DVAR_LATCHED, IW_DVAR_RESET })
        *(int32_t*)(dvar + slot) = MAXPACKETS;

    g_maxpackets_set = true;
}

void s1_join_frame()
{
    if (!iw_console_ready())
        return;

    raise_maxpackets();
    raise_snapshot_rate();

    if (g_reconnect && g_phase == JOIN_IDLE && !connection_state())
    {
        g_reconnect = false;
        s1_join_start(g_last_address);
    }

    switch (g_phase)
    {
    case JOIN_PREPARE:
        prepare();
        break;

    case JOIN_SETTLE:
        if (vlobby_running())
        {
            if (++g_lobby_wait % FRAMES_PER_LOBBY_KILL == 0 && ((bool (*)(const char*, int))(g_base + s1_addr::vlobby::DB_IsZoneLoaded))(VLOBBY_ZONE, 0))
                ((vlobby_kill_t)(g_base + s1_addr::vlobby::VirtualLobby_Kill))();

            g_settle = 0;
        }
        else if (++g_settle >= FRAMES_AFTER_LOBBY)
            g_phase = JOIN_CONNECT;
        break;

    case JOIN_CONNECT:
        connect_now();
        break;

    case JOIN_ACTIVE:
        watch_connection();

        if (g_phase == JOIN_ACTIVE && connection_state() >= STATE_PRIMED)
            fill_vehicles();
        break;

    default:
        break;
    }
}

static void StringTable_SetDvarFromRandomRow_d(const char* table, uint32_t column, const char* dvar)
{
    if (g_phase >= JOIN_PREPARE && g_motd[0] && dvar && !strcmp(dvar, LOAD_TIP_DVAR))
    {
        ((set_string_t)(g_base + s1_addr::console::Dvar_SetStringByName))(dvar, g_motd);
        return;
    }

    ((random_row_t)StringTable_SetDvarFromRandomRow_s)(table, column, dvar);
}

static uint64_t CL_SyncDataPending_d(HOOK_ARGS)
{
    if (g_phase >= JOIN_CONNECT)
        return 0;

    return ((hook_passthrough_t)CL_SyncDataPending_s)(HOOK_FORWARD);
}

static bool store_server_configstring(uint32_t index, const char* text)
{
    if (index >= CONFIGSTRING_COUNT || !text)
        return false;

    const uintptr_t cs = g_base + s1_addr::net::clientConfigStrings;
    int32_t* const used = (int32_t*)(cs + CONFIGSTRING_USED);
    const size_t length = strlen(text) + 1;

    if (*used < 0 || (size_t)*used + length >= CONFIGSTRING_DATA_MAX)
        return false;

    *(uint8_t*)(g_base + s1_addr::net::netConstStringConfigTypes + index) = CONFIG_TYPE_PLAIN;
    *(int32_t*)(cs + CONFIGSTRING_OFFSETS + index * sizeof(int32_t)) = *used;
    memcpy((void*)(cs + CONFIGSTRING_DATA + *used), text, length);
    *used += (int32_t)length;
    return true;
}

static uint64_t NetConstStrings_Mismatch_d(HOOK_ARGS)
{
    if (g_phase < JOIN_CONNECT)
        return ((hook_passthrough_t)NetConstStrings_Mismatch_s)(HOOK_FORWARD);

    store_server_configstring((uint32_t)a1, (const char*)a2);
    return 0;
}

static uint64_t CL_GamestateDone_d(HOOK_ARGS)
{
    s1_omnvars_gamestate();

    const uint64_t result = ((hook_passthrough_t)CL_GamestateDone_s)(HOOK_FORWARD);

    if (g_phase == JOIN_ACTIVE)
        announce_pure();

    return result;
}

static uint64_t CL_CheckActivation_d(int client)
{
    if (g_phase == JOIN_ACTIVE && client == 0 && connection_state() == STATE_PRIMED)
    {
        const uintptr_t active = *(const uintptr_t*)(g_base + s1_addr::net::clientActives);

        if (active && *(const int32_t*)(active + CLIENT_ACTIVE_NEW_SNAPSHOTS) && !((db_finished_t)(g_base + s1_addr::net::DB_FinishedLoading))())
            return 0;
    }

    return ((check_activation_t)CL_CheckActivation_s)(client);
}

static uint64_t R_StreamReadyForActivation_d()
{
    const uint64_t ready = ((stream_ready_t)R_StreamReadyForActivation_s)() & 1;

    if (ready || g_phase != JOIN_ACTIVE || connection_state() != STATE_PRIMED)
    {
        g_stream_wait_from = 0;
        return ready;
    }

    const uint64_t now = sceKernelGetProcessTime() / MICROSECONDS_PER_MS;

    if (!g_stream_wait_from)
        g_stream_wait_from = now;

    if (now - g_stream_wait_from < STREAM_WAIT_MAX_MS)
        return 0;

    g_stream_wait_from = 0;
    return 1;
}

bool s1_join_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool motd = HOOK(StringTable_SetDvarFromRandomRow, g_base + s1_addr::net::StringTable_SetDvarFromRandomRow);
    const bool sync = HOOK(CL_SyncDataPending, g_base + s1_addr::net::CL_SyncDataPending);
    const bool mismatch = HOOK(NetConstStrings_Mismatch, g_base + s1_addr::net::NetConstStrings_Mismatch);
    const bool gamestate = HOOK(CL_GamestateDone, g_base + s1_addr::net::CL_GamestateDone);
    const bool retire = HOOK(CL_WritePacket, g_base + s1_addr::net::CL_WritePacket);
    const bool activation = HOOK(CL_CheckActivation, g_base + s1_addr::net::CL_CheckActivation) && HOOK(R_StreamReadyForActivation, g_base + s1_addr::net::R_StreamReadyForActivation);
    const bool vehicles = replace_vehicle_getter();

    const bool wire = s1_wire_install() && s1_netfields_install() && s1_netconst_install() && s1_events_install() && s1_usercmd_install() && s1_streaks_install();
    const bool hosting = s1_host_install() && s1_serve_install();

    crash_stall_thread((const ScePthread*)(g_base + s1_addr::net::databaseThread), "Database");

    if (wire && motd && sync && mismatch && gamestate && retire && activation && vehicles)
        printf("[join] PC server joins on\n");
    else
        printf("[join] PC server joins: wire %s, load screen message %s, sync skip %s, net constant skip %s, gamestate %s, reliable retire %s, map load wait %s, vehicles %s\n", wire ? "on" : "FAILED", motd ? "on" : "FAILED", sync ? "on" : "FAILED", mismatch ? "on" : "FAILED", gamestate ? "on" : "FAILED", retire ? "on" : "FAILED", activation ? "on" : "FAILED", vehicles ? "on" : "FAILED");

    printf("[join] hosting PCs in a private match %s\n", hosting ? "on" : "FAILED");

    return wire;
}
