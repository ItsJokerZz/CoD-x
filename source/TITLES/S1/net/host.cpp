#include "TITLES/S1/includes.hpp"

static constexpr char SYNC_DATA_RESPONSE[] = "syncDataResponse";
static constexpr size_t SYNC_PENDING_BYTES = 3;
static constexpr size_t CLIENT_STRIDE = 596608;
static constexpr size_t CLIENT_BOT = 204060;
static constexpr size_t CLIENT_ADDRESS = 44;
static constexpr size_t CLIENT_PORT = 48;
static constexpr int PLAYMODE_FROM_MODE = 1;
static constexpr char VIRTUAL_LOBBY_PREFIX[] = "mp_vlobby";
static constexpr uint8_t TRAILER_MARK = 0x02;
static constexpr uint8_t UNREGISTERED_ALLOWED[] = { 0xEB };
static constexpr uint8_t PARTY_ADDRESS_SKIPPED[] = { 0xE9, 0xA4, 0x00, 0x00, 0x00 };

using number_t = uint32_t (*)();

static uintptr_t g_base = 0;

static bool hosting_match()
{
    const uintptr_t dvar = *(const uintptr_t*)(g_base + s1_addr::server::sv_running);
    char map[64] = {};

    if (!dvar || !*(const uint8_t*)(dvar + IW_DVAR_CURRENT))
        return false;

    iw_dvar_text(iw_dvar_find("mapname"), IW_DVAR_CURRENT, map, sizeof(map));

    return map[0] && strncmp(map, VIRTUAL_LOBBY_PREFIX, sizeof(VIRTUAL_LOBBY_PREFIX) - 1) != 0 && !iw_join_target(nullptr);
}

static int client_slots()
{
    const int count = *(const int32_t*)(g_base + s1_addr::server::svs_numclients);
    return count > 0 && count <= IW_HOST_CLIENTS_MAX ? count : 0;
}

static void count_clients(int* humans, int* bots)
{
    *humans = 0;
    *bots = 0;

    const int count = client_slots();
    const uintptr_t clients = *(const uintptr_t*)(g_base + s1_addr::vlobby::svsClients);

    if (!clients)
        return;

    for (int slot = 0; slot < count; ++slot)
    {
        const uintptr_t client = clients + CLIENT_STRIDE * (size_t)slot;

        if (!*(const int32_t*)client)
            continue;

        if (*(const int32_t*)(client + CLIENT_BOT))
            ++*bots;
        else
            ++*humans;
    }
}

static void info_tail(char* out, size_t size)
{
    snprintf(out, size, "\\protocol\\1\\shortversion\\1.0\\playmode\\%d\\sv_running\\1\\dedicated\\0", s1_mode_current() + PLAYMODE_FROM_MODE);
}

static void server_numbers(iw_host_numbers_t* out)
{
    const uint32_t sum = *(const uint32_t*)(g_base + s1_addr::server::sv_checksum);
    const int32_t version = (int32_t)((number_t)(g_base + s1_addr::server::LiveStorage_GetStatsVersion))();
    const uint32_t stats_sum = ((number_t)(g_base + s1_addr::server::LiveStorage_GetStatsChecksum))();

    snprintf(out->protocol, sizeof(out->protocol), "%u", ((number_t)(g_base + s1_addr::server::GetProtocolVersion))());
    snprintf(out->statver, sizeof(out->statver), "%d %u", version, stats_sum);
    out->checksum[0] = 0;

    if (sum)
        snprintf(out->checksum, sizeof(out->checksum), "%u", sum);
}

static void answer_sync(const iw_host_reply_t& reply)
{
    uint8_t packet[IW_HOST_OOB_HEADER + sizeof(SYNC_DATA_RESPONSE) + SYNC_PENDING_BYTES] = {};

    memset(packet, 0xFF, IW_HOST_OOB_HEADER);
    memcpy(packet + IW_HOST_OOB_HEADER, SYNC_DATA_RESPONSE, sizeof(SYNC_DATA_RESPONSE));
    reply.send(reply.socket, packet, sizeof(packet), 0, reply.to, reply.to_size);
}

static size_t from_pc(uint8_t* data, size_t size, const iw_host_reply_t& reply)
{
    if (iw_host_oob_is(data, size, "syncData"))
    {
        answer_sync(reply);
        return 0;
    }

    return iw_host_stats_from_pc(data, size);
}

static const iw_host_t HOST = { "S1", "net_port", { "protocol", "checksum", "statver", "password", "name" }, TRAILER_MARK, nullptr, 0, net_checksum, hosting_match, client_slots, count_clients, info_tail, server_numbers, from_pc };

bool s1_host_pc_client(const void* client)
{
    if (!client)
        return false;

    const uint8_t* const record = (const uint8_t*)client;
    uint16_t port = 0;

    memcpy(&port, record + CLIENT_PORT, sizeof(port));
    return iw_host_joined(record + CLIENT_ADDRESS, port);
}

bool s1_host_install()
{
    g_base = (uintptr_t)get_base_address();
    iw_host_use(&HOST);

    const bool open = patch_code(g_base + s1_addr::server::SV_DirectConnect_unregisteredJz, UNREGISTERED_ALLOWED, sizeof(UNREGISTERED_ALLOWED)) &&
                      patch_code(g_base + s1_addr::server::SV_UserinfoChanged_partyAddressDrop, PARTY_ADDRESS_SKIPPED, sizeof(PARTY_ADDRESS_SKIPPED));

    if (!open)
        log_warning("host", "connects from outside the party could not be allowed, PCs cannot join private matches");

    return open;
}
