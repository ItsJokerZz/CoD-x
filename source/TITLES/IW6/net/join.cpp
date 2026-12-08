#include "TITLES/IW6/includes.hpp"

static constexpr uint16_t DEFAULT_PORT = 27016;
static constexpr unsigned QUERY_TIMEOUT_MS = 3000;
static constexpr size_t QUERY_STACK = 64 * 1024;
static constexpr size_t SESSION_SIZE = 256;
static constexpr int32_t NETADR_IP = 3;
static constexpr size_t NETADR_TYPE = 0;
static constexpr size_t NETADR_ADDRESS = 4;
static constexpr size_t NETADR_PORT = 8;
static constexpr size_t NETADR_SESSION = 16;
static constexpr int32_t PLAYMODE_ALIENS = 3;
static constexpr int FRAMES_BEFORE_GIVING_UP = 600;
static constexpr char CONNECT_DVAR[] = "iw6_sl_connect";
static constexpr char ALIENS_GAMETYPE[] = "aliens";
static constexpr char LOAD_TIP_DVAR[] = "didyouknow";

static const char* const PARTY_COMMANDS[] = {
    "onlinegame 1\n",
    "xstartprivateparty\n",
    "xblive_privatematch 0\n",
    "startentitlements\n",
};

enum join_phase_t : int
{
    JOIN_IDLE,
    JOIN_QUERYING,
    JOIN_PREPARE,
    JOIN_CONNECT,
    JOIN_ACTIVE,
};

using connect_from_party_t = void (*)(int64_t client, void* session, int a3, int a4, int a5, const char* map, const char* gametype);
using playmode_get_t = int32_t (*)(int64_t client);
using playmode_switch_t = int64_t (*)(int64_t client);
using open_ip_t = void (*)();
using cbuf_add_text_t = void (*)(int client, const char* text);
using session_to_addr_t = bool (*)(int64_t session, uint32_t* ip, uint16_t* port);
using make_adr_t = uint64_t (*)(const uint32_t* ip, uint16_t port, uint8_t* out);
using random_row_t = void (*)(const char* table, uint32_t column, const char* dvar);
using set_string_t = void (*)(const char* dvar, const char* value);

static uintptr_t g_base = 0;
static void* Session_ToAddr_s = nullptr;
static void* NET_MakeAdr_s = nullptr;
static void* StringTable_SetDvarFromRandomRow_s = nullptr;

static volatile int g_phase = JOIN_IDLE;
static net_adr_t g_target = {};
static char g_address[32];
static char g_map[64];
static char g_gametype[32];
static char g_motd[192];
static uint8_t g_session[SESSION_SIZE];
static bool g_was_connected = false;
static int g_waited = 0;
static char g_handled[32];
static ScePthread g_query_thread;
static char g_last_address[32] = {};
static volatile bool g_reconnect = false;

static void add_text(const char* text)
{
    ((cbuf_add_text_t)(g_base + iw6_addr::console::Cbuf_AddText))(0, text);
}

bool iw6_join_target(net_adr_t* out)
{
    if (g_phase < JOIN_CONNECT)
        return false;

    if (out)
        *out = g_target;

    return true;
}

static void* query(void*)
{
    server_list_t* const list = serverlist_find(server_profile(game::IW6));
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

static void start(const char* address)
{
    if (g_phase != JOIN_IDLE && g_phase != JOIN_ACTIVE)
    {
        console_error("connect", "a join is already running");
        return;
    }

    net_adr_t target;

    if (!net_adr_parse(address, &target, DEFAULT_PORT))
    {
        console_error("connect", "\"%s\" is not an address", address);
        return;
    }

    g_target = target;
    g_motd[0] = 0;
    str_copy(g_address, sizeof(g_address), net_adr_text(target).text);
    str_copy(g_last_address, sizeof(g_last_address), g_address);
    g_phase = JOIN_QUERYING;

    printf("[join] asking %s what it is running\n", g_address);

    if (!thread_start(&g_query_thread, query, "CoD-x join", QUERY_STACK, true))
    {
        printf("[join] the lookup thread could not start\n");
        g_phase = JOIN_IDLE;
    }
}

static void connect_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        console_error("connect", "usage: connect <ip>[:port]");
        return;
    }

    start(console_arg(args, 1));
}

static void reconnect_command(const console_args_t&)
{
    if (!g_last_address[0])
    {
        console_error("reconnect", "no server was joined yet");
        return;
    }

    console_reply("reconnect", "reconnecting to %s", g_last_address);

    if (*(const int32_t*)(g_base + iw6_addr::client::connectionStatus))
    {
        add_text("disconnect\n");
        g_reconnect = true;
        return;
    }

    start(g_last_address);
}

static void take_dvar_request()
{
    char value[32];

    if (!iw6_dvar_text(iw6_dvar_find(CONNECT_DVAR), IW6_DVAR_CURRENT, value, sizeof(value)) || !value[0] || !strcmp(value, "0"))
    {
        g_handled[0] = 0;
        return;
    }

    if (!strcmp(value, g_handled))
        return;

    str_copy(g_handled, sizeof(g_handled), value);

    char clear[64];
    snprintf(clear, sizeof(clear), "set %s \"\"\n", CONNECT_DVAR);
    add_text(clear);

    start(value);
}

static void match_playmode()
{
    const bool aliens = !strcmp(g_gametype, ALIENS_GAMETYPE);
    const int32_t before = ((playmode_get_t)(g_base + iw6_addr::net::Com_GetCurrentCoDPlayMode))(0);

    if ((before == PLAYMODE_ALIENS) == aliens)
        return;

    ((playmode_switch_t)(g_base + (aliens ? iw6_addr::net::Com_SwitchToAliensMode : iw6_addr::net::Com_SwitchToCoreMode)))(0);

    const int32_t after = ((playmode_get_t)(g_base + iw6_addr::net::Com_GetCurrentCoDPlayMode))(0);

    printf("[join] play mode %d -> %d for %s\n", before, after, g_gametype);
}

static void connect_now()
{
    ((open_ip_t)(g_base + iw6_addr::net::NET_OpenIPIfClosed))();

    match_playmode();

    iw6_protocol_pc(true);

    memset(g_session, 0, sizeof(g_session));
    g_was_connected = false;
    g_waited = 0;
    g_phase = JOIN_ACTIVE;

    printf("[join] connecting to %s, engine socket %d\n", g_address, *(const int32_t*)(g_base + iw6_addr::net::ip_socket));

    ((connect_from_party_t)(g_base + iw6_addr::net::CL_ConnectFromParty))(0, g_session, 0, 0, 0, g_map, g_gametype);
}

static void watch_connection()
{
    const int32_t status = *(const int32_t*)(g_base + iw6_addr::client::connectionStatus);

    if (status)
    {
        g_was_connected = true;
        return;
    }

    if (!g_was_connected && ++g_waited < FRAMES_BEFORE_GIVING_UP)
        return;

    printf("[join] %s %s\n", g_address, g_was_connected ? "connection ended" : "never started connecting");
    g_phase = JOIN_IDLE;
    iw6_protocol_pc(false);
}

void iw6_join_frame()
{
    if (!iw6_console_ready())
        return;

    take_dvar_request();

    if (g_reconnect && g_phase == JOIN_IDLE && !*(const int32_t*)(g_base + iw6_addr::client::connectionStatus))
    {
        g_reconnect = false;
        start(g_last_address);
    }

    switch (g_phase)
    {
    case JOIN_PREPARE:
        for (const char* command : PARTY_COMMANDS)
            add_text(command);

        g_phase = JOIN_CONNECT;
        break;

    case JOIN_CONNECT:
        connect_now();
        break;

    case JOIN_ACTIVE:
        watch_connection();
        break;

    default:
        break;
    }
}

static bool Session_ToAddr_d(int64_t session, uint32_t* ip, uint16_t* port)
{
    if (g_phase < JOIN_CONNECT || !ip || !port)
        return ((session_to_addr_t)Session_ToAddr_s)(session, ip, port);

    memcpy(ip, g_target.ip, sizeof(g_target.ip));
    *port = g_target.port;

    return true;
}

static uint64_t NET_MakeAdr_d(const uint32_t* ip, uint16_t port, uint8_t* out)
{
    const uint64_t result = ((make_adr_t)NET_MakeAdr_s)(ip, port, out);

    if (g_phase >= JOIN_CONNECT && ip && out && !memcmp(ip, g_target.ip, sizeof(g_target.ip)))
    {
        *(int32_t*)(out + NETADR_TYPE) = NETADR_IP;
        memcpy(out + NETADR_ADDRESS, g_target.ip, sizeof(g_target.ip));
        *(uint16_t*)(out + NETADR_PORT) = sceNetHtons(g_target.port);
        *(uint32_t*)(out + NETADR_SESSION) = *(const uint32_t*)(g_base + iw6_addr::net::netadr_noSession);
    }

    return result;
}

static void StringTable_SetDvarFromRandomRow_d(const char* table, uint32_t column, const char* dvar)
{
    if (g_phase >= JOIN_CONNECT && g_motd[0] && dvar && !strcmp(dvar, LOAD_TIP_DVAR))
    {
        ((set_string_t)(g_base + iw6_addr::client::Dvar_SetStringByName))(dvar, g_motd);
        return;
    }

    ((random_row_t)StringTable_SetDvarFromRandomRow_s)(table, column, dvar);
}

bool iw6_join_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool session = HOOK(Session_ToAddr, g_base + iw6_addr::net::Session_ToAddr);
    const bool adr = HOOK(NET_MakeAdr, g_base + iw6_addr::net::NET_MakeAdr);
    const bool motd = HOOK(StringTable_SetDvarFromRandomRow, g_base + iw6_addr::client::StringTable_SetDvarFromRandomRow);
    const bool command = console_command("connect", connect_command);
    console_command("reconnect", reconnect_command);
    const bool wire = iw6_wire_install() && iw6_protocol_install() && iw6_ncs_install();
    iw6_host_install();
    iw6_serve_install();

    printf("[join] iw6x server joins: session address %s, plain UDP address %s, connect command %s, wire %s, server load message %s\n",
           session ? "on" : "FAILED", adr ? "on" : "FAILED", command ? "on" : "FAILED", wire ? "on" : "FAILED", motd ? "on" : "FAILED");

    return session && adr && command && wire;
}
