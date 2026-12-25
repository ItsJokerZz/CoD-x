#include "TITLES/IW6/includes.hpp"

static constexpr size_t SESSION_SIZE = 256;
static constexpr int32_t NETADR_IP = 3;
static constexpr size_t NETADR_TYPE = 0;
static constexpr size_t NETADR_ADDRESS = 4;
static constexpr size_t NETADR_PORT = 8;
static constexpr size_t NETADR_SESSION = 16;
static constexpr int32_t PLAYMODE_ALIENS = 3;
static constexpr int FRAMES_BEFORE_GIVING_UP = 600;
static constexpr char CONNECT_DVAR[] = "iw6_sl_connect";
static constexpr char PASSWORD_DVAR[] = "iw6_sl_password";
static constexpr char ALIENS_GAMETYPE[] = "aliens";

static const char* const PARTY_COMMANDS[] = {
    "onlinegame 1\n",
    "xstartprivateparty\n",
    "xblive_privatematch 0\n",
    "startentitlements\n",
};

using connect_from_party_t = void (*)(int64_t client, void* session, int a3, int a4, int a5, const char* map, const char* gametype);
using playmode_get_t = int32_t (*)(int64_t client);
using playmode_switch_t = int64_t (*)(int64_t client);
using open_ip_t = void (*)();
using session_to_addr_t = bool (*)(int64_t session, uint32_t* ip, uint16_t* port);
using make_adr_t = uint64_t (*)(const uint32_t* ip, uint16_t port, uint8_t* out);
using random_row_t = void (*)(const char* table, uint32_t column, const char* dvar);
using set_string_t = void (*)(const char* dvar, const char* value);

static uintptr_t g_base = 0;
static void* Session_ToAddr_s = nullptr;
static void* NET_MakeAdr_s = nullptr;
static void* StringTable_SetDvarFromRandomRow_s = nullptr;

static uint8_t g_session[SESSION_SIZE];
static bool g_was_connected = false;
static int g_waited = 0;
static char g_handled[32];

int32_t iw6_connection_state()
{
    return *(const int32_t*)(g_base + iw6_addr::client::connectionStatus);
}

static void take_dvar_request()
{
    char value[32];

    if (!iw_dvar_text(iw_dvar_find(CONNECT_DVAR), IW_DVAR_CURRENT, value, sizeof(value)) || !value[0] || !strcmp(value, "0"))
    {
        g_handled[0] = 0;
        return;
    }

    if (!strcmp(value, g_handled))
        return;

    str_copy(g_handled, sizeof(g_handled), value);

    char clear[64];
    char password[sizeof(g_join.password)];

    snprintf(clear, sizeof(clear), "set %s \"\"\n", CONNECT_DVAR);
    iw_cbuf_add(clear);

    if (!iw_dvar_text(iw_dvar_find(PASSWORD_DVAR), IW_DVAR_CURRENT, password, sizeof(password)))
        password[0] = 0;

    snprintf(clear, sizeof(clear), "set %s \"\"\n", PASSWORD_DVAR);
    iw_cbuf_add(clear);

    iw_join_connect(value, password);
}

static void match_playmode()
{
    const bool aliens = !strcmp(g_join.gametype, ALIENS_GAMETYPE);
    const int32_t before = ((playmode_get_t)(g_base + iw6_addr::net::Com_GetCurrentCoDPlayMode))(0);

    if ((before == PLAYMODE_ALIENS) == aliens)
        return;

    ((playmode_switch_t)(g_base + (aliens ? iw6_addr::net::Com_SwitchToAliensMode : iw6_addr::net::Com_SwitchToCoreMode)))(0);
}

static void connect_now()
{
    ((open_ip_t)(g_base + iw6_addr::net::NET_OpenIPIfClosed))();

    match_playmode();

    iw6_protocol_pc(true);

    memset(g_session, 0, sizeof(g_session));
    g_was_connected = false;
    g_waited = 0;
    g_join.phase = IW_JOIN_ACTIVE;

    ((connect_from_party_t)(g_base + iw6_addr::net::CL_ConnectFromParty))(0, g_session, 0, 0, 0, g_join.map, g_join.gametype);
}

static void watch_connection()
{
    if (iw6_connection_state())
    {
        g_was_connected = true;
        return;
    }

    if (!g_was_connected && ++g_waited < FRAMES_BEFORE_GIVING_UP)
        return;

    iw_join_ended(g_was_connected);
    g_join.phase = IW_JOIN_IDLE;
    iw6_protocol_pc(false);
}

void iw6_join_frame()
{
    if (!iw_console_ready())
        return;

    take_dvar_request();
    iw_join_frame();

    switch (g_join.phase)
    {
    case IW_JOIN_PREPARE:
        for (const char* command : PARTY_COMMANDS)
            iw_cbuf_add(command);

        g_join.phase = IW_JOIN_CONNECT;
        break;

    case IW_JOIN_CONNECT:
        connect_now();
        break;

    case IW_JOIN_ACTIVE:
        watch_connection();
        break;

    default:
        break;
    }
}

static bool Session_ToAddr_d(int64_t session, uint32_t* ip, uint16_t* port)
{
    if (g_join.phase < IW_JOIN_CONNECT || !ip || !port)
        return ((session_to_addr_t)Session_ToAddr_s)(session, ip, port);

    memcpy(ip, g_join.target.ip, sizeof(g_join.target.ip));
    *port = g_join.target.port;

    return true;
}

static uint64_t NET_MakeAdr_d(const uint32_t* ip, uint16_t port, uint8_t* out)
{
    const uint64_t result = ((make_adr_t)NET_MakeAdr_s)(ip, port, out);

    if (g_join.phase >= IW_JOIN_CONNECT && ip && out && !memcmp(ip, g_join.target.ip, sizeof(g_join.target.ip)))
    {
        *(int32_t*)(out + NETADR_TYPE) = NETADR_IP;
        memcpy(out + NETADR_ADDRESS, g_join.target.ip, sizeof(g_join.target.ip));
        *(uint16_t*)(out + NETADR_PORT) = sceNetHtons(g_join.target.port);
        *(uint32_t*)(out + NETADR_SESSION) = *(const uint32_t*)(g_base + iw6_addr::net::netadr_noSession);
    }

    return result;
}

static void StringTable_SetDvarFromRandomRow_d(const char* table, uint32_t column, const char* dvar)
{
    if (const char* const tip = iw_join_load_tip(dvar, IW_JOIN_CONNECT))
    {
        ((set_string_t)(g_base + iw6_addr::client::Dvar_SetStringByName))(dvar, tip);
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
    const bool wire = iw6_wire_install() && iw6_protocol_install() && iw6_ncs_install() && iw6_streaks_install();
    iw6_host_install();
    iw6_serve_install();

    if (!session || !adr || !wire || !motd)
        log_warning("connect", "joining PC servers may not work, some game functions could not be hooked");

    return session && adr && wire;
}
