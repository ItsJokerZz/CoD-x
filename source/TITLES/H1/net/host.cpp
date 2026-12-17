#include "TITLES/H1/includes.hpp"

static constexpr size_t TRAILER = 3;
static constexpr uint8_t TRAILER_TO_SERVER = 0x20;
static constexpr uint32_t CHECKSUM_SEED = 0xE81C7FB6u;
static constexpr size_t OOB_HEADER = 4;
static constexpr size_t SEQUENCE = 4;
static constexpr size_t QPORT = 2;
static constexpr size_t STATS_INDEX = 10;
static constexpr size_t STATS_PC_PAD = 2;
static constexpr size_t PACKET_MAX = 4096;
static constexpr size_t INFO_MAX = 1024;
static constexpr int PEERS_MAX = 18;
static constexpr uint64_t PEER_TTL_US = 120ull * 1000 * 1000;
static constexpr int INFO_REFRESH_FRAMES = 30;
static constexpr int HOST_RECEIVE_GUARD = 16;
static constexpr int CLIENTS_MAX = 18;
static constexpr size_t CLIENT_STRIDE = 947840;
static constexpr size_t CLIENT_ADDRESS_TYPE = 48;
static constexpr size_t CLIENT_ADDRESS = 52;
static constexpr size_t CLIENT_PORT = 56;
static constexpr int32_t NETADR_BOT = 0;
static constexpr int32_t NETADR_LAN = 3;
static constexpr uint8_t LOCAL_IDS[] = { 0, 1, 3 };
static constexpr int IDENTITY_SLOT = 0;
static constexpr int PC_PROTOCOL = 2;
static constexpr int PLAYMODE_CORE = 2;
static constexpr char GAME_NAME[] = "H1";
static constexpr char DEFAULT_PORT[] = "27016";
static constexpr size_t DVAR_VALUE = 16;
static constexpr uint32_t PROTOCOL_BASE = 0x1C6007Fu;
static constexpr uint32_t PROTOCOL_UNSET = 0xF9C6007Fu;
static constexpr uint16_t PLAYLIST_FORCED = 0x7FFC;
static constexpr uint16_t PLAYLIST_UNSET_FIRST = 0x7FFD;
static constexpr uint16_t PLAYLIST_UNSET_COUNT = 3;
static constexpr uint32_t PLAYLIST_MODULO = 31;
static constexpr uint32_t PLAYLIST_SHIFT = 27;
static constexpr char KEY_PROTOCOL[] = "0x24525655";
static constexpr char KEY_CHECKSUM[] = "0x25C20F76";
static constexpr char KEY_PASSWORD[] = "0x100A5EE4";
static constexpr char KEY_NAME[] = "0xCE3A6324";
static constexpr char CONNECT_RESPONSE[] = "connectResponse";
static constexpr unsigned RESPONSE_COUNT_BITS[] = { 5, 5, 5, 3 };
static constexpr unsigned RESPONSE_INDEX_BITS[] = { 8, 12, 5, 12 };
static constexpr unsigned RESPONSE_CAPACITY[] = { 18, 18, 18, 4 };
static constexpr unsigned RESPONSE_MAX_INDEX[] = { 256, 3072, 32, 3361 };
static constexpr unsigned RESPONSE_MASK_BITS = 31;
static constexpr unsigned RESPONSE_EXTRA_BITS = 9;
static constexpr uint32_t BROADCAST = 0xFFFFFFFFu;
static constexpr uint8_t UNREGISTERED_ALLOWED[] = { 0xEB };
static constexpr uint8_t PARTY_ADDRESS_SKIPPED[] = { 0xE9, 0x3E, 0xFE, 0xFF, 0xFF };
static constexpr uint8_t SEND_TO_ADDRESS[] = { 0x8B, 0x45, 0x14, 0x89, 0x85, 0xD4, 0xFA, 0xFF, 0xFF, 0x90 };
static constexpr char WRONG_PASSWORD_REPLY[] = "error\nInvalid server password.";

using recvfrom_t = int (*)(int s, void* buf, uint64_t len, int flags, void* from, void* from_len);
using sendto_t = int (*)(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len);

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

static uintptr_t g_base = 0;
static volatile int g_lock = 0;
static volatile bool g_hosting = false;
static peer_t g_peers[PEERS_MAX] = {};
static char g_info[INFO_MAX] = {};
static char g_protocol[16] = {};
static char g_checksum[16] = {};
static char g_server_password[64] = {};
static bool g_wrong_password = false;
static int g_info_frames = 0;
static char g_hosted_map[64] = {};
static uint8_t g_packet[PACKET_MAX];
static uint8_t g_out[PACKET_MAX];
static console_args_t g_args;
static char g_userinfo[INFO_MAX];
static char g_scratch[INFO_MAX];
static void* sceNetRecvfrom_s = nullptr;
static void* sendto_s = nullptr;

static uint16_t packet_checksum(const uint8_t* data, size_t size)
{
    uint32_t sum = 0;
    size_t at = 0;

    for (; at + 1 < size; at += 2)
        sum += (uint32_t)((data[at] << 8) | data[at + 1]);

    if (at < size)
        sum += data[at];

    sum ^= CHECKSUM_SEED;

    while (sum >> 16)
        sum = (sum >> 16) + (sum & 0xFFFF);

    return (uint16_t)~sum;
}

static bool trailer_valid(const uint8_t* data, size_t size)
{
    if (size < TRAILER)
        return false;

    const size_t body = size - TRAILER;

    return packet_checksum(data, body) == (uint16_t)((data[body] << 8) | data[body + 1]);
}

static size_t add_trailer(uint8_t* data, size_t size, size_t capacity, uint8_t mark)
{
    if (size + TRAILER >= capacity)
        return 0;

    const uint16_t sum = packet_checksum(data, size);

    data[size] = (uint8_t)(sum >> 8);
    data[size + 1] = (uint8_t)sum;
    data[size + 2] = mark;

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

static bool engine_socket(int s)
{
    const int32_t socket = *(const int32_t*)(g_base + h1_addr::net::ipSocket);
    return socket != 0 && s == socket;
}

static bool hosting_match()
{
    if (!iw_dvar_on("sv_running", false) || iw_dvar_on("codx_pc_server", false))
        return false;

    char map[64];
    dvar_value("mapname", map, sizeof(map));

    return map[0] && h1_hosting_match();
}

static int client_slots()
{
    const int count = *(const int32_t*)(g_base + h1_addr::server::svs_numclients);
    return count > 0 && count <= CLIENTS_MAX ? count : 0;
}

static void count_clients(int* humans, int* bots)
{
    *humans = 0;
    *bots = 0;

    const int count = client_slots();
    const uintptr_t clients = *(const uintptr_t*)(g_base + h1_addr::server::svsClients);

    if (!clients)
        return;

    for (int slot = 0; slot < count; ++slot)
    {
        const uintptr_t client = clients + CLIENT_STRIDE * (size_t)slot;

        if (!*(const int32_t*)client)
            continue;

        if (*(const int32_t*)(client + CLIENT_ADDRESS_TYPE) == NETADR_BOT)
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

static uint32_t console_protocol()
{
    const uintptr_t forced_dvar = *(const uintptr_t*)(g_base + h1_addr::server::protocolOverride);
    const bool forced = forced_dvar && *(const uint8_t*)(forced_dvar + DVAR_VALUE);
    const uint16_t playlist = forced ? PLAYLIST_FORCED : *(const uint16_t*)(g_base + h1_addr::online::playlistVersion);

    if (!forced && (uint16_t)(playlist - PLAYLIST_UNSET_FIRST) < PLAYLIST_UNSET_COUNT)
        return PROTOCOL_UNSET;

    return PROTOCOL_BASE | ((uint32_t)(playlist % PLAYLIST_MODULO) << PLAYLIST_SHIFT);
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

    const int max_clients = client_slots();
    char info[INFO_MAX];
    int used = 0;

    escape_value(hostname, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\gamename\\%s\\hostname\\%s", GAME_NAME, clean);
    escape_value(gametype, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\gametype\\%s", clean);
    escape_value(motd, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\sv_motd\\%s", clean);
    escape_value(mapname, clean, sizeof(clean));
    used += snprintf(info + used, sizeof(info) - (size_t)used, "\\xuid\\%s\\mapname\\%s\\isPrivate\\%d\\clients\\%d\\bots\\%d\\sv_maxclients\\%d\\protocol\\%d\\playmode\\%d\\sv_running\\1\\dedicated\\0",
        identity_ready(IDENTITY_SLOT) ? identity_xuid_text(IDENTITY_SLOT) : "0", clean, password[0] ? 1 : 0, humans, bots, max_clients > 0 ? max_clients : CLIENTS_MAX, PC_PROTOCOL, PLAYMODE_CORE);

    const uint32_t protocol = console_protocol();
    const uint32_t sum = *(const uint32_t*)(g_base + h1_addr::server::sv_checksum);

    spin_lock(&g_lock);
    memcpy(g_info, info, sizeof(g_info));
    memcpy(g_server_password, password, sizeof(g_server_password));
    snprintf(g_protocol, sizeof(g_protocol), "%u", protocol);
    if (sum)
        snprintf(g_checksum, sizeof(g_checksum), "%u", sum);
    else
        g_checksum[0] = 0;
    spin_unlock(&g_lock);
}

static void forget_peers()
{
    spin_lock(&g_lock);
    memset(g_peers, 0, sizeof(g_peers));
    spin_unlock(&g_lock);
}

void h1_host_frame()
{
    const bool hosting = hosting_match();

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

        char port[16];
        dvar_value("net_port", port, sizeof(port));

        net_adr_t local;

        if (net_local_address(&local))
            printf("[host] hosting %s, an h1-mod PC can join with: connect %u.%u.%u.%u:%s\n", mapname, local.ip[0], local.ip[1], local.ip[2], local.ip[3], port[0] ? port : DEFAULT_PORT);
        else
            printf("[host] hosting %s, an h1-mod PC can join with this console's address and port %s\n", mapname, port[0] ? port : DEFAULT_PORT);
    }

    g_hosting = true;
}

bool h1_host_active()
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

static void give_local_id(peer_t* peer)
{
    if (peer->has_id)
        return;

    const uint64_t now = sceKernelGetProcessTime();

    for (uint8_t id : LOCAL_IDS)
    {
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

    peer->local_id = LOCAL_IDS[0];
    peer->has_id = true;
    printf("[host] more PCs than the game can tell apart are connecting, some may be mixed up\n");
}

static bool joined_pc(const uint8_t ip[4], uint16_t raw_port)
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

bool h1_host_pc_client(const void* client)
{
    if (!g_hosting || !client)
        return false;

    const uint8_t* const record = (const uint8_t*)client;

    if (*(const int32_t*)(record + CLIENT_ADDRESS_TYPE) != NETADR_LAN)
        return false;

    uint16_t port = 0;
    memcpy(&port, record + CLIENT_PORT, sizeof(port));

    return joined_pc(record + CLIENT_ADDRESS, port);
}

bool h1_host_pc_address(const h1_netadr_t* address)
{
    return g_hosting && address && address->type == NETADR_LAN && joined_pc(address->ip, address->port);
}

static void answer_info(int s, const uint8_t* data, size_t size, const void* from, uint32_t from_size)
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
        ((sendto_t)sendto_s)(s, g_packet, OOB_HEADER + (size_t)written, 0, from, from_size);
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

    info_get(g_userinfo, strlen(g_userinfo), KEY_PASSWORD, sent, sizeof(sent));
    spin_lock(&g_lock);
    memcpy(wanted, g_server_password, sizeof(wanted));
    spin_unlock(&g_lock);

    if (wanted[0] && strcmp(sent, wanted))
    {
        char name[64] = {};
        info_get(g_userinfo, strlen(g_userinfo), KEY_NAME, name, sizeof(name));
        printf("[host] %s was turned away: %s server password\n", name[0] ? name : "a PC player", sent[0] ? "wrong" : "no");
        g_wrong_password = true;
        return 0;
    }

    char protocol[16];
    char sum[16];

    spin_lock(&g_lock);
    memcpy(protocol, g_protocol, sizeof(protocol));
    memcpy(sum, g_checksum, sizeof(sum));
    spin_unlock(&g_lock);

    replace_info(KEY_PROTOCOL, protocol);
    replace_info(KEY_CHECKSUM, sum);

    if (capacity <= OOB_HEADER)
        return 0;

    memset(out, 0xFF, OOB_HEADER);
    const int written = snprintf((char*)out + OOB_HEADER, capacity - OOB_HEADER, "%s %s \"%s\"", g_args.argv[0], g_args.argv[1], g_userinfo);

    if (written <= 0 || (size_t)written >= capacity - OOB_HEADER)
        return 0;

    char name[64] = {};
    info_get(g_userinfo, strlen(g_userinfo), KEY_NAME, name, sizeof(name));
    printf("[host] %s is joining from a PC\n", name[0] ? name : "a player");

    return OOB_HEADER + (size_t)written;
}

static int inbound(int s, uint8_t* buffer, uint64_t capacity, int received, const void* from, uint32_t from_size)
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

        answer_info(s, buffer, size, from, from_size);
        return 0;
    }

    spin_lock(&g_lock);
    peer_t* const peer = note_peer(ip, port);
    give_local_id(peer);
    const uint8_t mark = (uint8_t)(TRAILER_TO_SERVER | peer->local_id);
    spin_unlock(&g_lock);

    if (oob_is(buffer, size, "connect"))
    {
        g_wrong_password = false;

        const size_t plain = plain_connect(buffer, size, g_packet, sizeof(g_packet));

        if (g_wrong_password)
        {
            memset(g_packet, 0xFF, OOB_HEADER);
            memcpy(g_packet + OOB_HEADER, WRONG_PASSWORD_REPLY, sizeof(WRONG_PASSWORD_REPLY) - 1);
            ((sendto_t)sendto_s)(s, g_packet, OOB_HEADER + sizeof(WRONG_PASSWORD_REPLY) - 1, 0, from, from_size);
            return 0;
        }

        if (!plain || plain + TRAILER >= capacity)
            return 0;

        memcpy(buffer, g_packet, plain);
        size = plain;
        peer->joined = true;
    }
    else if (oob_is(buffer, size, "stats") && size > STATS_INDEX + STATS_PC_PAD)
    {
        memmove(buffer + STATS_INDEX, buffer + STATS_INDEX + STATS_PC_PAD, size - STATS_INDEX - STATS_PC_PAD);
        size -= STATS_PC_PAD;
    }
    else if (!net_is_oob(buffer, size) && size > SEQUENCE + QPORT)
    {
        memmove(buffer + SEQUENCE, buffer + SEQUENCE + QPORT, size - SEQUENCE - QPORT);
        size -= QPORT;
    }

    const size_t delivered = add_trailer(buffer, size, (size_t)capacity, mark);

    return delivered ? (int)delivered : 0;
}

static int sceNetRecvfrom_d(int s, void* buf, uint64_t len, int flags, void* from, void* from_len)
{
    int result = ((recvfrom_t)sceNetRecvfrom_s)(s, buf, len, flags, from, from_len);

    if (result <= 0 || !buf || !g_hosting || !engine_socket(s))
        return result;

    for (int guard = 0; guard < HOST_RECEIVE_GUARD && result > 0; ++guard)
    {
        const uint32_t from_size = from_len ? *(const uint32_t*)from_len : sizeof(SceNetSockaddrIn);
        const int delivered = inbound(s, (uint8_t*)buf, len, result, from, from_size);

        if (delivered > 0)
            return delivered;

        result = ((recvfrom_t)sceNetRecvfrom_s)(s, buf, len, flags, from, from_len);
    }

    return result;
}

static bool read_bits(const uint8_t* data, size_t size, size_t* bit, unsigned width, uint32_t* value)
{
    if (*bit + width > size * 8)
        return false;

    *value = 0;

    for (unsigned i = 0; i < width; ++i, ++*bit)
        *value |= (uint32_t)((data[*bit / 8] >> (*bit % 8)) & 1) << i;

    return true;
}

static size_t shrink_connect_response(const uint8_t* data, size_t size, uint8_t* out, size_t capacity)
{
    const size_t header = OOB_HEADER + sizeof(CONNECT_RESPONSE);
    size_t bit = header * 8;
    uint32_t present = 0;

    if (size < header || size > capacity || !read_bits(data, size, &bit, 1, &present))
        return 0;

    if (!present)
    {
        memcpy(out, data, size);
        return size;
    }

    for (unsigned list = 0; list < 4; ++list)
    {
        uint32_t count = 0;

        if (!read_bits(data, size, &bit, RESPONSE_COUNT_BITS[list], &count) || count > RESPONSE_CAPACITY[list])
            return 0;

        for (uint32_t i = 0; i < count; ++i)
        {
            uint32_t index = 0;

            if (!read_bits(data, size, &bit, RESPONSE_INDEX_BITS[list], &index) || index + 1 > RESPONSE_MAX_INDEX[list])
                return 0;
        }
    }

    const size_t mask_start = bit;
    uint32_t extra = 0;
    uint32_t mask = 0;

    if (!read_bits(data, size, &bit, RESPONSE_EXTRA_BITS, &extra) || !read_bits(data, size, &bit, RESPONSE_MASK_BITS, &mask) || (bit + 7) / 8 != size)
        return 0;

    const size_t result = (mask_start + RESPONSE_MASK_BITS + 7) / 8;

    memset(out, 0, result);

    for (size_t i = 0; i < mask_start; ++i)
        out[i / 8] |= (uint8_t)(((data[i / 8] >> (i % 8)) & 1) << (i % 8));

    for (unsigned i = 0; i < RESPONSE_MASK_BITS; ++i)
    {
        const size_t target = mask_start + i;
        out[target / 8] |= (uint8_t)(((mask >> i) & 1) << (target % 8));
    }

    return result;
}

static void note_disconnect(const uint8_t* data, size_t size, const uint8_t ip[4], uint16_t port)
{
    if (oob_is(data, size, "disconnect"))
        printf("[host] the server told the PC at %u.%u.%u.%u:%u to disconnect\n", ip[0], ip[1], ip[2], ip[3], port);
}

static int sendto_d(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len)
{
    const sendto_t send = (sendto_t)sendto_s;
    uint8_t ip[4];
    uint16_t port = 0;

    if (!buf || !to || to_len < sizeof(SceNetSockaddrIn) || !engine_socket(s) || !net_sockaddr_read(to, ip, &port))
        return send(s, buf, len, flags, to, to_len);

    spin_lock(&g_lock);
    const bool pc = g_hosting && find_peer(ip, port) != nullptr;
    spin_unlock(&g_lock);

    if (!pc)
    {
        SceNetSockaddrIn broadcast;
        memcpy(&broadcast, to, sizeof(broadcast));
        broadcast.sin_addr.s_addr = BROADCAST;
        return send(s, buf, len, flags, &broadcast, sizeof(broadcast));
    }

    const uint8_t* const data = (const uint8_t*)buf;

    if (len <= TRAILER || len > PACKET_MAX || !trailer_valid(data, (size_t)len))
        return send(s, buf, len, flags, to, to_len);

    const size_t size = (size_t)len - TRAILER;

    note_disconnect(data, size, ip, port);

    if (oob_is(data, size, CONNECT_RESPONSE))
    {
        spin_lock(&g_lock);
        const size_t shrunk = shrink_connect_response(data, size, g_out, sizeof(g_out));
        const int sent = shrunk ? send(s, g_out, shrunk, flags, to, to_len) : -1;
        spin_unlock(&g_lock);

        if (!shrunk)
            printf("[host] a connect response for a PC could not be converted\n");

        return sent < 0 ? sent : (int)len;
    }

    const int sent = send(s, buf, size, flags, to, to_len);
    return sent < 0 ? sent : (int)len;
}

bool h1_host_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool recv = HOOK_POINTER(sceNetRecvfrom, g_base + h1_addr::net::imp_sceNetRecvfrom);
    const bool send = HOOK_POINTER(sendto, g_base + h1_addr::net::imp_sendto);
    const bool direct = recv && send && patch_code(g_base + h1_addr::net::NET_SendPacket_broadcastAddress, SEND_TO_ADDRESS, sizeof(SEND_TO_ADDRESS));
    const bool open = patch_code(g_base + h1_addr::server::SV_DirectConnect_unregisteredJz, UNREGISTERED_ALLOWED, sizeof(UNREGISTERED_ALLOWED)) &&
                      patch_code(g_base + h1_addr::server::SV_UserinfoChanged_partyAddressDrop, PARTY_ADDRESS_SKIPPED, sizeof(PARTY_ADDRESS_SKIPPED));

    if (!recv || !send || !direct)
        printf("[host] PC packets: receive %s, send %s, direct replies %s\n", recv ? "on" : "FAILED", send ? "on" : "FAILED", direct ? "on" : "FAILED");

    if (!open)
        printf("[host] connects from outside the party could not be allowed, PCs cannot join private matches\n");

    return recv && send && direct && open;
}
