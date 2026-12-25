#include "includes.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/net/connect.hpp"
#include "SHARED/net/join.hpp"
#include "SHARED/net/serverlist.hpp"

static constexpr uint16_t DEFAULT_PORT = 27016;
static constexpr unsigned QUERY_TIMEOUT_MS = 3000;
static constexpr size_t QUERY_STACK = 64 * 1024;
static constexpr int IDENTITY_SLOT = 0;
static constexpr size_t OOB_HEADER = 4;
static constexpr size_t PACKET_MAX = 8192;
static constexpr size_t INFO_MAX = 1024;
static constexpr size_t CONNECT_LINE_MAX = INFO_MAX + 64;
static constexpr char SNAPS[] = "20";
static constexpr char RATE[] = "90000";
static constexpr char LOAD_TIP_DVAR[] = "didyouknow";
static constexpr char MAXPACKETS_DVAR[] = "cl_maxpackets";
static constexpr int32_t MAXPACKETS = 1000;
static constexpr char SNAPSHOT_DVAR[] = "sv_remote_client_snapshot_msec";
static constexpr int32_t SNAPSHOT_MSEC = 33;

static ScePthread g_query_thread;
static char g_last_address[32] = {};
static volatile bool g_reconnect = false;
static bool g_identity_tried = false;
static bool g_maxpackets_set = false;
static bool g_snapshot_set = false;
static uint8_t g_signed[PACKET_MAX];
static console_args_t* g_args = nullptr;
static char g_info[INFO_MAX];
static char g_scratch[INFO_MAX];
static char g_line[CONNECT_LINE_MAX];

bool iw_join_target(net_adr_t* out)
{
    if (g_join.phase < IW_JOIN_CONNECT)
        return false;

    if (out)
        *out = g_join.target;

    return true;
}

static bool ask(server_list_t* list, server_entry_t* entry)
{
    return list && serverlist_query(list, g_join.address, entry, QUERY_TIMEOUT_MS) && entry->map_name[0];
}

static void* query(void*)
{
    const console_reply_t reply;
    server_entry_t entry;

    memset(&entry, 0, sizeof(entry));

    const bool answered = ask(serverlist_find(server_profile(g_iw->id)), &entry);
    const bool other_client = !answered && ask(serverlist_find(server_profile(g_iw->id, 1)), &entry);

    if (!answered && !other_client)
    {
        output_connect_failed();
        g_join.phase = IW_JOIN_IDLE;
        return nullptr;
    }

    if (g_iw->join_refused && g_iw->join_refused(other_client, entry.mod_name))
    {
        g_join.phase = IW_JOIN_IDLE;
        return nullptr;
    }

    str_copy(g_join.map, sizeof(g_join.map), entry.map_name);
    str_copy(g_join.gametype, sizeof(g_join.gametype), entry.game_type);
    str_copy(g_join.motd, sizeof(g_join.motd), entry.motd);
    log_info("connect", "%s^7: map %s, gametype %s, %d/%d players", entry.host_name, g_join.map, g_join.gametype, entry.clients, entry.max_clients);

    __sync_synchronize();
    g_join.phase = IW_JOIN_PREPARE;

    return nullptr;
}

static void start(const char* address)
{
    const console_reply_t reply;

    if (g_join.phase != IW_JOIN_IDLE && (g_join.phase != IW_JOIN_ACTIVE || !g_iw->join_while_connected))
    {
        log_info("connect", "a join is already running");
        return;
    }

    net_adr_t target;

    if (!net_adr_parse(address, &target, DEFAULT_PORT))
    {
        log_info("connect", "\"%s\" is not an address", address);
        return;
    }

    g_join.target = target;
    g_join.motd[0] = 0;
    str_copy(g_join.address, sizeof(g_join.address), net_adr_text(target).text);
    str_copy(g_last_address, sizeof(g_last_address), g_join.address);
    output_connecting(g_join.address);
    g_join.phase = IW_JOIN_QUERYING;

    if (!thread_start(&g_query_thread, query, "CoD-x join", QUERY_STACK, true))
    {
        output_connect_failed();
        g_join.phase = IW_JOIN_IDLE;
    }
}

void iw_join_connect(const char* address, const char* password)
{
    str_copy(g_join.password, sizeof(g_join.password), password ? password : "");
    start(address);
}

const char* iw_join_last_address()
{
    return g_last_address;
}

void iw_join_reconnect()
{
    if (g_iw->connection_state())
    {
        iw_cbuf_add("disconnect\n");
        g_reconnect = true;
        return;
    }

    start(g_last_address);
}

void iw_join_open_identity()
{
    if (g_identity_tried && identity_ready(IDENTITY_SLOT))
        return;

    g_identity_tried = true;

    char path[256];
    const uint32_t user = iw_user_id();

    if (!(user && identity_user_path(user, path, sizeof(path)) && identity_open(IDENTITY_SLOT, path, nullptr)) && !identity_init())
        log_warning("connect", "the player identity could not be opened, servers may refuse the join");
}

void iw_join_frame()
{
    if (!g_reconnect || g_join.phase != IW_JOIN_IDLE || g_iw->connection_state())
        return;

    g_reconnect = false;
    start(g_last_address);
}

static void raise_dvar(const char* name, int32_t value, size_t limit, bool* done)
{
    if (*done)
        return;

    const uintptr_t dvar = iw_dvar_find(name);

    if (!dvar || *(const int8_t*)(dvar + iw_dvar_type_at()) != IW_DVAR_INT)
        return;

    *(int32_t*)(dvar + limit) = value;

    for (const size_t slot : { IW_DVAR_CURRENT, IW_DVAR_LATCHED, IW_DVAR_RESET })
        *(int32_t*)(dvar + slot) = value;

    *done = true;
}

void iw_join_raise_packets()
{
    raise_dvar(MAXPACKETS_DVAR, MAXPACKETS, IW_DVAR_DOMAIN_MAX, &g_maxpackets_set);
}

void iw_join_raise_snapshots()
{
    raise_dvar(SNAPSHOT_DVAR, SNAPSHOT_MSEC, IW_DVAR_DOMAIN_MIN, &g_snapshot_set);
}

void iw_join_ended(bool was_connected)
{
    const console_reply_t reply;

    if (was_connected)
        log_info("connect", "Disconnected from %s", g_join.address);
    else
        output_connect_failed();
}

const char* iw_join_load_tip(const char* dvar, iw_join_phase_t from)
{
    return g_join.phase >= from && g_join.motd[0] && dvar && !strcmp(dvar, LOAD_TIP_DVAR) ? g_join.motd : nullptr;
}

static bool replace(const char* key, const char* value)
{
    if (!info_set(g_info, strlen(g_info), key, value, g_scratch, sizeof(g_scratch)) || strlen(g_scratch) >= sizeof(g_info))
        return false;

    memcpy(g_info, g_scratch, strlen(g_scratch) + 1);
    return true;
}

static console_args_t* words()
{
    if (!g_args)
        g_args = new console_args_t;

    return g_args;
}

bool iw_join_sign(const uint8_t* body, size_t size, const iw_join_keys_t& keys, const uint8_t** out, size_t* out_size)
{
    if (!connect_unwrap(body, size, words()) || g_args->argc < 3 || strlen(g_args->argv[2]) >= sizeof(g_info))
        return false;

    memcpy(g_info, g_args->argv[2], strlen(g_args->argv[2]) + 1);

    char challenge[128];
    const bool edited = info_get(g_info, strlen(g_info), keys.challenge, challenge, sizeof(challenge)) && identity_ready(IDENTITY_SLOT) && replace(keys.xuid, identity_xuid_text(IDENTITY_SLOT)) &&
        replace(keys.snaps, SNAPS) && replace(keys.rate, RATE) && replace(keys.protocol, keys.protocol_value) && (!keys.checksum || replace(keys.checksum, keys.checksum_value)) &&
        (!g_join.password[0] || replace(keys.password, g_join.password));
    const int line_size = edited ? snprintf(g_line, sizeof(g_line), "%s %s \"%s\"", g_args->argv[0], g_args->argv[1], g_info) : 0;

    if (line_size <= 0 || (size_t)line_size >= sizeof(g_line))
    {
        log_warning("connect", "the connect request could not be made, the server may refuse the join");
        return false;
    }

    uint8_t signature[P521_SIGNATURE_MAX];
    size_t signature_size = 0;

    if (!identity_sign((const uint8_t*)challenge, strlen(challenge), signature, sizeof(signature), &signature_size, IDENTITY_SLOT))
    {
        log_warning("connect", "the connect request could not be signed, the server may refuse the join");
        return false;
    }

    *out = g_signed;
    return connect_build_proto(g_line, (size_t)line_size, identity_public_key(IDENTITY_SLOT), P521_PUBLIC_BYTES, signature, signature_size, g_signed, sizeof(g_signed), out_size);
}

void iw_join_note_reply(const uint8_t* data, size_t size)
{
    if (size <= OOB_HEADER || !net_is_oob(data, size))
        return;

    char text[96];
    size_t used = 0;

    for (size_t i = OOB_HEADER; i < size && used + 1 < sizeof(text); ++i)
        text[used++] = data[i] >= 0x20 && data[i] < 0x7F ? (char)data[i] : ' ';

    text[used] = 0;

    if (strncmp(text, "error", 5) && strncmp(text, "print", 5) && strncmp(text, "disconnect", 10))
        return;

    const console_reply_t reply;

    log_info("connect", "Server: %s", text);
}
