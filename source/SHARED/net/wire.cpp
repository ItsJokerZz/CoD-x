#include "includes.hpp"
#include "SHARED/net/wire.hpp"

static constexpr size_t OOB_HEADER = 4;
static constexpr size_t SEQUENCE = 4;
static constexpr size_t QPORT = 2;
static constexpr size_t SOCKADDR_ADDRESS = 4;
static constexpr uint32_t SOCKADDR_SIZE = 16;
static constexpr size_t PACKET_MAX = 4096;
static constexpr size_t STATS_HEADER = 12;
static constexpr size_t STATS_PC_HEADER = 14;
static constexpr uint8_t STATS_PC_FLAG = 0x02;
static constexpr int HOST_RECEIVE_GUARD = 16;
static constexpr char STATS[] = "stats";

using recvfrom_t = int (*)(int s, void* buf, uint64_t len, int flags, void* from, void* from_len);

static const iw_wire_t* g_wire = nullptr;
static uintptr_t g_base = 0;
static void* sceNetRecvfrom_s = nullptr;
static void* sendto_s = nullptr;
static uint8_t g_out[PACKET_MAX];

static bool engine_socket(int s)
{
    if (s <= 0)
        return false;

    for (const uintptr_t socket : g_wire->sockets)
        if (socket && s == *(const int32_t*)(g_base + socket))
            return true;

    return false;
}

static bool from_target(const void* sockaddr)
{
    net_adr_t target;

    return sockaddr && iw_join_target(&target) && !memcmp((const uint8_t*)sockaddr + SOCKADDR_ADDRESS, target.ip, sizeof(target.ip));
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
            const uint32_t from_size = from_len ? *(const uint32_t*)from_len : SOCKADDR_SIZE;
            const int delivered = iw_host_inbound((uint8_t*)buf, len, result, { s, from, from_size, (send_raw_t)sendto_s });

            if (delivered > 0)
                return delivered;

            result = ((recvfrom_t)sceNetRecvfrom_s)(s, buf, len, flags, from, from_len);
        }

        return result;
    }

    uint8_t* const data = (uint8_t*)buf;

    iw_join_note_reply(data, (size_t)result);

    if (iw_host_trailer_valid(data, (size_t)result) || (uint64_t)result + IW_HOST_TRAILER > (uint32_t)len)
        return result;

    const uint16_t sum = net_checksum(data, (size_t)result);

    data[result] = (uint8_t)(sum >> 8);
    data[result + 1] = (uint8_t)sum;
    data[result + 2] = g_wire->trailer_mark;

    return result + (int)IW_HOST_TRAILER;
}

static int sendto_d(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len)
{
    if (buf && engine_socket(s) && !from_target(to))
    {
        const size_t host_size = iw_host_outbound((const uint8_t*)buf, (size_t)len, to);

        if (host_size)
        {
            const int sent = ((send_raw_t)sendto_s)(s, buf, host_size, flags, to, to_len);
            return sent < 0 ? sent : (int)len;
        }
    }

    if (!buf || len <= IW_HOST_TRAILER || len - IW_HOST_TRAILER > PACKET_MAX - QPORT || !engine_socket(s) || !from_target(to))
        return ((send_raw_t)sendto_s)(s, buf, len, flags, to, to_len);

    const uint8_t* body = (const uint8_t*)buf;
    size_t size = (size_t)len - IW_HOST_TRAILER;
    const send_raw_t send = (send_raw_t)sendto_s;

    if (net_is_oob(body, size) && size > STATS_HEADER && !memcmp(body + OOB_HEADER, STATS, sizeof(STATS)))
    {
        const size_t payload = size - STATS_HEADER;

        memcpy(g_out, body, OOB_HEADER + sizeof(STATS));
        g_out[10] = 0;
        g_out[11] = 0;
        g_out[12] = (uint8_t)((body[10] ? 1 : 0) | STATS_PC_FLAG);
        g_out[13] = body[11];
        memcpy(g_out + STATS_PC_HEADER, body + STATS_HEADER, payload);

        const int sent = send(s, g_out, STATS_PC_HEADER + payload, flags, to, to_len);
        return sent < 0 ? sent : (int)len;
    }

    if (!net_is_oob(body, size) && size > SEQUENCE)
    {
        memcpy(g_out, body, SEQUENCE);
        g_out[SEQUENCE] = 0;
        g_out[SEQUENCE + 1] = 0;
        memcpy(g_out + SEQUENCE + QPORT, body + SEQUENCE, size - SEQUENCE);
        body = g_out;
        size += QPORT;

        if (g_wire->sequence_sent)
            g_wire->sequence_sent();
    }

    const uint8_t* signed_body = nullptr;
    size_t signed_size = 0;

    if (net_is_oob(body, size) && iw_join_sign(body, size, g_wire->keys, &signed_body, &signed_size))
    {
        body = signed_body;
        size = signed_size;
    }

    const int sent = send(s, body, size, flags, to, to_len);
    return sent < 0 ? sent : (int)len;
}

bool iw_wire_install(const iw_wire_t* wire)
{
    g_wire = wire;
    g_base = (uintptr_t)get_base_address();

    return HOOK_POINTER(sceNetRecvfrom, g_base + wire->imp_sceNetRecvfrom) && HOOK_POINTER(sendto, g_base + wire->imp_sendto);
}
