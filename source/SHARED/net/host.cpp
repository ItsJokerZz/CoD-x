#include "includes.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/net/connect.hpp"
#include "SHARED/net/host.hpp"

static constexpr size_t SEQUENCE = 4;
static constexpr size_t QPORT = 2;
static constexpr size_t STATS_HEADER = 12;
static constexpr size_t STATS_PC_HEADER = 14;
static constexpr size_t PACKET_MAX = 4096;
static constexpr size_t INFO_MAX = 1024;
static constexpr int PEERS_MAX = 18;
static constexpr uint64_t PEER_TTL_US = 120ull * 1000 * 1000;
static constexpr int INFO_REFRESH_FRAMES = 30;
static constexpr int IDENTITY_SLOT = 0;
static constexpr char DEFAULT_PORT[] = "27016";
static constexpr char WRONG_PASSWORD_REPLY[] = "error\nInvalid server password.";

struct peer_t
{
    uint8_t  ip[4];
    uint16_t port;
    uint64_t seen;
    uint8_t  local_id;
    bool     has_id;
    bool     joined;
    bool     used;
};

static const iw_host_t* g_host = nullptr;
static volatile int g_lock = 0;
static volatile bool g_hosting = false;
static peer_t g_peers[PEERS_MAX] = {};
static char g_info[INFO_MAX] = {};
static iw_host_numbers_t g_numbers = {};
static iw_host_numbers_t g_next_numbers = {};
static char g_server_password[64] = {};
static bool g_wrong_password = false;
static int g_info_frames = 0;
static char g_hosted_map[64] = {};
static uint8_t g_packet[PACKET_MAX];
static console_args_t* g_args = nullptr;
static char g_userinfo[INFO_MAX];
static char g_scratch[INFO_MAX];

void iw_host_use(const iw_host_t* host)
{
    g_host = host;
}

bool iw_host_active()
{
    return g_hosting;
}

bool iw_host_trailer_valid(const uint8_t* data, size_t size)
{
    if (size < IW_HOST_TRAILER)
        return false;

    const size_t body = size - IW_HOST_TRAILER;

    return g_host->checksum(data, body) == (uint16_t)((data[body] << 8) | data[body + 1]);
}

static size_t add_trailer(uint8_t* data, size_t size, size_t capacity, uint8_t mark)
{
    if (size + IW_HOST_TRAILER > capacity)
        return 0;

    const uint16_t sum = g_host->checksum(data, size);

    data[size] = (uint8_t)(sum >> 8);
    data[size + 1] = (uint8_t)sum;
    data[size + 2] = mark;

    return size + IW_HOST_TRAILER;
}

bool iw_host_oob_is(const uint8_t* data, size_t size, const char* command)
{
    const size_t length = strlen(command);

    if (!net_is_oob(data, size) || size < IW_HOST_OOB_HEADER + length)
        return false;

    const uint8_t after = size > IW_HOST_OOB_HEADER + length ? data[IW_HOST_OOB_HEADER + length] : 0;

    return !memcmp(data + IW_HOST_OOB_HEADER, command, length) && (after == 0 || after == ' ' || after == '\n' || after == '"');
}

static void dvar_value(const char* name, char* out, size_t size)
{
    out[0] = 0;
    iw_dvar_text(iw_dvar_find(name), IW_DVAR_CURRENT, out, size);
}

static void escape_value(const char* in, char* out, size_t size)
{
    size_t used = 0;

    for (; *in && used + 1 < size; ++in)
        out[used++] = (*in == '\\' || *in == '"' || (uint8_t)*in < 0x20) ? ' ' : *in;

    out[used] = 0;
}

static void refresh_info()
{
    char hostname[128];
    char mapname[64];
    char gametype[32];
    char motd[192];
    char password[sizeof(g_server_password)];
    char clean[192];
    char tail[128] = {};
    int humans = 0;
    int bots = 0;

    dvar_value("sv_hostname", hostname, sizeof(hostname));
    dvar_value("mapname", mapname, sizeof(mapname));
    dvar_value("g_gametype", gametype, sizeof(gametype));
    dvar_value("sv_motd", motd, sizeof(motd));
    dvar_value("g_password", password, sizeof(password));
    g_host->count(&humans, &bots);
    g_host->info_tail(tail, sizeof(tail));

    if (!hostname[0])
        dvar_value("name", hostname, sizeof(hostname));

    const int max_clients = g_host->slots();
    char info[INFO_MAX];
    int used = 0;

    escape_value(hostname, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\gamename\\%s\\hostname\\%s", g_host->game_name, clean);
    escape_value(gametype, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\gametype\\%s", clean);
    escape_value(motd, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\sv_motd\\%s", clean);
    escape_value(mapname, clean, sizeof(clean));
    snprintf(info + used, sizeof(info) - (size_t)used, "\\xuid\\%s\\mapname\\%s\\isPrivate\\%d\\clients\\%d\\bots\\%d\\sv_maxclients\\%d%s",
        identity_ready(IDENTITY_SLOT) ? identity_xuid_text(IDENTITY_SLOT) : "0", clean, password[0] ? 1 : 0, humans, bots, max_clients > 0 ? max_clients : IW_HOST_CLIENTS_MAX, tail);

    g_host->numbers(&g_next_numbers);

    spin_lock(&g_lock);
    memcpy(g_info, info, sizeof(g_info));
    memcpy(g_server_password, password, sizeof(g_server_password));
    g_numbers = g_next_numbers;
    spin_unlock(&g_lock);
}

static void forget_peers()
{
    spin_lock(&g_lock);
    memset(g_peers, 0, sizeof(g_peers));
    spin_unlock(&g_lock);
}

static void show_address(const char* mapname)
{
    char port[16] = {};
    net_adr_t local;

    if (g_host->port_dvar)
        dvar_value(g_host->port_dvar, port, sizeof(port));

    if (net_local_address(&local))
        log_info("server", "Hosting %s, PC players can join with: connect %u.%u.%u.%u:%s", mapname, local.ip[0], local.ip[1], local.ip[2], local.ip[3], port[0] ? port : DEFAULT_PORT);
    else
        log_info("server", "Hosting %s, PC players can join on port %s", mapname, port[0] ? port : DEFAULT_PORT);
}

void iw_host_frame()
{
    if (!g_host->hosting())
    {
        if (g_hosting)
        {
            g_hosting = false;
            g_hosted_map[0] = 0;
            forget_peers();
            output_server_shutdown();
        }

        return;
    }

    if (!g_hosting || ++g_info_frames >= INFO_REFRESH_FRAMES)
    {
        g_info_frames = 0;
        refresh_info();
    }

    char mapname[64];
    dvar_value("mapname", mapname, sizeof(mapname));

    if (!g_hosting)
        output_server_started();

    if (mapname[0] && strcmp(mapname, g_hosted_map))
    {
        str_copy(g_hosted_map, sizeof(g_hosted_map), mapname);
        show_address(mapname);
    }

    g_hosting = true;
}

static peer_t* find_peer(const uint8_t ip[4], uint16_t port)
{
    for (peer_t& peer : g_peers)
        if (peer.used && peer.port == port && !memcmp(peer.ip, ip, 4))
            return &peer;

    return nullptr;
}

static peer_t* note_peer(const uint8_t ip[4], uint16_t port)
{
    const uint64_t now = sceKernelGetProcessTime();
    peer_t* peer = find_peer(ip, port);

    if (!peer)
    {
        peer_t* oldest = &g_peers[0];

        for (peer_t& slot : g_peers)
        {
            if (!slot.used)
            {
                oldest = &slot;
                break;
            }

            if (slot.seen < oldest->seen)
                oldest = &slot;
        }

        memset(oldest, 0, sizeof(*oldest));
        memcpy(oldest->ip, ip, 4);
        oldest->port = port;
        oldest->used = true;
        peer = oldest;
    }

    peer->seen = now;
    return peer;
}

static void give_local_id(peer_t* peer)
{
    if (peer->has_id || !g_host->local_id_count)
        return;

    const uint64_t now = sceKernelGetProcessTime();

    for (int i = 0; i < g_host->local_id_count; ++i)
    {
        const uint8_t id = g_host->local_ids[i];
        bool taken = false;

        for (const peer_t& other : g_peers)
        {
            if (&other != peer && other.used && other.has_id && other.local_id == id && time_since(now, other.seen) < PEER_TTL_US)
            {
                taken = true;
                break;
            }
        }

        if (!taken)
        {
            peer->local_id = id;
            peer->has_id = true;
            return;
        }
    }

    peer->local_id = g_host->local_ids[0];
    peer->has_id = true;
    log_warning("server", "more than %d PC players are joining, some may be mixed up", g_host->local_id_count);
}

bool iw_host_known(const uint8_t ip[4], uint16_t port)
{
    spin_lock(&g_lock);
    const bool known = g_hosting && find_peer(ip, port) != nullptr;
    spin_unlock(&g_lock);

    return known;
}

bool iw_host_joined(const uint8_t ip[4], uint16_t raw_port)
{
    const uint16_t swapped = (uint16_t)((raw_port >> 8) | (raw_port << 8));
    bool pc = false;

    spin_lock(&g_lock);

    for (const peer_t& peer : g_peers)
    {
        if (peer.used && peer.joined && (peer.port == raw_port || peer.port == swapped) && !memcmp(peer.ip, ip, 4))
        {
            pc = true;
            break;
        }
    }

    spin_unlock(&g_lock);

    return pc;
}

static void answer_info(const uint8_t* data, size_t size, const iw_host_reply_t& reply)
{
    char challenge[128] = {};
    size_t at = IW_HOST_OOB_HEADER + sizeof("getInfo") - 1;

    while (at < size && data[at] == ' ')
        ++at;

    size_t length = 0;

    while (at < size && data[at] > ' ' && data[at] < 0x7F && length + 1 < sizeof(challenge))
        challenge[length++] = (char)data[at++];

    char escaped[128];
    escape_value(challenge, escaped, sizeof(escaped));

    spin_lock(&g_lock);
    memset(g_packet, 0xFF, IW_HOST_OOB_HEADER);
    const int written = snprintf((char*)g_packet + IW_HOST_OOB_HEADER, sizeof(g_packet) - IW_HOST_OOB_HEADER, "infoResponse\n\\challenge\\%s%s", escaped, g_info);
    spin_unlock(&g_lock);

    if (written > 0 && (size_t)written < sizeof(g_packet) - IW_HOST_OOB_HEADER)
        reply.send(reply.socket, g_packet, IW_HOST_OOB_HEADER + (size_t)written, 0, reply.to, reply.to_size);
}

static void replace_info(const char* key, const char* value)
{
    if (!key || !value[0] || !info_set(g_userinfo, strlen(g_userinfo), key, value, g_scratch, sizeof(g_scratch)) || strlen(g_scratch) >= sizeof(g_userinfo))
        return;

    memcpy(g_userinfo, g_scratch, strlen(g_scratch) + 1);
}

static console_args_t* words()
{
    if (!g_args)
        g_args = new console_args_t;

    return g_args;
}

static size_t plain_connect(const uint8_t* data, size_t size, uint8_t* out, size_t capacity)
{
    if (!connect_unwrap(data, size, words()) || g_args->argc < 3 || strlen(g_args->argv[2]) >= sizeof(g_userinfo))
    {
        log_warning("server", "a PC player could not join, the connect request could not be read");
        return 0;
    }

    memcpy(g_userinfo, g_args->argv[2], strlen(g_args->argv[2]) + 1);

    char sent[sizeof(g_server_password)] = {};
    char wanted[sizeof(g_server_password)];

    info_get(g_userinfo, strlen(g_userinfo), g_host->keys.password, sent, sizeof(sent));
    spin_lock(&g_lock);
    memcpy(wanted, g_server_password, sizeof(wanted));
    spin_unlock(&g_lock);

    if (wanted[0] && strcmp(sent, wanted))
    {
        char name[64] = {};
        info_get(g_userinfo, strlen(g_userinfo), g_host->keys.name, name, sizeof(name));
        log_info("server", "%s could not join: Invalid server password.", name[0] ? name : "A PC player");
        g_wrong_password = true;
        return 0;
    }

    spin_lock(&g_lock);
    const iw_host_numbers_t numbers = g_numbers;
    spin_unlock(&g_lock);

    replace_info(g_host->keys.protocol, numbers.protocol);
    replace_info(g_host->keys.checksum, numbers.checksum);
    replace_info(g_host->keys.statver, numbers.statver);

    if (capacity <= IW_HOST_OOB_HEADER)
        return 0;

    memset(out, 0xFF, IW_HOST_OOB_HEADER);
    const int written = snprintf((char*)out + IW_HOST_OOB_HEADER, capacity - IW_HOST_OOB_HEADER, "%s %s \"%s\"", g_args->argv[0], g_args->argv[1], g_userinfo);

    if (written <= 0 || (size_t)written >= capacity - IW_HOST_OOB_HEADER)
        return 0;

    char name[64] = {};
    info_get(g_userinfo, strlen(g_userinfo), g_host->keys.name, name, sizeof(name));
    log_info("server", "%s is joining from PC", name[0] ? name : "A player");

    return IW_HOST_OOB_HEADER + (size_t)written;
}

size_t iw_host_stats_from_pc(uint8_t* data, size_t size)
{
    if (!iw_host_oob_is(data, size, "stats") || size <= STATS_PC_HEADER)
        return size;

    const uint8_t sent = data[12] & 1;
    const uint8_t block = data[13];

    memmove(data + STATS_HEADER, data + STATS_PC_HEADER, size - STATS_PC_HEADER);
    data[10] = sent;
    data[11] = block;

    return size - (STATS_PC_HEADER - STATS_HEADER);
}

int iw_host_inbound(uint8_t* buffer, uint64_t capacity, int received, const iw_host_reply_t& reply)
{
    if (!g_hosting || received <= 0 || !reply.to)
        return received;

    size_t size = (size_t)received;
    uint8_t ip[4];
    uint16_t port = 0;

    if (!net_sockaddr_read(reply.to, ip, &port))
        return received;

    spin_lock(&g_lock);
    const bool pc_peer = find_peer(ip, port) != nullptr;
    spin_unlock(&g_lock);

    if (!pc_peer && iw_host_trailer_valid(buffer, size))
        return received;

    if (iw_host_oob_is(buffer, size, "getInfo"))
    {
        spin_lock(&g_lock);
        note_peer(ip, port);
        spin_unlock(&g_lock);

        answer_info(buffer, size, reply);
        return 0;
    }

    spin_lock(&g_lock);
    peer_t* const peer = note_peer(ip, port);
    give_local_id(peer);
    const uint8_t mark = (uint8_t)(g_host->trailer_mark | peer->local_id);
    spin_unlock(&g_lock);

    if (iw_host_oob_is(buffer, size, "connect"))
    {
        g_wrong_password = false;

        const size_t plain = plain_connect(buffer, size, g_packet, sizeof(g_packet));

        if (g_wrong_password)
        {
            memset(g_packet, 0xFF, IW_HOST_OOB_HEADER);
            memcpy(g_packet + IW_HOST_OOB_HEADER, WRONG_PASSWORD_REPLY, sizeof(WRONG_PASSWORD_REPLY) - 1);
            reply.send(reply.socket, g_packet, IW_HOST_OOB_HEADER + sizeof(WRONG_PASSWORD_REPLY) - 1, 0, reply.to, reply.to_size);
            return 0;
        }

        if (!plain || plain + IW_HOST_TRAILER > capacity)
            return 0;

        memcpy(buffer, g_packet, plain);
        size = plain;
        peer->joined = true;
    }
    else if (net_is_oob(buffer, size))
    {
        size = g_host->from_pc(buffer, size, reply);

        if (!size)
            return 0;
    }
    else if (size > SEQUENCE + QPORT)
    {
        memmove(buffer + SEQUENCE, buffer + SEQUENCE + QPORT, size - SEQUENCE - QPORT);
        size -= QPORT;
    }

    return (int)add_trailer(buffer, size, (size_t)capacity, mark);
}

size_t iw_host_outbound(const uint8_t* data, size_t size, const void* to)
{
    uint8_t ip[4];
    uint16_t port = 0;

    if (!g_hosting || !net_sockaddr_read(to, ip, &port))
        return 0;

    const uint64_t now = sceKernelGetProcessTime();

    spin_lock(&g_lock);
    const peer_t* const peer = find_peer(ip, port);
    const bool fresh = peer && time_since(now, peer->seen) < PEER_TTL_US;
    spin_unlock(&g_lock);

    return fresh && size > IW_HOST_TRAILER && iw_host_trailer_valid(data, size) ? size - IW_HOST_TRAILER : 0;
}
