#include "TITLES/IW6/includes.hpp"

static constexpr size_t TRAILER = 3;
static constexpr uint8_t TRAILER_MARK = 0x02;
static constexpr size_t OOB_HEADER = 4;
static constexpr size_t SEQUENCE = 4;
static constexpr size_t QPORT = 2;
static constexpr size_t SOCKADDR_ADDRESS = 4;
static constexpr size_t PACKET_MAX = 4096;
static constexpr size_t INFO_MAX = 1024;
static constexpr size_t CONNECT_LINE_MAX = INFO_MAX + 64;
static constexpr size_t STATS_HEADER = 12;
static constexpr size_t STATS_PC_HEADER = 14;
static constexpr uint8_t STATS_PC_FLAG = 0x02;
static constexpr int IDENTITY_SLOT = 0;
static constexpr int HOST_RECEIVE_GUARD = 16;
static constexpr char STATS[] = "stats";
static constexpr char SNAPS[] = "20";
static constexpr char RATE[] = "90000";
static constexpr char PC_PROTOCOL[] = "-112546";
static constexpr char PC_CHECKSUM[] = "-962773176";

static constexpr uint8_t ADR_TO_SOCKADDR_HEAD[] = { 0x8B, 0x47, 0x04, 0x85, 0xC0, 0xEB, 0x02 };
static constexpr uint8_t ADR_TO_SOCKADDR_TAIL[] = { 0x75, 0x03, 0x83, 0xC8, 0xFF, 0x89, 0x46, 0x04, 0xC3 };

using recvfrom_t = int (*)(int s, void* buf, uint64_t len, int flags, void* from, void* from_len);
using sendto_t = int (*)(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len);

static uintptr_t g_base = 0;
static void* sceNetRecvfrom_s = nullptr;
static void* sendto_s = nullptr;

static uint8_t g_out[PACKET_MAX];
static uint8_t g_signed[PACKET_MAX];
static console_args_t g_args;
static char g_info[INFO_MAX];
static char g_scratch[INFO_MAX];
static char g_line[CONNECT_LINE_MAX];
static bool g_noted_trailer = false;
static bool g_noted_qport = false;
static bool g_noted_stats = false;

static uint16_t checksum(const uint8_t* data, size_t size)
{
    uint32_t sum = 0;
    size_t i = 0;

    for (; i + 1 < size; i += 2)
        sum += (uint32_t)((data[i] << 8) | data[i + 1]);

    if (i < size)
        sum += data[i];

    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);

    return (uint16_t)~sum;
}

static bool trailer_valid(const uint8_t* data, size_t size)
{
    if (size < TRAILER)
        return false;

    const size_t body = size - TRAILER;

    return checksum(data, body) == (uint16_t)((data[body] << 8) | data[body + 1]);
}

static bool engine_socket(int s)
{
    const int32_t first = *(const int32_t*)(g_base + iw6_addr::net::ip_socket);
    const int32_t second = *(const int32_t*)(g_base + iw6_addr::net::ip_socket2);

    return s > 0 && (s == first || s == second);
}

static bool from_target(const void* sockaddr)
{
    net_adr_t target;

    return sockaddr && iw6_join_target(&target) && !memcmp((const uint8_t*)sockaddr + SOCKADDR_ADDRESS, target.ip, sizeof(target.ip));
}

static bool is_oob(const uint8_t* data, size_t size)
{
    return size >= OOB_HEADER && data[0] == 0xFF && data[1] == 0xFF && data[2] == 0xFF && data[3] == 0xFF;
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

    if (!info_get(g_info, strlen(g_info), "challenge", challenge, sizeof(challenge)))
    {
        printf("[wire] the connect packet has no challenge, sending it unsigned\n");
        return false;
    }

    if (!identity_ready(IDENTITY_SLOT) || !replace("xuid", identity_xuid_text(IDENTITY_SLOT)) || !replace("snaps", SNAPS) || !replace("rate", RATE) || !replace("protocol", PC_PROTOCOL) || !replace("checksum", PC_CHECKSUM))
    {
        printf("[wire] the connect userinfo could not be edited, sending it unsigned\n");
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

    if (!connect_build_proto(g_line, (size_t)line_size, identity_public_key(IDENTITY_SLOT), P521_PUBLIC_BYTES, signature, signature_size, g_signed, sizeof(g_signed), out_size))
        return false;

    printf("[wire] connect signed for xuid %s, %u byte stock packet sent as %u bytes\n", identity_xuid_text(IDENTITY_SLOT), (unsigned)size, (unsigned)*out_size);

    return true;
}

static int sceNetRecvfrom_d(int s, void* buf, uint64_t len, int flags, void* from, void* from_len)
{
    int result = ((recvfrom_t)sceNetRecvfrom_s)(s, buf, len, flags, from, from_len);

    if (result <= 0 || !buf || !engine_socket(s))
        return result;

    if (!from_target(from))
    {
        for (int guard = 0; guard < HOST_RECEIVE_GUARD && result > 0; ++guard)
        {
            const uint32_t from_size = from_len ? *(const uint32_t*)from_len : 16;
            const int delivered = iw6_host_inbound(s, (uint8_t*)buf, len, result, from, from_size, (send_raw_t)sendto_s);

            if (delivered > 0)
                return delivered;

            result = ((recvfrom_t)sceNetRecvfrom_s)(s, buf, len, flags, from, from_len);
        }

        return result;
    }

    uint8_t* const data = (uint8_t*)buf;

    if (trailer_valid(data, (size_t)result) || (uint64_t)result + TRAILER > (uint32_t)len)
        return result;

    const uint16_t sum = checksum(data, (size_t)result);

    data[result] = (uint8_t)(sum >> 8);
    data[result + 1] = (uint8_t)sum;
    data[result + 2] = TRAILER_MARK;

    if (!g_noted_trailer)
    {
        g_noted_trailer = true;
        printf("[wire] first packet from the server (%lld bytes), trailer added for the engine\n", (long long)result);
    }

    return result + (int)TRAILER;
}

static int sendto_d(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len)
{
    if (buf && engine_socket(s) && !from_target(to))
    {
        const size_t host_size = iw6_host_outbound((const uint8_t*)buf, (size_t)len, to);

        if (host_size)
        {
            const int sent = ((sendto_t)sendto_s)(s, buf, host_size, flags, to, to_len);
            return sent < 0 ? sent : (int)len;
        }
    }

    if (!buf || len <= TRAILER || len - TRAILER > PACKET_MAX - QPORT || !engine_socket(s) || !from_target(to))
        return ((sendto_t)sendto_s)(s, buf, len, flags, to, to_len);

    const uint8_t* body = (const uint8_t*)buf;
    size_t size = (size_t)len - TRAILER;
    const sendto_t send = (sendto_t)sendto_s;

    if (is_oob(body, size) && size > STATS_HEADER && !memcmp(body + OOB_HEADER, STATS, sizeof(STATS)))
    {
        const size_t payload = size - STATS_HEADER;

        memcpy(g_out, body, OOB_HEADER + sizeof(STATS));
        g_out[10] = 0;
        g_out[11] = 0;
        g_out[12] = (uint8_t)((body[10] ? 1 : 0) | STATS_PC_FLAG);
        g_out[13] = body[11];
        memcpy(g_out + STATS_PC_HEADER, body + STATS_HEADER, payload);

        if (!g_noted_stats)
        {
            g_noted_stats = true;
            printf("[wire] stats blocks sent in the PC framing\n");
        }

        const int sent = send(s, g_out, STATS_PC_HEADER + payload, flags, to, to_len);
        return sent < 0 ? sent : (int)len;
    }

    if (!is_oob(body, size) && size > SEQUENCE)
    {
        memcpy(g_out, body, SEQUENCE);
        g_out[SEQUENCE] = 0;
        g_out[SEQUENCE + 1] = 0;
        memcpy(g_out + SEQUENCE + QPORT, body + SEQUENCE, size - SEQUENCE);
        body = g_out;
        size += QPORT;

        iw6_protocol_note_send();
        iw6_protocol_retire_sync();

        if (!g_noted_qport)
        {
            g_noted_qport = true;
            printf("[wire] first netchan packet to the server, qport added\n");
        }
    }

    size_t signed_size = 0;

    if (is_oob(body, size) && sign_connect(body, size, &signed_size))
        body = g_signed, size = signed_size;

    const int sent = send(s, body, size, flags, to, to_len);
    return sent < 0 ? sent : (int)len;
}

static bool patch_sockaddr()
{
    const bool sockaddr = patch_code(g_base + iw6_addr::net::NET_AdrToSockaddr_spare, ADR_TO_SOCKADDR_TAIL, sizeof(ADR_TO_SOCKADDR_TAIL)) &&
                          patch_code(g_base + iw6_addr::net::NET_AdrToSockaddr_broadcast, ADR_TO_SOCKADDR_HEAD, sizeof(ADR_TO_SOCKADDR_HEAD));

    printf("[wire] plain UDP addresses send to their own IP %s\n", sockaddr ? "on" : "FAILED");

    return sockaddr;
}

bool iw6_wire_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool protocol = patch_sockaddr();
    const bool recv = HOOK_POINTER(sceNetRecvfrom, g_base + iw6_addr::net::imp_sceNetRecvfrom);
    const bool send = HOOK_POINTER(sendto, g_base + iw6_addr::net::imp_sendto);

    printf("[wire] server packets: receive %s, send %s\n", recv ? "on" : "FAILED", send ? "on" : "FAILED");

    return protocol && recv && send;
}
