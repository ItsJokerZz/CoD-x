#include "TITLES/IW6/includes.hpp"

static constexpr size_t TRAILER = 3;
static constexpr uint8_t TRAILER_MARK = 0x02;
static constexpr size_t OOB_HEADER = 4;
static constexpr size_t SEQUENCE = 4;
static constexpr size_t QPORT = 2;
static constexpr size_t STATS_HEADER = 12;
static constexpr size_t STATS_PC_HEADER = 14;
static constexpr size_t SYNC_DATA_QPORT = OOB_HEADER + sizeof("syncData");
static constexpr size_t PACKET_MAX = 4096;
static constexpr size_t INFO_MAX = 1024;
static constexpr int PEERS_MAX = 18;
static constexpr uint64_t PEER_TTL_US = 120ull * 1000 * 1000;
static constexpr int INFO_REFRESH_FRAMES = 30;
static constexpr int CLIENTS_MAX = 18;
static constexpr size_t CLIENT_STRIDE = 473728;
static constexpr size_t CLIENT_BOT = 204508;
static constexpr int CLIENT_CONNECTED = 3;
static constexpr size_t CLIENT_ADDRESS = 44;
static constexpr size_t CLIENT_PORT = 48;
static constexpr uint16_t GAME_PORT = 27016;
static constexpr char PC_PROTOCOL[] = "1";
static constexpr char GAME_NAME[] = "IW6";
static constexpr char SHORT_VERSION[] = "1.0";
static constexpr char PLAYERDATA_DEF[] = "mp/playerdata.def";
static constexpr uint32_t PLAYERDATA_SIZE = 37884;

using protocol_version_t = uint32_t (*)();
using ddl_get_def_t = uintptr_t (*)(const char* name, uint32_t size);
using ddl_number_t = uint32_t (*)(uintptr_t def);

struct peer_t
{
    uint8_t  ip[4];
    uint16_t port;
    uint64_t seen;
    bool     joined;
    bool     used;
};

static uintptr_t g_base = 0;
static volatile int g_lock = 0;
static volatile bool g_hosting = false;
static peer_t g_peers[PEERS_MAX] = {};
static char g_info[INFO_MAX] = {};
static char g_protocol[16] = {};
static char g_checksum[16] = {};
static char g_statver[32] = {};
static char g_server_password[64] = {};
static bool g_wrong_password = false;
static constexpr char WRONG_PASSWORD_REPLY[] = "error\nInvalid server password.";
static int g_info_frames = 0;
static char g_hosted_map[64] = {};
static uint8_t g_packet[PACKET_MAX];
static console_args_t g_args;
static char g_userinfo[INFO_MAX];
static char g_scratch[INFO_MAX];

static bool trailer_valid(const uint8_t* data, size_t size)
{
    if (size < TRAILER)
        return false;

    const size_t body = size - TRAILER;

    return net_checksum(data, body) == (uint16_t)((data[body] << 8) | data[body + 1]);
}

static size_t add_trailer(uint8_t* data, size_t size, size_t capacity)
{
    if (size + TRAILER > capacity)
        return 0;

    const uint16_t sum = net_checksum(data, size);

    data[size] = (uint8_t)(sum >> 8);
    data[size + 1] = (uint8_t)sum;
    data[size + 2] = TRAILER_MARK;

    return size + TRAILER;
}

static bool oob_is(const uint8_t* data, size_t size, const char* command)
{
    const size_t length = strlen(command);

    if (!net_is_oob(data, size) || size < OOB_HEADER + length)
        return false;

    const uint8_t after = size > OOB_HEADER + length ? data[OOB_HEADER + length] : 0;

    return !memcmp(data + OOB_HEADER, command, length) && (after == 0 || after == ' ' || after == '\n' || after == '"');
}

static void dvar_value(const char* name, char* out, size_t size)
{
    out[0] = 0;
    iw_dvar_text(iw_dvar_find(name), IW_DVAR_CURRENT, out, size);
}

static bool sv_running()
{
    const uintptr_t dvar = *(const uintptr_t*)(g_base + iw6_addr::server::sv_running);
    return dvar && *(const uint8_t*)(dvar + IW_DVAR_CURRENT);
}

static void count_clients(int* humans, int* bots)
{
    *humans = 0;
    *bots = 0;

    const int count = *(const int32_t*)(g_base + iw6_addr::server::svs_clientCount);
    const uintptr_t clients = *(const uintptr_t*)(g_base + iw6_addr::server::svs_clients);

    if (!clients || count <= 0 || count > CLIENTS_MAX)
        return;

    for (int slot = 0; slot < count; ++slot)
    {
        const uintptr_t client = clients + CLIENT_STRIDE * (size_t)slot;

        if (*(const int32_t*)client < CLIENT_CONNECTED)
            continue;

        if (*(const int32_t*)(client + CLIENT_BOT))
            ++*bots;
        else
            ++*humans;
    }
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
    int humans = 0;
    int bots = 0;

    dvar_value("sv_hostname", hostname, sizeof(hostname));
    dvar_value("mapname", mapname, sizeof(mapname));
    dvar_value("g_gametype", gametype, sizeof(gametype));
    dvar_value("sv_motd", motd, sizeof(motd));
    dvar_value("g_password", password, sizeof(password));
    count_clients(&humans, &bots);

    if (!hostname[0])
        dvar_value("name", hostname, sizeof(hostname));

    const int max_clients = *(const int32_t*)(g_base + iw6_addr::server::svs_clientCount);
    char info[INFO_MAX];
    int used = 0;

    escape_value(hostname, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\gamename\\%s\\hostname\\%s", GAME_NAME, clean);
    escape_value(gametype, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\gametype\\%s", clean);
    escape_value(motd, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\sv_motd\\%s", clean);
    escape_value(mapname, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\xuid\\%s\\mapname\\%s\\isPrivate\\%d\\clients\\%d\\bots\\%d\\sv_maxclients\\%d\\protocol\\%s\\shortversion\\%s",
        identity_ready(0) ? identity_xuid_text(0) : "0", clean, password[0] ? 1 : 0, humans, bots, max_clients > 0 ? max_clients : CLIENTS_MAX, PC_PROTOCOL, SHORT_VERSION);

    const uint32_t protocol = ((protocol_version_t)(g_base + iw6_addr::server::SV_GetProtocolVersion))();
    const int32_t sum = *(const int32_t*)(g_base + iw6_addr::server::sv_checksum);
    const uintptr_t def = ((ddl_get_def_t)(g_base + iw6_addr::profile::DDL_GetDef))(PLAYERDATA_DEF, PLAYERDATA_SIZE);

    spin_lock(&g_lock);
    memcpy(g_info, info, sizeof(g_info));
    memcpy(g_server_password, password, sizeof(g_server_password));
    snprintf(g_protocol, sizeof(g_protocol), "%d", (int32_t)protocol);
    snprintf(g_checksum, sizeof(g_checksum), "%d", sum);

    if (def)
        snprintf(g_statver, sizeof(g_statver), "%d %u", (int32_t)((ddl_number_t)(g_base + iw6_addr::server::DDL_GetVersion))(def),
            ((ddl_number_t)(g_base + iw6_addr::server::DDL_GetChecksum))(def));

    spin_unlock(&g_lock);
}

static void forget_peers()
{
    spin_lock(&g_lock);
    memset(g_peers, 0, sizeof(g_peers));
    spin_unlock(&g_lock);
}

void iw6_host_frame()
{
    net_adr_t target;
    const bool hosting = sv_running() && !iw6_join_target(&target);

    if (!hosting)
    {
        if (g_hosting)
        {
            g_hosting = false;
            g_hosted_map[0] = 0;
            forget_peers();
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

    if (mapname[0] && strcmp(mapname, g_hosted_map))
    {
        snprintf(g_hosted_map, sizeof(g_hosted_map), "%s", mapname);

        net_adr_t local;
        const bool known = net_local_address(&local);

        if (known)
            printf("[host] hosting %s, an IW6x PC can join with: connect %u.%u.%u.%u:%u\n", mapname, local.ip[0], local.ip[1], local.ip[2], local.ip[3], GAME_PORT);
        else
            printf("[host] hosting %s, an IW6x PC can join with this console's address and port %u\n", mapname, GAME_PORT);
    }

    g_hosting = true;
}

bool iw6_host_active()
{
    return g_hosting;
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

bool iw6_host_peer(const void* sockaddr)
{
    uint8_t ip[4];
    uint16_t port = 0;

    if (!g_hosting || !net_sockaddr_read(sockaddr, ip, &port))
        return false;

    const uint64_t now = sceKernelGetProcessTime();

    spin_lock(&g_lock);
    const peer_t* const peer = find_peer(ip, port);
    const bool known = peer && time_since(now, peer->seen) < PEER_TTL_US;
    spin_unlock(&g_lock);

    return known;
}

bool iw6_host_pc_client(const void* client)
{
    if (!g_hosting || !client)
        return false;

    const uint8_t* const record = (const uint8_t*)client;
    uint16_t port = 0;

    memcpy(&port, record + CLIENT_PORT, sizeof(port));

    const uint16_t swapped = (uint16_t)((port >> 8) | (port << 8));
    bool pc = false;

    spin_lock(&g_lock);

    for (const peer_t& peer : g_peers)
    {
        if (peer.used && peer.joined && (peer.port == port || peer.port == swapped) && !memcmp(peer.ip, record + CLIENT_ADDRESS, 4))
        {
            pc = true;
            break;
        }
    }

    spin_unlock(&g_lock);

    return pc;
}

bool iw6_host_pc_client_num(int num)
{
    if (!g_hosting)
        return false;

    const int count = *(const int32_t*)(g_base + iw6_addr::server::svs_clientCount);
    const uintptr_t clients = *(const uintptr_t*)(g_base + iw6_addr::server::svs_clients);

    if (!clients || num < 0 || num >= count || num >= CLIENTS_MAX)
        return false;

    return iw6_host_pc_client((const void*)(clients + CLIENT_STRIDE * (size_t)num));
}

static void answer_info(int s, const uint8_t* data, size_t size, const void* from, uint32_t from_size, send_raw_t send)
{
    char challenge[128] = {};
    size_t at = OOB_HEADER + sizeof("getInfo") - 1;

    while (at < size && data[at] == ' ')
        ++at;

    size_t length = 0;

    while (at < size && data[at] > ' ' && data[at] < 0x7F && length + 1 < sizeof(challenge))
        challenge[length++] = (char)data[at++];

    char escaped[128];
    escape_value(challenge, escaped, sizeof(escaped));

    spin_lock(&g_lock);
    memset(g_packet, 0xFF, OOB_HEADER);
    const int written = snprintf((char*)g_packet + OOB_HEADER, sizeof(g_packet) - OOB_HEADER, "infoResponse\n\\challenge\\%s%s", escaped, g_info);
    spin_unlock(&g_lock);

    if (written > 0 && (size_t)written < sizeof(g_packet) - OOB_HEADER)
        send(s, g_packet, OOB_HEADER + (size_t)written, 0, from, from_size);
}

static bool replace_info(const char* key, const char* value)
{
    if (!value[0] || !info_set(g_userinfo, strlen(g_userinfo), key, value, g_scratch, sizeof(g_scratch)) || strlen(g_scratch) >= sizeof(g_userinfo))
        return false;

    memcpy(g_userinfo, g_scratch, strlen(g_scratch) + 1);
    return true;
}

static size_t plain_connect(const uint8_t* data, size_t size, uint8_t* out, size_t capacity)
{
    if (!connect_unwrap(data, size, &g_args) || g_args.argc < 3 || strlen(g_args.argv[2]) >= sizeof(g_userinfo))
    {
        printf("[host] a PC connect packet (%u bytes) could not be read\n", (unsigned)size);
        return 0;
    }

    memcpy(g_userinfo, g_args.argv[2], strlen(g_args.argv[2]) + 1);

    char sent[sizeof(g_server_password)] = {};
    char wanted[sizeof(g_server_password)];

    info_get(g_userinfo, strlen(g_userinfo), "password", sent, sizeof(sent));
    spin_lock(&g_lock);
    memcpy(wanted, g_server_password, sizeof(wanted));
    spin_unlock(&g_lock);

    if (wanted[0] && strcmp(sent, wanted))
    {
        char name[64] = {};
        info_get(g_userinfo, strlen(g_userinfo), "name", name, sizeof(name));
        printf("[host] %s was turned away: %s server password\n", name[0] ? name : "a PC player", sent[0] ? "wrong" : "no");
        g_wrong_password = true;
        return 0;
    }

    char protocol[16];
    char sum[16];
    char statver[32];

    spin_lock(&g_lock);
    memcpy(protocol, g_protocol, sizeof(protocol));
    memcpy(sum, g_checksum, sizeof(sum));
    memcpy(statver, g_statver, sizeof(statver));
    spin_unlock(&g_lock);

    replace_info("protocol", protocol);
    replace_info("checksum", sum);
    replace_info("statver", statver);

    if (capacity <= OOB_HEADER)
        return 0;

    memset(out, 0xFF, OOB_HEADER);
    const int written = snprintf((char*)out + OOB_HEADER, capacity - OOB_HEADER, "%s %s \"%s\"", g_args.argv[0], g_args.argv[1], g_userinfo);

    if (written <= 0 || (size_t)written >= capacity - OOB_HEADER)
        return 0;

    char name[64] = {};
    info_get(g_userinfo, strlen(g_userinfo), "name", name, sizeof(name));
    printf("[host] %s is joining from a PC\n", name[0] ? name : "a player");

    return OOB_HEADER + (size_t)written;
}

int iw6_host_inbound(int s, uint8_t* buffer, uint64_t capacity, int received, const void* from, uint32_t from_size, send_raw_t send)
{
    if (!g_hosting || received <= 0 || !from)
        return received;

    size_t size = (size_t)received;
    uint8_t ip[4];
    uint16_t port = 0;

    if (!net_sockaddr_read(from, ip, &port))
        return received;

    spin_lock(&g_lock);
    const bool pc_peer = find_peer(ip, port) != nullptr;
    spin_unlock(&g_lock);

    if (!pc_peer && trailer_valid(buffer, size))
        return received;

    if (oob_is(buffer, size, "getInfo"))
    {
        spin_lock(&g_lock);
        note_peer(ip, port);
        spin_unlock(&g_lock);

        answer_info(s, buffer, size, from, from_size, send);
        return 0;
    }

    spin_lock(&g_lock);
    peer_t* const peer = note_peer(ip, port);
    spin_unlock(&g_lock);

    if (oob_is(buffer, size, "connect"))
    {
        g_wrong_password = false;

        const size_t plain = plain_connect(buffer, size, g_packet, sizeof(g_packet));

        if (g_wrong_password)
        {
            memset(g_packet, 0xFF, OOB_HEADER);
            memcpy(g_packet + OOB_HEADER, WRONG_PASSWORD_REPLY, sizeof(WRONG_PASSWORD_REPLY) - 1);
            send(s, g_packet, OOB_HEADER + sizeof(WRONG_PASSWORD_REPLY) - 1, 0, from, from_size);
            return 0;
        }

        if (!plain || plain + TRAILER > capacity)
            return 0;

        memcpy(buffer, g_packet, plain);
        size = plain;
        peer->joined = true;
    }
    else if (oob_is(buffer, size, "stats") && size > STATS_PC_HEADER)
    {
        const uint8_t sent = buffer[12] & 1;
        const uint8_t block = buffer[13];

        memmove(buffer + STATS_HEADER, buffer + STATS_PC_HEADER, size - STATS_PC_HEADER);
        buffer[10] = sent;
        buffer[11] = block;
        size -= STATS_PC_HEADER - STATS_HEADER;
    }
    else if (oob_is(buffer, size, "syncData") && size >= SYNC_DATA_QPORT + QPORT)
    {
        memmove(buffer + SYNC_DATA_QPORT, buffer + SYNC_DATA_QPORT + QPORT, size - SYNC_DATA_QPORT - QPORT);
        size -= QPORT;
    }
    else if (!net_is_oob(buffer, size) && size > SEQUENCE + QPORT)
    {
        memmove(buffer + SEQUENCE, buffer + SEQUENCE + QPORT, size - SEQUENCE - QPORT);
        size -= QPORT;
    }

    const size_t delivered = add_trailer(buffer, size, (size_t)capacity);

    return delivered ? (int)delivered : 0;
}

size_t iw6_host_outbound(const uint8_t* data, size_t size, const void* to)
{
    uint8_t ip[4];
    uint16_t port = 0;

    if (!iw6_host_peer(to) || size <= TRAILER || !trailer_valid(data, size) || !net_sockaddr_read(to, ip, &port))
        return 0;

    return size - TRAILER;
}

bool iw6_host_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool search = patch_value<uint32_t>(g_base + iw6_addr::net::CL_LanSearch_portA, GAME_PORT) &&
                        patch_value<uint32_t>(g_base + iw6_addr::net::CL_LanSearch_portB, GAME_PORT);

    if (!search)
        printf("[host] the LAN search port could not be patched, consoles without CoD-x may show up\n");

    return search;
}
