#include "TITLES/S1/includes.hpp"

using start_map_t = void (*)(int64_t client, const char* map, bool preloaded, bool migrate);
using map_flag_t = int32_t;

static constexpr char VIRTUAL_LOBBY_PREFIX[] = "mp_vlobby";

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

bool s1_hosting_match()
{
    char map[64];
    map[0] = 0;
    iw_dvar_text(iw_dvar_find("mapname"), IW_DVAR_CURRENT, map, sizeof(map));

    return strncmp(map, VIRTUAL_LOBBY_PREFIX, sizeof(VIRTUAL_LOBBY_PREFIX) - 1) != 0;
}

bool s1_in_match()
{
    return iw_dvar_on("cl_ingame", false);
}

void s1_map_restart(bool load_scripts)
{
    *(volatile map_flag_t*)(base() + s1_addr::server::sv_loadScripts) = load_scripts ? 1 : 0;
    *(volatile map_flag_t*)(base() + s1_addr::server::sv_migrate) = 0;
    *(volatile uint8_t*)(base() + s1_addr::server::sv_map_restart) = 1;
}

void s1_start_party_map(const char* map, bool)
{
    ((start_map_t)(base() + s1_addr::server::SV_StartMapForParty))(0, map, true, false);
}
