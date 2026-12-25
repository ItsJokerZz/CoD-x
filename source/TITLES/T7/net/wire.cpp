#include "TITLES/T7/includes.hpp"

using sendto_t = int (*)(int, const void*, size_t, int, const void*, uint32_t);
using recvfrom_t = int (*)(int, void*, size_t, int, void*, uint32_t*);

static constexpr size_t CHALLENGE_LENGTH = 32;
static constexpr size_t BUNDLE_MAX = 0x4000;
static constexpr size_t DATAGRAM_MAX = 2048;
static constexpr char CONNECT_WORD[] = "connect ";
static constexpr size_t CONNECT_WORD_LENGTH = sizeof(CONNECT_WORD) - 1;
static constexpr int32_t NET_SRC_SERVER = 4;
static constexpr int RECEIVE_GUARD = 8;
static constexpr char CHALLENGE_RESPONSE[] = "getChallengeResponse ";
static constexpr char CONNECT_PREFIX[] = "connect \"";
static constexpr char PLAYER_XUID[] = "playerXuid ";
static constexpr uint16_t PC_GAME_PORT = 27017;
static constexpr char GAME_SOCKET_NAME[] = "ipsocket";

static void* sceNetSendto_s = nullptr;
static void* sceNetRecvfrom_s = nullptr;

static uintptr_t g_base = 0;
static volatile bool g_wire = false;
static uint8_t g_ip[4];
static uint16_t g_port = 0;
static char g_address[24];
static volatile bool g_bad_signature = false;
static int g_bad_signatures = 0;
static char g_name[32];
static char g_password[64];
static volatile bool g_password_refused = false;
static constexpr int SECOND_CLIENT = 1;

static uint8_t g_challenges[LOCAL_PLAYERS][CHALLENGE_LENGTH];
static volatile bool g_have_challenge[LOCAL_PLAYERS] = {};
static volatile uint8_t g_local_net_src = 0;
static SceNetId g_second_socket = -1;
static uint64_t g_fragment_id = 0;
static bool g_port_given_up = false;

static void oob_text(const uint8_t* data, size_t length, char* out, size_t capacity)
{
    size_t used = 0;

    for (size_t i = 4; i < length && used + 1 < capacity; ++i)
    {
        const uint8_t c = data[i];

        if (c == 0)
            break;

        out[used++] = (c >= 32 && c < 127) ? (char)c : (c == '\n' ? '|' : '.');
    }

    out[used] = 0;
}

static int ip_socket()
{
    return *(const int32_t*)(g_base + t7_addr::network::ipSocket);
}

static int open_second_socket()
{
    if (g_second_socket >= 0)
        return g_second_socket;

    const SceNetId s = sceNetSocket("CoD-x-second", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);

    if (s < 0)
    {
        log_warning("wire", "The second player's socket could not be made (0x%08X).", (unsigned)s);
        return -1;
    }

    const int non_blocking = 1;
    SceNetSockaddrIn local;

    memset(&local, 0, sizeof(local));

    local.sin_len = sizeof(local);
    local.sin_family = SCE_NET_AF_INET;

    if (sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &non_blocking, sizeof(non_blocking)) < 0 || sceNetBind(s, (const SceNetSockaddr*)&local, sizeof(local)) < 0)
    {
        log_warning("wire", "The second player's socket could not be set up.");
        sceNetSocketClose(s);
        return -1;
    }

    SceNetSockaddrIn name;

    memset(&name, 0, sizeof(name));

    g_second_socket = s;

    return g_second_socket;
}

static void close_second_socket()
{
    if (g_second_socket >= 0)
    {
        sceNetSocketClose(g_second_socket);
        g_second_socket = -1;
    }
}

static int socket_for(int engine_socket, int net_src)
{
    if (net_src != SECOND_CLIENT)
        return engine_socket;

    const int second = open_second_socket();

    return second >= 0 ? second : engine_socket;
}

static void on_challenge(const uint8_t* challenge, int net_src)
{
    if (net_src < 0 || net_src >= LOCAL_PLAYERS)
        return;

    memcpy(g_challenges[net_src], challenge, CHALLENGE_LENGTH);
    g_have_challenge[net_src] = true;

    int32_t* const state = t7_join_ui_field(net_src, JOIN_UI_CONN_STATE);

    if (*state == JOIN_STATE_CHALLENGING)
    {
        *state = JOIN_STATE_CONNECTING;

        if (uint8_t* const connection = t7_join_connection(net_src))
            *(int32_t*)(connection + JOIN_CONN_CONNECT_TIME) = -99999;
    }
}

static bool server_player_xuid(const uint8_t* buffer, size_t size)
{
    return size >= 4 + sizeof(PLAYER_XUID) - 1 && !memcmp(buffer + 4, PLAYER_XUID, sizeof(PLAYER_XUID) - 1);
}

static int inbound(uint8_t* buffer, size_t capacity, int length, int net_src, bool own_socket)
{
    const size_t size = (size_t)length;
    size_t message_size = 0;

    if (net_is_oob(buffer, size))
    {
        if (t7_profiles_oob(buffer, size))
            return 0;

        if (server_player_xuid(buffer, size))
            return 0;

        if (size >= 4 + sizeof(CHALLENGE_RESPONSE) - 1 + CHALLENGE_LENGTH && !memcmp(buffer + 4, CHALLENGE_RESPONSE, sizeof(CHALLENGE_RESPONSE) - 1))
        {
            on_challenge(buffer + 4 + sizeof(CHALLENGE_RESPONSE) - 1, net_src);
            return 0;
        }

        char text[96];

        oob_text(buffer, size, text, sizeof(text));

        if (strstr(text, "INVALIDPASSWORD"))
            g_password_refused = true;

        if (!strncmp(text, "error", 5))
            log_warning("wire", "The server answered: %s", text);

        if (!strncmp(text, "error", 5) && strstr(text, "Bad signature") && g_bad_signatures == 0)
        {
            ++g_bad_signatures;
            g_bad_signature = true;
            return 0;
        }

        if (size + 3 > capacity)
            return 0;

        memmove(buffer + 1, buffer, size);
        buffer[0] = (uint8_t)((net_src << 4) | NET_SRC_SERVER);
        message_size = size;
    }
    else
    {
        if (size < 2 || size + 2 > capacity)
            return 0;

        if (own_socket)
            buffer[0] = (uint8_t)((net_src << 4) | (buffer[0] & 0xF));

        message_size = size - 1;
    }

    const uint16_t checksum = net_checksum(buffer + 1, message_size);

    buffer[1 + message_size] = (uint8_t)checksum;
    buffer[2 + message_size] = (uint8_t)(checksum >> 8);

    return (int)(1 + message_size + 2);
}

static int send_connect(int s, int net_src, const uint8_t* body, size_t body_size, int flags, const void* to, uint32_t to_size)
{
    if (net_src < 0 || net_src >= LOCAL_PLAYERS || !g_have_challenge[net_src])
        return 0;

    static uint8_t bundle[BUNDLE_MAX];
    size_t bundle_size = 0;

    if (!t7_connect_build(body, body_size, g_challenges[net_src], CHALLENGE_LENGTH, net_src == 0 ? g_name : nullptr, g_password, bundle, sizeof(bundle), &bundle_size))
    {
        log_warning("wire", "The connect message of player %d could not be built.", net_src + 1);
        return 0;
    }

    const uint32_t count = (uint32_t)((bundle_size + FRAGMENT_DATA - 1) / FRAGMENT_DATA);
    const uint64_t id = ++g_fragment_id;

    for (uint32_t index = 0; index < count; ++index)
    {
        uint8_t packet[NET_OOB_HEADER + CONNECT_WORD_LENGTH + FRAGMENT_HEADER + FRAGMENT_DATA];
        size_t used = 0;

        memset(packet, 0xFF, NET_OOB_HEADER);
        used += NET_OOB_HEADER;
        memcpy(packet + used, CONNECT_WORD, CONNECT_WORD_LENGTH);
        used += CONNECT_WORD_LENGTH;
        used += fragment_write(packet + used, id, count, index, bundle, bundle_size);

        const int sent = ((sendto_t)sceNetSendto_s)(s, packet, used, flags, to, to_size);

        if (sent < 0)
            return sent;
    }

    return 0;
}

static int send_unframed(int s, const uint8_t* packet, size_t length, int flags, const void* to, uint32_t to_size)
{
    const sendto_t original = (sendto_t)sceNetSendto_s;
    const size_t message_size = length - 3;
    const uint16_t checksum = (uint16_t)(packet[length - 2] | (packet[length - 1] << 8));

    if (net_checksum(packet + 1, message_size) != checksum)
        return original(s, packet, length, flags, to, to_size);

    if (net_is_oob(packet + 1, message_size))
    {
        const int sent = original(s, packet + 1, message_size, flags, to, to_size);

        return sent < 0 ? sent : (int)length;
    }

    const int sent = original(s, packet, length - 2, flags, to, to_size);

    return sent < 0 ? sent : (int)length;
}

static int sceNetSendto_d(int s, const void* buffer, size_t length, int flags, const void* to, uint32_t to_size)
{
    const sendto_t original = (sendto_t)sceNetSendto_s;

    if (!buffer || !to || length < 3 || length > DATAGRAM_MAX || s != ip_socket())
        return original(s, buffer, length, flags, to, to_size);

    if (!g_wire || !net_sockaddr_is(to, g_ip, g_port))
    {
        if (t7_host_peer(to, false))
            return send_unframed(s, (const uint8_t*)buffer, length, flags, to, to_size);

        return original(s, buffer, length, flags, to, to_size);
    }

    const uint8_t* const packet = (const uint8_t*)buffer;
    const size_t message_size = length - 3;
    const uint16_t checksum = (uint16_t)(packet[length - 2] | (packet[length - 1] << 8));

    if (net_checksum(packet + 1, message_size) != checksum)
    {
        if (net_is_oob(packet + 1, message_size))
        {
            const int sent = original(s, packet + 1, message_size, flags, to, to_size);

            return sent < 0 ? sent : (int)length;
        }

        return original(s, buffer, length, flags, to, to_size);
    }

    const uint8_t socket_byte = packet[0];
    const uint8_t* const message = packet + 1;
    const int net_src = socket_byte & 0xF;
    const int out_socket = socket_for(s, net_src);

    if (out_socket == s)
        g_local_net_src = (uint8_t)net_src;

    if (net_is_oob(message, message_size))
    {
        if (message_size > 4 + sizeof(CONNECT_PREFIX) - 1 && !memcmp(message + 4, CONNECT_PREFIX, sizeof(CONNECT_PREFIX) - 1))
        {
            const int result = send_connect(out_socket, net_src, message, message_size, flags, to, to_size);

            return result < 0 ? result : (int)length;
        }

        const int sent = original(out_socket, message, message_size, flags, to, to_size);

        return sent < 0 ? sent : (int)length;
    }

    uint8_t out[DATAGRAM_MAX];

    out[0] = socket_byte;
    memcpy(out + 1, message, message_size);

    const int sent = original(out_socket, out, 1 + message_size, flags, to, to_size);

    return sent < 0 ? sent : (int)length;
}

static int receive_second(void* buffer, size_t capacity, int flags, void* from, uint32_t* from_size)
{
    if (g_second_socket < 0)
        return -1;

    const recvfrom_t original = (recvfrom_t)sceNetRecvfrom_s;

    for (int guard = 0; guard < RECEIVE_GUARD; ++guard)
    {
        const int received = original(g_second_socket, buffer, capacity, flags, from, from_size);

        if (received <= 0)
            return received;

        if (!net_sockaddr_is(from, g_ip, g_port))
            continue;

        const int delivered = inbound((uint8_t*)buffer, capacity, received, SECOND_CLIENT, true);

        if (delivered > 0)
            return delivered;
    }

    return -1;
}

static bool console_framed(const uint8_t* buffer, size_t size)
{
    if (size < 3)
        return false;

    const uint16_t checksum = (uint16_t)(buffer[size - 2] | (buffer[size - 1] << 8));

    return net_checksum(buffer + 1, size - 3) == checksum;
}

static int host_inbound(uint8_t* buffer, size_t capacity, int received, const void* from)
{
    const size_t size = (size_t)received;
    const bool raw_oob = net_is_oob(buffer, size);
    const bool peer = t7_host_peer(from, true);
    const bool socket_oob = !raw_oob && peer && size > 1 && net_is_oob(buffer + 1, size - 1) && !console_framed(buffer, size);

    if (raw_oob || socket_oob)
    {
        const size_t skip = socket_oob ? 1 : 0;
        const uint8_t socket_byte = socket_oob ? buffer[0] : (uint8_t)(NET_SRC_SERVER << 4);
        const int message = t7_host_oob(buffer + skip, size - skip, from, buffer, capacity);

        if (message == T7_HOST_PASS)
            return received;

        if (message <= 0 || (size_t)message + 3 > capacity)
            return 0;

        memmove(buffer + 1, buffer, (size_t)message);
        buffer[0] = socket_byte;

        const uint16_t checksum = net_checksum(buffer + 1, (size_t)message);

        buffer[1 + message] = (uint8_t)checksum;
        buffer[2 + message] = (uint8_t)(checksum >> 8);

        return message + 3;
    }

    if (size < 2 || size + 2 > capacity || !peer)
        return received;

    const uint16_t checksum = net_checksum(buffer + 1, size - 1);

    buffer[size] = (uint8_t)checksum;
    buffer[size + 1] = (uint8_t)(checksum >> 8);

    return (int)(size + 2);
}

static int sceNetRecvfrom_d(int s, void* buffer, size_t capacity, int flags, void* from, uint32_t* from_size)
{
    const recvfrom_t original = (recvfrom_t)sceNetRecvfrom_s;
    int received = original(s, buffer, capacity, flags, from, from_size);

    if (!buffer || !from || s != ip_socket())
        return received;

    for (int guard = 0; guard < RECEIVE_GUARD && received > 0 && t7_lan_packet((const uint8_t*)buffer, (size_t)received, from); ++guard)
        received = original(s, buffer, capacity, flags, from, from_size);

    if (!g_wire && !t7_host_active())
        return received;

    for (int guard = 0; guard < RECEIVE_GUARD; ++guard)
    {
        if (received <= 0)
            break;

        const int delivered = g_wire && net_sockaddr_is(from, g_ip, g_port) ? inbound((uint8_t*)buffer, capacity, received, g_local_net_src, false) : host_inbound((uint8_t*)buffer, capacity, received, from);

        if (delivered > 0)
            return delivered;

        received = original(s, buffer, capacity, flags, from, from_size);
    }

    if (g_wire && received <= 0)
    {
        const int second = receive_second(buffer, capacity, flags, from, from_size);

        if (second > 0)
            return second;
    }

    return received;
}

bool t7_wire_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool receive = HOOK_IMPORT(sceNetRecvfrom);
    const bool send = HOOK_IMPORT(sceNetSendto);

    if (!patch_value<uint32_t>(g_base + t7_addr::network::netPortDefault, PC_GAME_PORT))
        log_warning("wire", "The default port could not be changed to %u.", PC_GAME_PORT);

    return receive && send;
}

void t7_wire_begin(const uint8_t ip[4], uint16_t port, const char* address, const char* name, const char* password)
{
    memcpy(g_ip, ip, sizeof(g_ip));
    g_port = port;
    snprintf(g_address, sizeof(g_address), "%s", address);
    snprintf(g_name, sizeof(g_name), "%s", name);
    snprintf(g_password, sizeof(g_password), "%s", password ? password : "");

    g_password_refused = false;
    g_bad_signature = false;
    g_bad_signatures = 0;

    for (int player = 0; player < LOCAL_PLAYERS; ++player)
        g_have_challenge[player] = false;

    close_second_socket();
    t7_profiles_forget_server();
    t7_lan_hello(ip, port);

    g_wire = true;
}

void t7_wire_end()
{
    g_wire = false;

    for (int player = 0; player < LOCAL_PLAYERS; ++player)
        g_have_challenge[player] = false;

    close_second_socket();
    t7_profiles_forget_server();
}

void t7_wire_forget_challenge()
{
    for (int player = 0; player < LOCAL_PLAYERS; ++player)
        g_have_challenge[player] = false;
}

bool t7_wire_bad_signature()
{
    if (!g_bad_signature)
        return false;

    g_bad_signature = false;
    return true;
}

bool t7_wire_password_refused()
{
    return g_password_refused;
}

int t7_wire_send_raw(const void* data, size_t size, const void* to, uint32_t to_size)
{
    if (!g_base || !sceNetSendto_s)
        return -1;

    return ((sendto_t)sceNetSendto_s)(ip_socket(), data, size, 0, to, to_size);
}

bool t7_wire_target_ip(const uint8_t ip[4])
{
    return g_wire && ip && !memcmp(ip, g_ip, sizeof(g_ip));
}

uint16_t t7_wire_port()
{
    if (!g_base)
        return 0;

    SceNetSockaddrIn name;
    SceNetSocklen_t size = sizeof(name);

    memset(&name, 0, sizeof(name));

    if (sceNetGetsockname(ip_socket(), (SceNetSockaddr*)&name, &size) < 0)
        return 0;

    return sceNetNtohs(name.sin_port);
}

void t7_wire_use_pc_port()
{
    if (!g_base || g_port_given_up || g_wire)
        return;

    const int old_socket = ip_socket();
    const uint16_t current = old_socket > 0 ? t7_wire_port() : 0;

    if (old_socket <= 0 || !current)
        return;

    if (current == PC_GAME_PORT)
        return;

    const SceNetId s = sceNetSocket(GAME_SOCKET_NAME, SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, 0);

    if (s < 0)
    {
        g_port_given_up = true;
        log_warning("wire", "No socket for port %u (0x%08X), the game stays on port %u.", PC_GAME_PORT, (unsigned)s, current);
        return;
    }

    const int on = 1;
    SceNetSockaddrIn local;

    memset(&local, 0, sizeof(local));

    local.sin_len = sizeof(local);
    local.sin_family = SCE_NET_AF_INET;
    local.sin_port = sceNetHtons(PC_GAME_PORT);

    if (sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &on, sizeof(on)) < 0 || sceNetSetsockopt(s, SCE_NET_SOL_SOCKET, SCE_NET_SO_BROADCAST, &on, sizeof(on)) < 0 ||
        sceNetBind(s, (const SceNetSockaddr*)&local, sizeof(local)) < 0)
    {
        sceNetSocketClose(s);
        g_port_given_up = true;
        log_warning("wire", "Port %u is taken, the game stays on port %u.", PC_GAME_PORT, current);
        return;
    }

    *(int32_t*)(g_base + t7_addr::network::ipSocket) = s;
    sceNetSocketClose(old_socket);

    if (const uintptr_t port_dvar = t7_dvar_find("net_port"))
    {
        *(int32_t*)(port_dvar + T7_DVAR_CURRENT) = PC_GAME_PORT;
        *(int32_t*)(port_dvar + T7_DVAR_LATCHED) = PC_GAME_PORT;
    }

    log_info("wire", "Socket bound on port %u", PC_GAME_PORT);
}
