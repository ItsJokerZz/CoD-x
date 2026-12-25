#include "TITLES/IW6/includes.hpp"

using start_map_t = void (*)(int64_t client, const char* map, bool preloaded, bool migrate);
using map_restart_t = void (*)(int load_scripts, int migrate);

static constexpr int32_t CLIENT_CONNECTED = 5;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static int32_t connection_status()
{
    return *(const volatile int32_t*)(base() + iw6_addr::client::connectionStatus);
}

bool iw6_in_match()
{
    return connection_status() >= CLIENT_CONNECTED;
}

void iw6_map_restart(bool load_scripts)
{
    ((map_restart_t)(base() + iw6_addr::server::SV_MapRestart))(load_scripts ? 1 : 0, 0);
}

void iw6_start_party_map(const char* map, bool hosting)
{
    volatile uint8_t* const remote_map = (volatile uint8_t*)(base() + iw6_addr::client::cls_remoteMap);

    if (!hosting && connection_status() == 0 && *remote_map)
        *remote_map = 0;

    ((start_map_t)(base() + iw6_addr::server::SV_StartMapForParty))(0, map, false, false);
}
