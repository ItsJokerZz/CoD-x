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
static constexpr char ZOMBIES_GAMETYPE[] = "zombies";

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

using connect_from_party_t = void (*)(int64_t client, void* session, const char* map, const char* gametype, int64_t unused1, int64_t unused2, uint64_t address_low, uint64_t address_high, int32_t handle);
using open_ip_t = void (*)();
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

static uint8_t g_session[SESSION_SIZE];
static bool g_was_connected = false;
static int g_waited = 0;
static int g_settle = 0;
static int g_lobby_wait = 0;

int32_t s1_connection_state()
{
    return *(const int32_t*)(g_base + s1_addr::vlobby::clientUIActives + CLIENT_UI_CONNECTION_STATE);
}

static bool vlobby_running()
{
    return *(const uint16_t*)(g_base + s1_addr::vlobby::vlobbyFlags + 1) != 0;
}

static void prepare()
{
    iw_join_open_identity();

    const int wanted = !strcmp(g_join.gametype, ZOMBIES_GAMETYPE) ? MODE_ZOMBIES : MODE_CORE;

    if (s1_mode_current() != wanted)
        s1_mode_switch(wanted);
    else if (vlobby_running())
        ((vlobby_kill_t)(g_base + s1_addr::vlobby::VirtualLobby_Kill))();

    for (const char* command : PARTY_COMMANDS)
        iw_cbuf_add(command);

    g_settle = 0;
    g_lobby_wait = 0;
    g_join.phase = IW_JOIN_SETTLE;
}

static void pc_wire(bool on)
{
    s1_wire_huffman(!on);
    s1_netfields_pc(!on);
    s1_omnvars_pc(!on);
    s1_netconst_pc(!on);
    s1_events_pc(!on);
    s1_usercmd_pc(!on);
    iw_cbuf_add(on ? "set force_ranking 0\n" : "set force_ranking 1\n");

    bool patched = patch_code(g_base + s1_addr::net::CG_Init_mapChecksumJz, on ? CHECKSUM_CHECK : CHECKSUM_SKIP, 1);

    for (uintptr_t site : FRAGMENT_SITES)
        patched = patch_code(g_base + site, on ? FRAGMENT_SIZE_CONSOLE : FRAGMENT_SIZE_PC, 1) && patched;

    patched = patch_code(g_base + s1_addr::net::CL_ParseGamestate_checksumJz, on ? CHECKSUM_CHECK : CHECKSUM_SKIP, 1) && patched;

    if (!patched)
        log_warning("connect", "the network format could not be switched to the %s one", on ? "console" : "PC");
}

static void connect_now()
{
    pc_wire(false);
    ((open_ip_t)(g_base + s1_addr::net::NET_OpenIPIfClosed))();

    uint8_t address[24] = {};

    *(int32_t*)(address + NETADR_TYPE) = NETADR_IP;
    memcpy(address + NETADR_ADDRESS, g_join.target.ip, sizeof(g_join.target.ip));
    *(uint16_t*)(address + NETADR_PORT) = sceNetHtons(g_join.target.port);
    *(int32_t*)(address + NETADR_HANDLE) = *(const int32_t*)(g_base + s1_addr::net::netadr_noHandle);

    memset(g_session, 0, sizeof(g_session));
    g_was_connected = false;
    g_waited = 0;
    g_join.phase = IW_JOIN_ACTIVE;

    static_assert(NETADR_SIZE <= sizeof(address), "netadr fits");

    ((connect_from_party_t)(g_base + s1_addr::net::CL_ConnectFromParty))(0, g_session, g_join.map, g_join.gametype, 0, 0, *(const uint64_t*)address, *(const uint64_t*)(address + 8), *(const int32_t*)(address + 16));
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
    const bool ours = g_join.phase == IW_JOIN_ACTIVE && connection && (int32_t)a1 == 0 && s1_connection_state() >= STATE_CONNECTED;
    const int32_t carried = ours ? last_carried(connection) : 0;
    const uint64_t result = ((hook_passthrough_t)CL_WritePacket_s)(HOOK_FORWARD);

    if (ours)
        retire_sent(connection, carried);

    return result;
}

static void watch_connection()
{
    const int32_t state = s1_connection_state();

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
    iw_join_ended(g_was_connected);
    pc_wire(true);
    g_join.phase = IW_JOIN_IDLE;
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

    return (uintptr_t)g_vehicle_stand_in;
}

static bool replace_vehicle_getter()
{
    uint8_t jump[14] = { 0xFF, 0x25, 0x00, 0x00, 0x00, 0x00 };
    const uintptr_t detour = (uintptr_t)&CG_GetVehicleDef_d;

    memcpy(jump + 6, &detour, sizeof(detour));

    return patch_code(g_base + s1_addr::net::CG_GetVehicleDef, jump, sizeof(jump));
}

void s1_join_frame()
{
    if (!iw_console_ready())
        return;

    iw_join_raise_packets();
    iw_join_raise_snapshots();
    iw_join_frame();

    switch (g_join.phase)
    {
    case IW_JOIN_PREPARE:
        prepare();
        break;

    case IW_JOIN_SETTLE:
        if (vlobby_running())
        {
            if (++g_lobby_wait % FRAMES_PER_LOBBY_KILL == 0 && ((bool (*)(const char*, int))(g_base + s1_addr::vlobby::DB_IsZoneLoaded))(VLOBBY_ZONE, 0))
                ((vlobby_kill_t)(g_base + s1_addr::vlobby::VirtualLobby_Kill))();

            g_settle = 0;
        }
        else if (++g_settle >= FRAMES_AFTER_LOBBY)
            g_join.phase = IW_JOIN_CONNECT;
        break;

    case IW_JOIN_CONNECT:
        connect_now();
        break;

    case IW_JOIN_ACTIVE:
        watch_connection();

        if (g_join.phase == IW_JOIN_ACTIVE && s1_connection_state() >= STATE_PRIMED)
            fill_vehicles();
        break;

    default:
        break;
    }
}

static void StringTable_SetDvarFromRandomRow_d(const char* table, uint32_t column, const char* dvar)
{
    if (const char* const tip = iw_join_load_tip(dvar, IW_JOIN_PREPARE))
    {
        ((set_string_t)(g_base + s1_addr::console::Dvar_SetStringByName))(dvar, tip);
        return;
    }

    ((random_row_t)StringTable_SetDvarFromRandomRow_s)(table, column, dvar);
}

static uint64_t CL_SyncDataPending_d(HOOK_ARGS)
{
    if (g_join.phase >= IW_JOIN_CONNECT)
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
    if (g_join.phase < IW_JOIN_CONNECT)
        return ((hook_passthrough_t)NetConstStrings_Mismatch_s)(HOOK_FORWARD);

    store_server_configstring((uint32_t)a1, (const char*)a2);
    return 0;
}

static uint64_t CL_GamestateDone_d(HOOK_ARGS)
{
    s1_omnvars_gamestate();

    const uint64_t result = ((hook_passthrough_t)CL_GamestateDone_s)(HOOK_FORWARD);

    if (g_join.phase == IW_JOIN_ACTIVE)
        announce_pure();

    return result;
}

static uint64_t CL_CheckActivation_d(int client)
{
    if (g_join.phase == IW_JOIN_ACTIVE && client == 0 && s1_connection_state() == STATE_PRIMED)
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

    if (ready || g_join.phase != IW_JOIN_ACTIVE || s1_connection_state() != STATE_PRIMED)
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

    const bool wire = s1_wire_install() && s1_netfields_install() && s1_netconst_install() && s1_events_install() && s1_glass_install() && s1_usercmd_install() && s1_streaks_install();
    const bool hosting = s1_host_install() && s1_serve_install();

    crash_stall_thread((const ScePthread*)(g_base + s1_addr::net::databaseThread), "Database");

    if (!wire || !motd || !sync || !mismatch || !gamestate || !retire || !activation || !vehicles)
        log_warning("connect", "joining PC servers may not work, some game functions could not be hooked");

    if (!hosting)
        log_warning("connect", "PC players may not be able to join your matches, some game functions could not be hooked");

    return wire;
}
