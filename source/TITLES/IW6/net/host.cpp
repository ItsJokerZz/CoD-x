#include "TITLES/IW6/includes.hpp"

static constexpr size_t SYNC_DATA_QPORT = IW_HOST_OOB_HEADER + sizeof("syncData");
static constexpr size_t QPORT = 2;
static constexpr size_t CLIENT_STRIDE = 473728;
static constexpr size_t CLIENT_BOT = 204508;
static constexpr int CLIENT_CONNECTED = 3;
static constexpr size_t CLIENT_ADDRESS = 44;
static constexpr size_t CLIENT_PORT = 48;
static constexpr uint32_t GAME_PORT = 27016;
static constexpr char INFO_TAIL[] = "\\protocol\\1\\shortversion\\1.0";
static constexpr char PLAYERDATA_DEF[] = "mp/playerdata.def";
static constexpr uint32_t PLAYERDATA_SIZE = 37884;
static constexpr uint8_t TRAILER_MARK = 0x02;

using protocol_version_t = uint32_t (*)();
using ddl_get_def_t = uintptr_t (*)(const char* name, uint32_t size);
using ddl_number_t = uint32_t (*)(uintptr_t def);

static uintptr_t g_base = 0;

static bool hosting_match()
{
    const uintptr_t dvar = *(const uintptr_t*)(g_base + iw6_addr::server::sv_running);

    return dvar && *(const uint8_t*)(dvar + IW_DVAR_CURRENT) && !iw_join_target(nullptr);
}

static int client_slots()
{
    return *(const int32_t*)(g_base + iw6_addr::server::svs_clientCount);
}

static void count_clients(int* humans, int* bots)
{
    *humans = 0;
    *bots = 0;

    const int count = client_slots();
    const uintptr_t clients = *(const uintptr_t*)(g_base + iw6_addr::server::svs_clients);

    if (!clients || count <= 0 || count > IW_HOST_CLIENTS_MAX)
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

static void info_tail(char* out, size_t size)
{
    str_copy(out, size, INFO_TAIL);
}

static void server_numbers(iw_host_numbers_t* out)
{
    const uintptr_t def = ((ddl_get_def_t)(g_base + iw6_addr::profile::DDL_GetDef))(PLAYERDATA_DEF, PLAYERDATA_SIZE);

    snprintf(out->protocol, sizeof(out->protocol), "%d", (int32_t)((protocol_version_t)(g_base + iw6_addr::server::SV_GetProtocolVersion))());
    snprintf(out->checksum, sizeof(out->checksum), "%d", *(const int32_t*)(g_base + iw6_addr::server::sv_checksum));

    if (def)
        snprintf(out->statver, sizeof(out->statver), "%d %u", (int32_t)((ddl_number_t)(g_base + iw6_addr::server::DDL_GetVersion))(def),
            ((ddl_number_t)(g_base + iw6_addr::server::DDL_GetChecksum))(def));
}

static size_t from_pc(uint8_t* data, size_t size, const iw_host_reply_t&)
{
    if (!iw_host_oob_is(data, size, "syncData") || size < SYNC_DATA_QPORT + QPORT)
        return iw_host_stats_from_pc(data, size);

    memmove(data + SYNC_DATA_QPORT, data + SYNC_DATA_QPORT + QPORT, size - SYNC_DATA_QPORT - QPORT);
    return size - QPORT;
}

static const iw_host_t HOST = { "IW6", nullptr, { "protocol", "checksum", "statver", "password", "name" }, TRAILER_MARK, nullptr, 0, net_checksum, hosting_match, client_slots, count_clients, info_tail, server_numbers, from_pc };

bool iw6_host_pc_client(const void* client)
{
    if (!client)
        return false;

    const uint8_t* const record = (const uint8_t*)client;
    uint16_t port = 0;

    memcpy(&port, record + CLIENT_PORT, sizeof(port));
    return iw_host_joined(record + CLIENT_ADDRESS, port);
}

bool iw6_host_pc_client_num(int num)
{
    const int count = client_slots();
    const uintptr_t clients = *(const uintptr_t*)(g_base + iw6_addr::server::svs_clients);

    if (!clients || num < 0 || num >= count || num >= IW_HOST_CLIENTS_MAX)
        return false;

    return iw6_host_pc_client((const void*)(clients + CLIENT_STRIDE * (size_t)num));
}

bool iw6_host_install()
{
    g_base = (uintptr_t)get_base_address();
    iw_host_use(&HOST);

    const bool search = patch_value<uint32_t>(g_base + iw6_addr::net::CL_LanSearch_portA, GAME_PORT) &&
                        patch_value<uint32_t>(g_base + iw6_addr::net::CL_LanSearch_portB, GAME_PORT);

    if (!search)
        log_warning("host", "the LAN search port could not be patched, consoles without CoD-x may show up");

    return search;
}
