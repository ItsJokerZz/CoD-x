#include "TITLES/H1/includes.hpp"

static constexpr char VIRTUAL_LOBBY_PREFIX[] = "mp_vlobby";
static constexpr size_t CLIENT_STRIDE = 947840;
static constexpr size_t BOT_TEAM_LIMITS = 47;
static constexpr size_t BOT_CONNECT_TYPE = 44;
static constexpr int BOT_TEAMS = 2;

using send_server_command_t = void (*)(uintptr_t client, int type, const char* format, ...);
using sv_map_t = void (*)(const char* map, bool preloaded);
using bot_settings_t = uint8_t* (*)(int edit, int unused);
using set_variant_t = void (*)(uintptr_t dvar, uint64_t value, int source);

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

bool h1_hosting_match()
{
    char map[64];
    map[0] = 0;
    iw_dvar_text(iw_dvar_find("mapname"), IW_DVAR_CURRENT, map, sizeof(map));

    return strncmp(map, VIRTUAL_LOBBY_PREFIX, sizeof(VIRTUAL_LOBBY_PREFIX) - 1) != 0;
}

bool h1_in_match()
{
    return iw_dvar_on("cl_ingame", false);
}

void h1_start_party_map(const char* map, bool)
{
    ((sv_map_t)(base() + h1_addr::server::SV_Map))(map, true);
}

void h1_map_restart(bool)
{
    char map[64];
    map[0] = 0;
    iw_dvar_text(iw_dvar_find("mapname"), IW_DVAR_CURRENT, map, sizeof(map));

    if (map[0])
        h1_start_party_map(map, true);
}

void h1_send_server_command(int client, int type, const char* text)
{
    uintptr_t target = 0;

    if (client >= 0)
    {
        const uintptr_t clients = *(const uintptr_t*)(base() + h1_addr::server::svsClients);

        if (!clients || client >= *(const int32_t*)(base() + h1_addr::server::svs_numclients))
            return;

        target = clients + CLIENT_STRIDE * (size_t)client;
    }

    ((send_server_command_t)(base() + h1_addr::server::SV_SendServerCommand))(target, type, "%s", text);
}

int h1_bot_limit_get(int team)
{
    if (team < 0 || team >= BOT_TEAMS)
        return 0;

    const uint8_t* const settings = ((bot_settings_t)(base() + h1_addr::server::BotSettings_GetActive))(0, 0);
    return settings ? settings[BOT_TEAM_LIMITS + team] : 0;
}

void h1_bot_limit_set(int team, int limit)
{
    if (team < 0 || team >= BOT_TEAMS)
        return;

    uint8_t* const settings = ((bot_settings_t)(base() + h1_addr::server::BotSettings_Get))(0, 0);

    if (settings)
        settings[BOT_TEAM_LIMITS + team] = (uint8_t)(limit < 0 ? 0 : limit);
}

void h1_bot_connect_set(uint32_t type)
{
    const uintptr_t dvar = *(const uintptr_t*)(base() + h1_addr::server::bot_connectType);

    if (dvar)
        ((set_variant_t)(base() + h1_addr::server::Dvar_SetVariant))(dvar, (uint64_t)type, 0);

    uint8_t* const settings = ((bot_settings_t)(base() + h1_addr::server::BotSettings_Get))(0, 0);

    if (settings)
        settings[BOT_CONNECT_TYPE] = (uint8_t)type;
}
