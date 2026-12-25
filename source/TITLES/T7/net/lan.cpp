#include "TITLES/T7/includes.hpp"

static constexpr char HELLO[] = "codxhello";
static constexpr char HELLO_REPLY[] = "codxhelloack";
static constexpr char LOBBY[] = "codxlobby";
static constexpr size_t LOBBY_SIZE_MAX = 1300;
static constexpr int PEERS_MAX = 64;
static constexpr uint64_t HELLO_EVERY_US = 4ull * 1000 * 1000;
static constexpr uint64_t PEER_TTL_US = 30ull * 1000 * 1000;
static constexpr uint16_t HELLO_PORTS[] = { 27017, 27018, 27019, 27020, 3074 };
static constexpr int32_t NA_RAWIP = 3;
static constexpr int32_t NA_IP = 4;
static constexpr size_t ADR_TYPE = 8;
static constexpr size_t ADR_SIZE = 16;
static constexpr int DROPS_SHOWN = 8;

struct peer_t
{
    uint8_t  ip[4];
    uint16_t port;
    uint64_t seen;
    bool     used;
};

static peer_t g_peers[PEERS_MAX] = {};
static volatile int g_lock = 0;
static uint64_t g_hello_at = 0;
static uint8_t g_dropped[DROPS_SHOWN][4] = {};
static int g_dropped_count = 0;
static void* LobbyMsg_HandlePacket_s = nullptr;

static void send_text(const uint8_t ip[4], uint16_t port, const char* text)
{
    uint8_t packet[NET_OOB_HEADER + 32];
    SceNetSockaddrIn to;
    const size_t length = strlen(text);

    memset(packet, 0xFF, NET_OOB_HEADER);
    memcpy(packet + NET_OOB_HEADER, text, length);
    net_sockaddr_make(ip, port, &to);
    t7_wire_send_raw(packet, NET_OOB_HEADER + length, &to, sizeof(to));
}

static void note_peer(const uint8_t ip[4], uint16_t port)
{
    const uint64_t now = sceKernelGetProcessTime();
    int slot = -1;
    uint64_t oldest = UINT64_MAX;

    spin_lock(&g_lock);

    for (int i = 0; i < PEERS_MAX; ++i)
    {
        if (g_peers[i].used && !memcmp(g_peers[i].ip, ip, 4))
        {
            slot = i;
            break;
        }

        const uint64_t age = g_peers[i].used ? g_peers[i].seen : 0;

        if (age < oldest)
        {
            oldest = age;
            slot = i;
        }
    }

    if (slot >= 0)
    {
        memcpy(g_peers[slot].ip, ip, 4);
        g_peers[slot].port = port;
        g_peers[slot].seen = now;
        g_peers[slot].used = true;
    }

    spin_unlock(&g_lock);
}

bool t7_lan_known(const uint8_t ip[4])
{
    const uint64_t now = sceKernelGetProcessTime();
    bool known = false;

    spin_lock(&g_lock);

    for (const peer_t& peer : g_peers)
        if (peer.used && !memcmp(peer.ip, ip, 4) && time_since(now, peer.seen) < PEER_TTL_US)
        {
            known = true;
            break;
        }

    spin_unlock(&g_lock);

    return known;
}

bool t7_lan_send(const uint8_t ip[4], const void* data, size_t size)
{
    uint8_t packet[NET_OOB_HEADER + sizeof(LOBBY) + LOBBY_SIZE_MAX];
    SceNetSockaddrIn to;
    uint16_t port = 0;

    if (size > LOBBY_SIZE_MAX)
        return false;

    spin_lock(&g_lock);

    for (const peer_t& peer : g_peers)
        if (peer.used && !memcmp(peer.ip, ip, 4))
            port = peer.port;

    spin_unlock(&g_lock);

    if (!port)
        return false;

    memset(packet, 0xFF, NET_OOB_HEADER);
    memcpy(packet + NET_OOB_HEADER, LOBBY, sizeof(LOBBY) - 1);
    memcpy(packet + NET_OOB_HEADER + sizeof(LOBBY) - 1, data, size);
    net_sockaddr_make(ip, port, &to);

    return t7_wire_send_raw(packet, NET_OOB_HEADER + sizeof(LOBBY) - 1 + size, &to, sizeof(to)) > 0;
}

int t7_lan_peers(uint8_t (*out)[4], int max)
{
    const uint64_t now = sceKernelGetProcessTime();
    int count = 0;

    spin_lock(&g_lock);

    for (const peer_t& peer : g_peers)
        if (peer.used && count < max && time_since(now, peer.seen) < PEER_TTL_US)
            memcpy(out[count++], peer.ip, 4);

    spin_unlock(&g_lock);

    return count;
}

static bool own_address(const uint8_t ip[4])
{
    net_adr_t local;

    return net_local_address(&local) && !memcmp(local.ip, ip, 4);
}

static bool allowed(const uint8_t ip[4])
{
    static constexpr uint8_t NONE[4] = {};

    return !memcmp(ip, NONE, 4) || ip[0] == 127 || own_address(ip) || t7_lan_known(ip) || t7_host_known_ip(ip) || t7_wire_target_ip(ip);
}

static void note_drop(const uint8_t ip[4])
{
    for (int i = 0; i < g_dropped_count; ++i)
        if (!memcmp(g_dropped[i], ip, 4))
            return;

    if (g_dropped_count >= DROPS_SHOWN)
        return;

    memcpy(g_dropped[g_dropped_count++], ip, 4);
    log_strict("lan", "%u.%u.%u.%u is a console without CoD-x, its lobby is ignored", ip[0], ip[1], ip[2], ip[3]);
}

static uint64_t LobbyMsg_HandlePacket_d(HOOK_ARGS)
{
    uint8_t adr[ADR_SIZE];
    int32_t type = 0;

    memcpy(adr, &a2, sizeof(a2));
    memcpy(adr + sizeof(a2), &a3, sizeof(a3));
    memcpy(&type, adr + ADR_TYPE, sizeof(type));

    if ((type == NA_IP || type == NA_RAWIP) && !allowed(adr))
    {
        note_drop(adr);
        return 0;
    }

    return ((hook_passthrough_t)LobbyMsg_HandlePacket_s)(HOOK_FORWARD);
}

bool t7_lan_packet(const uint8_t* packet, size_t size, const void* from)
{
    if (!packet || !from || !net_is_oob(packet, size))
        return false;

    const uint8_t* const text = packet + NET_OOB_HEADER;
    size_t length = size - NET_OOB_HEADER;

    if (length > sizeof(LOBBY) - 1 && !memcmp(text, LOBBY, sizeof(LOBBY) - 1))
    {
        uint8_t sender[4];
        uint16_t sender_port = 0;

        if (net_sockaddr_read(from, sender, &sender_port) && t7_lan_known(sender))
            t7_lobby_packet(sender, text + sizeof(LOBBY) - 1, length - (sizeof(LOBBY) - 1));

        return true;
    }

    while (length && (text[length - 1] == 0 || text[length - 1] == ' ' || text[length - 1] == '\n'))
        --length;

    const bool hello = length == sizeof(HELLO) - 1 && !memcmp(text, HELLO, length);
    const bool reply = length == sizeof(HELLO_REPLY) - 1 && !memcmp(text, HELLO_REPLY, length);

    if (!hello && !reply)
        return false;

    uint8_t ip[4];
    uint16_t port = 0;

    if (!net_sockaddr_read(from, ip, &port))
        return true;

    if (!own_address(ip))
        note_peer(ip, port);

    if (hello)
        send_text(ip, port, HELLO_REPLY);

    return true;
}

void t7_lan_hello(const uint8_t ip[4], uint16_t port)
{
    send_text(ip, port, HELLO);
}

void t7_lan_frame()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_hello_at && time_since(now, g_hello_at) < HELLO_EVERY_US)
        return;

    g_hello_at = now;

    net_adr_t local;

    if (!net_local_address(&local) || !net_adr_is_lan(local))
        return;

    const uint8_t broadcast[4] = { local.ip[0], local.ip[1], local.ip[2], 255 };

    for (const uint16_t port : HELLO_PORTS)
    {
        send_text(broadcast, port, HELLO);

        if (net_ready())
        {
            net_adr_t to;

            memcpy(to.ip, broadcast, sizeof(to.ip));
            to.port = port;
            net_send_oob(to, HELLO);
        }
    }
}

static void on_reply(const net_adr_t& from, const char*, size_t)
{
    if (!own_address(from.ip) && !t7_lan_known(from.ip))
        note_peer(from.ip, from.port);
}

bool t7_lan_install()
{
    net_on(HELLO_REPLY, on_reply);

    const bool hooked = HOOK(LobbyMsg_HandlePacket, game_offset(t7_addr::lobby::LobbyMsg_HandlePacket));

    if (!hooked)
        log_warning("lan", "Consoles without CoD-x can still see and join LAN games, a hook failed.");

    return hooked;
}
