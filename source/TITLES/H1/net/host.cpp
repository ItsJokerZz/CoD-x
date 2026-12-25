#include "TITLES/H1/includes.hpp"

static constexpr uint8_t TRAILER_TO_SERVER = 0x20;
static constexpr uint32_t CHECKSUM_SEED = 0xE81C7FB6u;
static constexpr size_t STATS_INDEX = 10;
static constexpr size_t STATS_PC_PAD = 2;
static constexpr size_t PACKET_MAX = 4096;
static constexpr int HOST_RECEIVE_GUARD = 16;
static constexpr size_t CLIENT_STRIDE = 947840;
static constexpr size_t CLIENT_ADDRESS_TYPE = 48;
static constexpr size_t CLIENT_ADDRESS = 52;
static constexpr size_t CLIENT_PORT = 56;
static constexpr int32_t NETADR_BOT = 0;
static constexpr int32_t NETADR_LAN = 3;
static constexpr uint8_t LOCAL_IDS[] = { 0, 1, 3 };
static constexpr size_t DVAR_VALUE = 16;
static constexpr uint32_t PROTOCOL_BASE = 0x1C6007Fu;
static constexpr uint32_t PROTOCOL_UNSET = 0xF9C6007Fu;
static constexpr uint16_t PLAYLIST_FORCED = 0x7FFC;
static constexpr uint16_t PLAYLIST_UNSET_FIRST = 0x7FFD;
static constexpr uint16_t PLAYLIST_UNSET_COUNT = 3;
static constexpr uint32_t PLAYLIST_MODULO = 31;
static constexpr uint32_t PLAYLIST_SHIFT = 27;
static constexpr char INFO_TAIL[] = "\\protocol\\2\\playmode\\2\\sv_running\\1\\dedicated\\0";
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

using recvfrom_t = int (*)(int s, void* buf, uint64_t len, int flags, void* from, void* from_len);

static uintptr_t g_base = 0;
static volatile int g_out_lock = 0;
static uint8_t g_out[PACKET_MAX];
static void* sceNetRecvfrom_s = nullptr;
static void* sendto_s = nullptr;

static uint16_t packet_checksum(const void* packet, size_t size)
{
    const uint8_t* const data = (const uint8_t*)packet;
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

static bool engine_socket(int s)
{
    const int32_t socket = *(const int32_t*)(g_base + h1_addr::net::ipSocket);
    return socket != 0 && s == socket;
}

static bool hosting_match()
{
    if (!iw_dvar_on("sv_running", false) || iw_dvar_on("codx_pc_server", false))
        return false;

    char map[64] = {};
    iw_dvar_text(iw_dvar_find("mapname"), IW_DVAR_CURRENT, map, sizeof(map));

    return map[0] && h1_hosting_match();
}

static int client_slots()
{
    const int count = *(const int32_t*)(g_base + h1_addr::server::svs_numclients);
    return count > 0 && count <= IW_HOST_CLIENTS_MAX ? count : 0;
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

static uint32_t console_protocol()
{
    const uintptr_t forced_dvar = *(const uintptr_t*)(g_base + h1_addr::server::protocolOverride);
    const bool forced = forced_dvar && *(const uint8_t*)(forced_dvar + DVAR_VALUE);
    const uint16_t playlist = forced ? PLAYLIST_FORCED : *(const uint16_t*)(g_base + h1_addr::online::playlistVersion);

    if (!forced && (uint16_t)(playlist - PLAYLIST_UNSET_FIRST) < PLAYLIST_UNSET_COUNT)
        return PROTOCOL_UNSET;

    return PROTOCOL_BASE | ((uint32_t)(playlist % PLAYLIST_MODULO) << PLAYLIST_SHIFT);
}

static void info_tail(char* out, size_t size)
{
    str_copy(out, size, INFO_TAIL);
}

static void server_numbers(iw_host_numbers_t* out)
{
    const uint32_t sum = *(const uint32_t*)(g_base + h1_addr::server::sv_checksum);

    snprintf(out->protocol, sizeof(out->protocol), "%u", console_protocol());
    out->checksum[0] = 0;

    if (sum)
        snprintf(out->checksum, sizeof(out->checksum), "%u", sum);
}

static size_t from_pc(uint8_t* data, size_t size, const iw_host_reply_t&)
{
    if (!iw_host_oob_is(data, size, "stats") || size <= STATS_INDEX + STATS_PC_PAD)
        return size;

    memmove(data + STATS_INDEX, data + STATS_INDEX + STATS_PC_PAD, size - STATS_INDEX - STATS_PC_PAD);
    return size - STATS_PC_PAD;
}

static const iw_host_t HOST = { "H1", "net_port", { "0x24525655", "0x25C20F76", nullptr, "0x100A5EE4", "0xCE3A6324" }, TRAILER_TO_SERVER, LOCAL_IDS, sizeof(LOCAL_IDS), packet_checksum, hosting_match, client_slots, count_clients, info_tail, server_numbers, from_pc };

bool h1_host_pc_client(const void* client)
{
    if (!client)
        return false;

    const uint8_t* const record = (const uint8_t*)client;

    if (*(const int32_t*)(record + CLIENT_ADDRESS_TYPE) != NETADR_LAN)
        return false;

    uint16_t port = 0;
    memcpy(&port, record + CLIENT_PORT, sizeof(port));

    return iw_host_joined(record + CLIENT_ADDRESS, port);
}

bool h1_host_pc_address(const h1_netadr_t* address)
{
    return address && address->type == NETADR_LAN && iw_host_joined(address->ip, address->port);
}

static int sceNetRecvfrom_d(int s, void* buf, uint64_t len, int flags, void* from, void* from_len)
{
    int result = ((recvfrom_t)sceNetRecvfrom_s)(s, buf, len, flags, from, from_len);

    if (result <= 0 || !buf || !iw_host_active() || !engine_socket(s))
        return result;

    for (int guard = 0; guard < HOST_RECEIVE_GUARD && result > 0; ++guard)
    {
        const uint32_t from_size = from_len ? *(const uint32_t*)from_len : sizeof(SceNetSockaddrIn);
        const int delivered = iw_host_inbound((uint8_t*)buf, len - 1, result, { s, from, from_size, (send_raw_t)sendto_s });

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
    const size_t header = IW_HOST_OOB_HEADER + sizeof(CONNECT_RESPONSE);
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

static int sendto_d(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len)
{
    const send_raw_t send = (send_raw_t)sendto_s;
    uint8_t ip[4];
    uint16_t port = 0;

    if (!buf || !to || to_len < sizeof(SceNetSockaddrIn) || !engine_socket(s) || !net_sockaddr_read(to, ip, &port))
        return send(s, buf, len, flags, to, to_len);

    if (!iw_host_known(ip, port))
    {
        SceNetSockaddrIn broadcast;
        memcpy(&broadcast, to, sizeof(broadcast));
        broadcast.sin_addr.s_addr = BROADCAST;
        return send(s, buf, len, flags, &broadcast, sizeof(broadcast));
    }

    const uint8_t* const data = (const uint8_t*)buf;

    if (len <= IW_HOST_TRAILER || len > PACKET_MAX || !iw_host_trailer_valid(data, (size_t)len))
        return send(s, buf, len, flags, to, to_len);

    const size_t size = (size_t)len - IW_HOST_TRAILER;

    if (iw_host_oob_is(data, size, CONNECT_RESPONSE))
    {
        spin_lock(&g_out_lock);
        const size_t shrunk = shrink_connect_response(data, size, g_out, sizeof(g_out));
        const int sent = shrunk ? send(s, g_out, shrunk, flags, to, to_len) : -1;
        spin_unlock(&g_out_lock);

        if (!shrunk)
            log_warning("host", "a PC player could not join, the server's answer could not be converted");

        return sent < 0 ? sent : (int)len;
    }

    const int sent = send(s, buf, size, flags, to, to_len);
    return sent < 0 ? sent : (int)len;
}

bool h1_host_install()
{
    g_base = (uintptr_t)get_base_address();
    iw_host_use(&HOST);

    const bool recv = HOOK_POINTER(sceNetRecvfrom, g_base + h1_addr::net::imp_sceNetRecvfrom);
    const bool send = HOOK_POINTER(sendto, g_base + h1_addr::net::imp_sendto);
    const bool direct = recv && send && patch_code(g_base + h1_addr::net::NET_SendPacket_broadcastAddress, SEND_TO_ADDRESS, sizeof(SEND_TO_ADDRESS));
    const bool open = patch_code(g_base + h1_addr::server::SV_DirectConnect_unregisteredJz, UNREGISTERED_ALLOWED, sizeof(UNREGISTERED_ALLOWED)) &&
                      patch_code(g_base + h1_addr::server::SV_UserinfoChanged_partyAddressDrop, PARTY_ADDRESS_SKIPPED, sizeof(PARTY_ADDRESS_SKIPPED));

    if (!recv || !send || !direct)
        log_warning("host", "PC players cannot join your matches, the network calls could not be hooked");

    if (!open)
        log_warning("host", "connects from outside the party could not be allowed, PCs cannot join private matches");

    return recv && send && direct && open;
}
