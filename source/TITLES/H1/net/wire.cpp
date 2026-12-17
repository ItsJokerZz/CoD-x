#include "TITLES/H1/includes.hpp"

static constexpr int32_t NETADR_DEMONWARE = 4;
static constexpr int32_t NO_HOST_HANDLE = 0x806;
static constexpr size_t OOB_HEADER = 4;
static constexpr size_t SEQUENCE = 4;
static constexpr size_t QPORT = 2;
static constexpr size_t ACK_HEADER = 13;
static constexpr size_t COMMAND_ACK = 9;
static constexpr uint32_t FRAGMENTED = 0x80000000u;
static constexpr size_t PACKET_MAX = 8192;
static constexpr size_t INFO_MAX = 1024;
static constexpr size_t CONNECT_LINE_MAX = INFO_MAX + 64;
static constexpr size_t STATS_INDEX = 10;
static constexpr size_t STATS_BLOCK = 1240;
static constexpr size_t STATS_TOTAL = 37888;
static constexpr unsigned STATS_BLOCKS = 30;
static constexpr int RECEIVE_BUDGET = 8;
static constexpr int IDENTITY_SLOT = 0;
static constexpr char STATS[] = "stats";
static constexpr char CONNECT_RESPONSE[] = "connectResponse";
static constexpr char KEY_CHALLENGE[] = "0xDA9CDB90";
static constexpr char KEY_XUID[] = "0xEF268943";
static constexpr char KEY_SNAPS[] = "0x885B14FC";
static constexpr char KEY_RATE[] = "0xB5C49919";
static constexpr char KEY_PROTOCOL[] = "0x24525655";
static constexpr char KEY_PASSWORD[] = "0x100A5EE4";
static constexpr char SNAPS[] = "20";
static constexpr char RATE[] = "90000";
static constexpr char PC_PROTOCOL[] = "-108789591";
static constexpr unsigned RESPONSE_COUNT_BITS[] = { 5, 5, 5, 3 };
static constexpr unsigned RESPONSE_INDEX_BITS[] = { 8, 12, 5, 12 };
static constexpr unsigned RESPONSE_CAPACITY[] = { 18, 18, 18, 4 };
static constexpr unsigned RESPONSE_MAX_INDEX[] = { 256, 3072, 32, 3361 };
static constexpr unsigned RESPONSE_MASK_BITS = 31;
static constexpr unsigned RESPONSE_EXTRA_BITS = 9;

using send_packet_t = bool (*)(int source, int length, const void* data, h1_netadr_t address);
using get_packet_t = bool (*)(h1_netadr_t* from, h1_msg_t* msg);

static uintptr_t g_base = 0;
static void* NET_SendPacket_s = nullptr;
static void* NET_GetPacket_s = nullptr;
static int g_socket = -1;
static SceNetSockaddrIn g_destination = {};
static h1_netadr_t g_peer = {};
static uint8_t g_out[PACKET_MAX];
static uint8_t g_signed[PACKET_MAX];
static console_args_t g_args;
static char g_info[INFO_MAX];
static char g_scratch[INFO_MAX];
static char g_line[CONNECT_LINE_MAX];
static unsigned g_skipped_acks = 0;
static unsigned g_traced = 0;

static void trace(const char* what, const uint8_t* data, size_t size)
{
    if (g_traced >= 24)
        return;

    ++g_traced;

    char text[48];
    size_t used = 0;

    for (size_t i = 0; i < size && used + 1 < sizeof(text); ++i)
        text[used++] = data[i] >= 0x20 && data[i] < 0x7F ? (char)data[i] : '.';

    text[used] = 0;
    printf("[wire] %s %u bytes: %s\n", what, (unsigned)size, text);
}

static bool is_peer(const h1_netadr_t& address)
{
    return g_socket >= 0 && address.type == g_peer.type && address.port == g_peer.port && !memcmp(address.ip, g_peer.ip, sizeof(address.ip));
}

static bool replace(const char* key, const char* value)
{
    if (!info_set(g_info, strlen(g_info), key, value, g_scratch, sizeof(g_scratch)) || strlen(g_scratch) >= sizeof(g_info))
        return false;

    memcpy(g_info, g_scratch, strlen(g_scratch) + 1);
    return true;
}

static bool sign_connect(const uint8_t* body, size_t size, size_t* out_size)
{
    if (!connect_unwrap(body, size, &g_args) || g_args.argc < 3 || strlen(g_args.argv[2]) >= sizeof(g_info))
        return false;

    memcpy(g_info, g_args.argv[2], strlen(g_args.argv[2]) + 1);

    char challenge[128];

    if (!info_get(g_info, strlen(g_info), KEY_CHALLENGE, challenge, sizeof(challenge)))
    {
        printf("[wire] the connect packet has no challenge, not sending it\n");
        return false;
    }

    if (!identity_ready(IDENTITY_SLOT) || !replace(KEY_XUID, identity_xuid_text(IDENTITY_SLOT)) || !replace(KEY_SNAPS, SNAPS) || !replace(KEY_RATE, RATE) || !replace(KEY_PROTOCOL, PC_PROTOCOL))
    {
        printf("[wire] the connect userinfo could not be edited, not sending it\n");
        return false;
    }

    const char* const password = h1_join_password();

    if (password[0] && !replace(KEY_PASSWORD, password))
    {
        printf("[wire] the password did not fit in the connect userinfo\n");
        return false;
    }

    const int line_size = snprintf(g_line, sizeof(g_line), "%s %s \"%s\"", g_args.argv[0], g_args.argv[1], g_info);

    if (line_size <= 0 || (size_t)line_size >= sizeof(g_line))
        return false;

    uint8_t signature[P521_SIGNATURE_MAX];
    size_t signature_size = 0;

    if (!identity_sign((const uint8_t*)challenge, strlen(challenge), signature, sizeof(signature), &signature_size, IDENTITY_SLOT))
    {
        printf("[wire] signing the challenge failed\n");
        return false;
    }

    return connect_build_proto(g_line, (size_t)line_size, identity_public_key(IDENTITY_SLOT), P521_PUBLIC_BYTES, signature, signature_size, g_signed, sizeof(g_signed), out_size);
}

static bool send_raw(const void* data, size_t size)
{
    const int sent = sceNetSendto(g_socket, data, size, 0, (const SceNetSockaddr*)&g_destination, sizeof(g_destination));
    return sent == (int)size;
}

static bool NET_SendPacket_d(int source, int length, const void* data, h1_netadr_t address)
{
    if (g_socket >= 0 && data && length > 0)
        trace(is_peer(address) ? "sent to server" : "sent elsewhere", (const uint8_t*)data, (size_t)length);

    if (!is_peer(address))
        return ((send_packet_t)NET_SendPacket_s)(source, length, data, address);

    if (length <= 0 || (size_t)length + QPORT > PACKET_MAX || !data)
        return false;

    const uint8_t* body = (const uint8_t*)data;
    size_t size = (size_t)length;

    if (net_is_oob(body, size) && size > OOB_HEADER + sizeof("connect") && !memcmp(body + OOB_HEADER, "connect ", 8))
    {
        size_t signed_size = 0;

        if (!sign_connect(body, size, &signed_size))
            return false;

        return send_raw(g_signed, signed_size);
    }

    if (net_is_oob(body, size) && size > STATS_INDEX && !memcmp(body + OOB_HEADER, STATS, sizeof(STATS)))
    {
        const unsigned index = body[STATS_INDEX];
        const size_t payload = index <= STATS_BLOCKS ? (STATS_TOTAL - index * STATS_BLOCK < STATS_BLOCK ? STATS_TOTAL - index * STATS_BLOCK : STATS_BLOCK) : 0;

        if (!payload || size != STATS_INDEX + 1 + payload)
            return false;

        memcpy(g_out, body, STATS_INDEX);
        g_out[STATS_INDEX] = 0;
        g_out[STATS_INDEX + 1] = 0;
        memcpy(g_out + STATS_INDEX + QPORT, body + STATS_INDEX, size - STATS_INDEX);

        return send_raw(g_out, size + QPORT);
    }

    if (!net_is_oob(body, size) && size >= SEQUENCE)
    {
        uint32_t sequence = 0;

        memcpy(&sequence, body, sizeof(sequence));

        if (!(sequence & FRAGMENTED) && size >= ACK_HEADER)
        {
            uint32_t command_ack = 0;

            memcpy(&command_ack, body + COMMAND_ACK, sizeof(command_ack));

            if (command_ack & FRAGMENTED)
            {
                if (g_skipped_acks++ < 4)
                    printf("[wire] skipped a loading packet with a bad command ack 0x%X\n", command_ack);

                return true;
            }
        }

        memcpy(g_out, body, SEQUENCE);
        g_out[SEQUENCE] = 0;
        g_out[SEQUENCE + 1] = 0;
        memcpy(g_out + SEQUENCE + QPORT, body + SEQUENCE, size - SEQUENCE);

        return send_raw(g_out, size + QPORT);
    }

    return send_raw(body, size);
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

static bool expand_connect_response(uint8_t* data, size_t size, size_t capacity, size_t* written)
{
    const size_t header = OOB_HEADER + sizeof(CONNECT_RESPONSE);
    size_t bit = header * 8;
    uint32_t present = 0;

    if (size < header || !read_bits(data, size, &bit, 1, &present))
        return false;

    if (!present)
    {
        *written = size;
        return true;
    }

    for (unsigned list = 0; list < 4; ++list)
    {
        uint32_t count = 0;

        if (!read_bits(data, size, &bit, RESPONSE_COUNT_BITS[list], &count) || count > RESPONSE_CAPACITY[list])
            return false;

        for (uint32_t i = 0; i < count; ++i)
        {
            uint32_t index = 0;

            if (!read_bits(data, size, &bit, RESPONSE_INDEX_BITS[list], &index) || index + 1 > RESPONSE_MAX_INDEX[list])
                return false;
        }
    }

    const size_t mask_start = bit;
    uint32_t mask = 0;

    if (!read_bits(data, size, &bit, RESPONSE_MASK_BITS, &mask) || (bit + 7) / 8 != size)
        return false;

    const size_t result = (bit + RESPONSE_EXTRA_BITS + 7) / 8;

    if (result > capacity || result > sizeof(g_out))
        return false;

    memset(g_out, 0, result);

    for (size_t i = 0; i < mask_start; ++i)
        g_out[i / 8] |= (uint8_t)(((data[i / 8] >> (i % 8)) & 1) << (i % 8));

    for (unsigned i = 0; i < RESPONSE_MASK_BITS; ++i)
    {
        const size_t target = mask_start + RESPONSE_EXTRA_BITS + i;
        g_out[target / 8] |= (uint8_t)(((mask >> i) & 1) << (target % 8));
    }

    memcpy(data, g_out, result);
    *written = result;
    return true;
}

static void note_reply(const uint8_t* data, int size)
{
    char text[96];
    int used = 0;

    for (int i = (int)OOB_HEADER; i < size && used + 1 < (int)sizeof(text); ++i)
        text[used++] = data[i] >= 0x20 && data[i] < 0x7F ? (char)data[i] : '.';

    text[used] = 0;

    if (!strncmp(text, "error", 5) || !strncmp(text, "print", 5) || !strncmp(text, "disconnect", 10))
        printf("[wire] server says: %s\n", text);
}

int h1_wire_receive(void* buffer, size_t capacity)
{
    if (g_socket < 0)
        return -1;

    for (int budget = 0; budget < RECEIVE_BUDGET; ++budget)
    {
        SceNetSockaddrIn from = {};
        SceNetSocklen_t from_size = sizeof(from);
        const int received = sceNetRecvfrom(g_socket, buffer, capacity, 0, (SceNetSockaddr*)&from, &from_size);

        if (received < 0)
            return -1;

        if (from.sin_port == g_destination.sin_port && from.sin_addr.s_addr == g_destination.sin_addr.s_addr)
            return received;
    }

    return -1;
}

static bool NET_GetPacket_d(h1_netadr_t* from, h1_msg_t* msg)
{
    if (g_socket < 0 || !msg || !msg->data || msg->max_size <= 0 || !from)
        return ((get_packet_t)NET_GetPacket_s)(from, msg);

    const int length = h1_wire_receive(msg->data, (size_t)msg->max_size);

    if (length <= 0)
        return ((get_packet_t)NET_GetPacket_s)(from, msg);

    trace("received", msg->data, (size_t)length);
    *from = g_peer;
    msg->overflowed = 0;
    msg->cur_size = length;
    msg->split_data = nullptr;
    msg->split_size = 0;
    msg->read_count = 0;
    msg->bit = 0;
    msg->target_local_net_id = 0;

    if (!net_is_oob(msg->data, (size_t)length))
        return true;

    note_reply(msg->data, length);

    const size_t command = OOB_HEADER + sizeof(CONNECT_RESPONSE);

    if ((size_t)length >= command && !memcmp(msg->data + OOB_HEADER, CONNECT_RESPONSE, sizeof(CONNECT_RESPONSE)) && *(const int32_t*)(g_base + h1_addr::net::clientLocalMode))
    {
        size_t written = 0;

        if (!expand_connect_response(msg->data, (size_t)length, (size_t)msg->max_size, &written))
        {
            printf("[wire] the server's connect response could not be read, dropped\n");
            return false;
        }

        msg->cur_size = (int32_t)written;
    }

    return true;
}

bool h1_wire_open(const net_adr_t& target, h1_netadr_t* peer)
{
    h1_wire_close();

    g_socket = sceNetSocket("CoD-x join", SCE_NET_AF_INET, SCE_NET_SOCK_DGRAM, SCE_NET_IPPROTO_UDP);

    if (g_socket < 0)
        return false;

    int nonblocking = 1;
    SceNetSockaddrIn local = {};

    local.sin_len = sizeof(local);
    local.sin_family = SCE_NET_AF_INET;

    if (sceNetSetsockopt(g_socket, SCE_NET_SOL_SOCKET, SCE_NET_SO_NBIO, &nonblocking, sizeof(nonblocking)) < 0 || sceNetBind(g_socket, (SceNetSockaddr*)&local, sizeof(local)) < 0)
    {
        h1_wire_close();
        return false;
    }

    net_sockaddr_make(target.ip, target.port, &g_destination);

    memset(&g_peer, 0, sizeof(g_peer));
    g_peer.type = NETADR_DEMONWARE;
    memcpy(g_peer.ip, target.ip, sizeof(g_peer.ip));
    g_peer.port = g_destination.sin_port;
    g_peer.handle = NO_HOST_HANDLE;
    g_skipped_acks = 0;
    g_traced = 0;

    *peer = g_peer;
    return true;
}

void h1_wire_close()
{
    if (g_socket >= 0)
        sceNetSocketClose(g_socket);

    g_socket = -1;
}

bool h1_wire_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool send = HOOK(NET_SendPacket, g_base + h1_addr::net::NET_SendPacket);
    const bool receive = HOOK(NET_GetPacket, g_base + h1_addr::net::NET_GetPacket);

    if (!send || !receive)
        printf("[wire] server packets: send %s, receive %s\n", send ? "on" : "FAILED", receive ? "on" : "FAILED");

    return send && receive;
}
