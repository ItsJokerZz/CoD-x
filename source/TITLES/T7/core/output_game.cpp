#include "TITLES/T7/includes.hpp"

#include "SHARED/console/output.hpp"
#include "TITLES/T7/console/dvars.hpp"

static constexpr uint32_t WEAPON_INDEX = 0x1FF;
static constexpr uint32_t WEAPON_ASSET = 23;
static constexpr uintptr_t WEAPON_MODE = 16;
static constexpr int32_t MODE_UNSET = 3;
static constexpr int32_t DVAR_INVALID = -1337;
static constexpr uint32_t DVAR_ARCHIVED = 1;
static constexpr uintptr_t DVAR_TEXT = 0x450;
static constexpr uintptr_t GAMETYPE_NAME = 16;
static constexpr uintptr_t RULES_CATEGORY = 0x38;
static constexpr uintptr_t RULES_PLAYLIST = 0x30;
static constexpr intptr_t CATEGORY_SIZE = 120;
static constexpr intptr_t CATEGORY_NAME = 16;
static constexpr int64_t CATEGORIES = 64;
static constexpr uintptr_t PARSE_TEXT = 0x158;
static constexpr uintptr_t PARSE_PLAYLIST = 0x118;
static constexpr uintptr_t PARSE_THREAD_SIZE = 0x4818;
static constexpr uintptr_t PARSE_DEPTH = 0x4400;
static constexpr uintptr_t PARSE_FILE_SIZE = 0x440;
static constexpr uintptr_t PARSE_LINE = 0x404;
static constexpr size_t DATE_DAY = 4;
static constexpr size_t DATE_DAY_SIZE = 6;
static constexpr size_t DATE_YEAR = 20;
static constexpr size_t NAME_TEXT = 96;

using parse_thread_t = int32_t (*)();
using find_asset_t = uintptr_t (*)(uint64_t type, const char* name, uint64_t create, uint64_t wait);

static void* BG_Cache_RegisterWeapon_s = nullptr;
static void* G_InitGame_s = nullptr;
static void* G_ShutdownGame_s = nullptr;

static bool g_finding = false;
static int32_t g_finding_mode = MODE_UNSET;

static uintptr_t weapon_find_mid(hook_context_t* context)
{
    g_finding = true;
    g_finding_mode = (int32_t)context->r15;

    return 0;
}

static uint64_t BG_Cache_RegisterWeapon_d(HOOK_ARGS)
{
    g_finding = false;

    const uint64_t weapon = ((hook_passthrough_t)BG_Cache_RegisterWeapon_s)(HOOK_FORWARD);

    if (!g_finding || (weapon & WEAPON_INDEX) || g_finding_mode == MODE_UNSET || !a2 || !*(const char*)a2)
        return weapon;

    const uintptr_t found = ((find_asset_t)game_offset(t7_addr::assets::DB_FindXAssetHeader))(WEAPON_ASSET, (const char*)a2, 1, 0);

    if (found && *(const int32_t*)(found + WEAPON_MODE) == g_finding_mode)
        output_weapon_unknown("BG_Cache_RegisterWeapon", (const char*)a2);

    return weapon;
}

static uint64_t G_InitGame_d(HOOK_ARGS)
{
    const char* const built = (const char*)game_offset(t7_addr::console::buildDate);
    char date[16];

    snprintf(date, sizeof(date), "%.*s %s", (int)DATE_DAY_SIZE, built + DATE_DAY, built + DATE_YEAR);
    output_game_starting(date);

    const uint64_t result = ((hook_passthrough_t)G_InitGame_s)(HOOK_FORWARD);

    output_game_started();

    return result;
}

static uint64_t G_ShutdownGame_d(HOOK_ARGS)
{
    output_game_shutdown((int)a1);

    return ((hook_passthrough_t)G_ShutdownGame_s)(HOOK_FORWARD);
}

static uintptr_t gametype_mid(hook_context_t* context)
{
    const char* const name = context->r14 ? *(const char* const*)(context->r14 + GAMETYPE_NAME) : nullptr;
    const char* const script = (const char*)context->rdi;

    if (name && script)
        output_gametype(name, script);

    return 0;
}

static uintptr_t category_mid(hook_context_t* context)
{
    const int64_t category = *(const int64_t*)(context->rbp - RULES_CATEGORY);

    if (category < 0 || category >= CATEGORIES)
        return 0;

    const char* const name = *(const char* const*)(game_offset(t7_addr::playlists::playlistCategories) + category * CATEGORY_SIZE + CATEGORY_NAME);

    if (name)
        output_category(name);

    return 0;
}

static uintptr_t config_mid(hook_context_t* context)
{
    const char* const config = (const char*)context->r12;
    const char* const playlist = *(const char* const*)(*(const int64_t*)(context->rbp - RULES_PLAYLIST) + context->r13);

    if (config && playlist)
        output_playlist_config(config, playlist);

    return 0;
}

static uintptr_t playlist_invalid_mid(hook_context_t* context)
{
    const uintptr_t stack = (uintptr_t)context + HOOK_CONTEXT_STACK;
    const char* const text = *(const char* const*)(stack + PARSE_TEXT);
    const int32_t thread = ((parse_thread_t)game_offset(t7_addr::playlists::Com_ParseThread))();
    const uintptr_t parse = game_offset(t7_addr::playlists::parseThreads) + PARSE_THREAD_SIZE * (uintptr_t)thread;
    const int32_t line = *(const int32_t*)(parse + PARSE_FILE_SIZE * (uintptr_t)*(const int32_t*)(parse + PARSE_DEPTH) + PARSE_LINE);

    output_playlist_invalid(text && text[-1] == '\n' ? line - 1 : line, *(const int32_t*)(stack + PARSE_PLAYLIST));

    return 0;
}

static bool dvar_accepts(uintptr_t dvar, int32_t value)
{
    const int32_t type = *(const int32_t*)(dvar + T7_DVAR_TYPE);

    if (type == T7_DVAR_ENUM)
        return value != DVAR_INVALID;

    return type != T7_DVAR_INT || (value >= *(const int32_t*)(dvar + T7_DVAR_DOMAIN_MIN) && value <= *(const int32_t*)(dvar + T7_DVAR_DOMAIN_MAX));
}

static uintptr_t dvar_parsed_mid(hook_context_t* context)
{
    const uintptr_t dvar = context->r15;

    if (!(*(const uint32_t*)(dvar + T7_DVAR_FLAGS) & DVAR_ARCHIVED) || dvar_accepts(dvar, (int32_t)context->rax))
        return 0;

    char name[NAME_TEXT];
    char domain[LINES_LEN];

    t7_dvar_label(dvar, name, sizeof(name));
    t7_dvar_domain(dvar, domain, sizeof(domain));
    output_dvar_invalid(name, (const char*)(context->rbp - DVAR_TEXT), domain);

    return 0;
}

bool t7_output_game_install()
{
    const bool weapons = hook_mid("BG_Cache_RegisterWeapon_find", game_offset(t7_addr::bgcache::BG_Cache_RegisterWeapon_find), weapon_find_mid) &&
                         HOOK(BG_Cache_RegisterWeapon, game_offset(t7_addr::bgcache::BG_Cache_RegisterWeapon));
    const bool games = HOOK(G_InitGame, game_offset(t7_addr::server::G_InitGame)) && HOOK(G_ShutdownGame, game_offset(t7_addr::server::G_ShutdownGame));
    const bool rules = hook_mid("Playlists_SetRules_gametype", game_offset(t7_addr::playlists::Playlists_SetRules_gametype), gametype_mid) &&
                       hook_mid("Playlists_SetRules_category", game_offset(t7_addr::playlists::Playlists_SetRules_category), category_mid) &&
                       hook_mid("Playlists_SetRules_config", game_offset(t7_addr::playlists::Playlists_SetRules_config), config_mid) &&
                       hook_mid("Playlists_Parse_invalidLine", game_offset(t7_addr::playlists::Playlists_Parse_invalidLine), playlist_invalid_mid);
    const bool dvars = hook_mid("Dvar_SetFromString_parsed", game_offset(t7_addr::console::Dvar_SetFromString_parsed), dvar_parsed_mid);

    return weapons && games && rules && dvars;
}
