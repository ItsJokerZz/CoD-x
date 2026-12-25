#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

struct zone_load_t
{
    const char* name;
    uint32_t    flags;
    uint32_t    frees;
    uint8_t     rest[24];
};

struct zone_record_t
{
    uint16_t name;
    uint8_t  pad[2];
    uint32_t flags;
    uint8_t  rest[168];
};

static_assert(sizeof(zone_load_t) == 40);
static_assert(sizeof(zone_record_t) == 176);

struct zone_name_t
{
    char     name[64];
    uint32_t flags;
    uint32_t pad;
    uint32_t state;
    uint32_t reserved;
};

static_assert(sizeof(zone_name_t) == 80);

using plain_t = void (*)();

static constexpr uint32_t MODE_ZONE = 0x40;
static constexpr uint32_t LEVEL_ZONE = 0x100;
static constexpr uint32_t KEEP_OTHERS = 0x40000000;
static constexpr uint32_t RESTART_FREES = 0x2001100;
static constexpr uint32_t MODE_BITS = 0xF;
static constexpr int RECORDS_MAX = 64;
static constexpr int CALL_ZONES = 10;
static constexpr size_t ZONE_NAME_ENTRY = sizeof(zone_name_t);
static constexpr int ZONE_NAMES = 64;
static constexpr int HASH_BUCKETS = 152576;
static constexpr size_t ASSET_ENTRY = 32;
static constexpr size_t ASSET_IN_USE = 17;
static constexpr size_t ASSET_NEXT = 20;
static constexpr uint32_t WEAPONS_MAX = 512;
static constexpr char MODE_COMMON[] = "zm_common";
static constexpr int ZOMBIES = 0;
static constexpr char PC_CORE[] = "core_common-pc";

static volatile bool g_expected = false;
static volatile bool g_loading = false;

void* t7_usermap::DB_GetPatchZones_s = nullptr;
void* t7_usermap::Com_IsCommonFastFileLoaded_s = nullptr;

uint64_t t7_usermap::DB_GetPatchZones_d(HOOK_ARGS)
{
    if (g_loading || ((uint32_t)a1 & MOD_ZONE_MARK))
        return 0;

    return ((hook_passthrough_t)DB_GetPatchZones_s)(HOOK_FORWARD);
}

static bool pc_core_name(const char* name)
{
    const size_t length = strnlen(name, sizeof(zone_name_t::name));
    const size_t core = sizeof(PC_CORE) - 1;

    return length >= core && !strncasecmp(name + length - core, PC_CORE, core);
}

uint64_t t7_usermap::Com_IsCommonFastFileLoaded_d(HOOK_ARGS)
{
    zone_name_t* const names = (zone_name_t*)game_offset(t7_addr::assets::g_zoneNames);

    for (int i = 1; i <= ZONE_NAMES; ++i)
        if ((names[i].flags & MODE_ZONE) && !(names[i].flags & MOD_ZONE_MARK) && pc_core_name(names[i].name))
            names[i].flags |= MOD_ZONE_MARK;

    return ((hook_passthrough_t)Com_IsCommonFastFileLoaded_s)(HOOK_FORWARD);
}

static void load_zones(const zone_load_t* zones, int count)
{
    ((hook_passthrough_t)DB_LoadXAssets_s)((uint64_t)zones, (uint64_t)count, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

static zone_record_t* records(int* count)
{
    const int listed = *(const int32_t*)game_offset(t7_addr::assets::g_zoneCount);

    *count = listed < 0 ? 0 : listed > RECORDS_MAX ? RECORDS_MAX : listed;

    return (zone_record_t*)game_offset(t7_addr::assets::g_zones);
}

static bool is_ours(const zone_record_t& record)
{
    if (record.flags & MOD_ZONE_MARK)
        return true;

    if (!(record.flags & MODE_ZONE))
        return false;

    return pc_core_name((const char*)game_offset(t7_addr::assets::g_zoneNames) + ZONE_NAME_ENTRY * record.name);
}

bool t7_usermap::menu_mods_there()
{
    int count = 0;
    const zone_record_t* const zones = records(&count);

    for (int i = 0; i < count; ++i)
        if ((zones[i].flags & MOD_ZONE_MARK) && (zones[i].flags & MODE_ZONE))
            return true;

    return false;
}

int t7_usermap::mark_menu_zones()
{
    int count = 0;
    int marked = 0;
    zone_record_t* const zones = records(&count);

    for (int i = 0; i < count; ++i)
    {
        if (!is_ours(zones[i]) || (zones[i].flags & LEVEL_ZONE))
            continue;

        zones[i].flags |= LEVEL_ZONE;
        ++marked;
    }

    return marked;
}

static void clear_assets_in_use()
{
    if (*(const int32_t*)game_offset(t7_addr::assets::g_keepAssetsInUse))
        return;

    const uint32_t* const buckets = (const uint32_t*)game_offset(t7_addr::assets::db_hashTable);
    uint8_t* const entries = (uint8_t*)game_offset(t7_addr::assets::g_assetEntryPool);

    ((plain_t)game_offset(t7_addr::assets::R_SyncRenderThread))();

    for (int i = 0; i < HASH_BUCKETS; ++i)
        for (uint32_t at = buckets[i]; at; at = *(const uint32_t*)(entries + ASSET_ENTRY * at + ASSET_NEXT))
            entries[ASSET_ENTRY * at + ASSET_IN_USE] = 0;
}

static void clear_weapons()
{
    int32_t* const registered = (int32_t*)game_offset(t7_addr::server::bg_weaponCount);

    if (*registered <= 0 || (uint32_t)*registered > WEAPONS_MAX)
        return;

    *(int32_t*)game_offset(t7_addr::server::bg_weaponSide) = 0;
    ((plain_t)game_offset(t7_addr::server::BG_ClearWeaponDef))();
    *registered = 0;
    *(int32_t*)game_offset(t7_addr::server::bg_weaponVariantCount) = 0;
}

bool t7_usermap::menus_restart_call(const void* list, int count)
{
    const zone_load_t* const zones = (const zone_load_t*)list;

    return zones && count == 1 && !zones->name && zones->frees == RESTART_FREES;
}

void t7_usermap::swap_menu_mods()
{
    zone_load_t nothing = {};

    if (free_menu_mods())
        load_menu_mods(menu_mode_there());

    load_zones(&nothing, 1);
}

bool t7_usermap::free_menu_mods()
{
    const int marked = mark_menu_zones();

    if (!marked)
        return true;

    clear_assets_in_use();
    clear_weapons();
    log_info("maps", "Unloading %d mod zone(s) in the menus", marked);

    zone_load_t unload = {};

    unload.frees = LEVEL_ZONE;
    forget_tables();
    load_zones(&unload, 1);

    int count = 0;
    int left = 0;
    zone_record_t* const zones = records(&count);

    for (int i = 0; i < count; ++i)
    {
        if (!is_ours(zones[i]) || !(zones[i].flags & LEVEL_ZONE))
            continue;

        zones[i].flags &= ~LEVEL_ZONE;
        ++left;
    }

    if (left)
        log_warning("maps", "%d mod zone(s) did not unload, they stay until the next match", left);

    return !left;
}

int t7_usermap::menu_mode_there()
{
    int count = 0;
    int mode = -1;
    const zone_record_t* const zones = records(&count);

    for (int i = 0; i < count && mode < 0; ++i)
        if ((zones[i].flags & MODE_ZONE) && !is_ours(zones[i]))
            mode = menu_mode_of((const char*)game_offset(t7_addr::assets::g_zoneNames) + ZONE_NAME_ENTRY * zones[i].name);

    return mode;
}

bool t7_usermap::menu_mods_expected()
{
    return g_expected;
}

static void load_mode_common()
{
    uint32_t* const session = (uint32_t*)game_offset(t7_addr::client::sessionModes);
    const uint32_t before = *session;
    zone_load_t common = {};

    common.name = MODE_COMMON;
    common.flags = MODE_ZONE;
    common.frees = MODE_ZONE;
    *session = before & ~MODE_BITS;
    load_zones(&common, 1);
    *session = before;
}

bool t7_usermap::load_menu_mods(int mode)
{
    static mod_zone_t mods[MOD_ZONES_MAX];
    zone_load_t calls[CALL_ZONES] = {};
    const char* listed[MOD_ZONES_MAX + 1];
    bool changed = false;
    bool pc = false;
    int filled = 0;
    int names = 0;
    const int count = mod_level_zones(t7_cmd::FRONTEND_MAP, mode < 0 ? ZOMBIES : mode, mods, MOD_ZONES_MAX, &changed, &pc);

    g_expected = count > 0;

    if (changed)
        forget_scripts();

    if (!count)
    {
        t7_zoneload_keep_streams_of(nullptr, 0);
        return false;
    }

    if (mode < 0)
        load_mode_common();

    if (pc && zone_file_named(PC_CORE))
    {
        listed[names++] = PC_CORE;
        calls[filled++] = { PC_CORE, MODE_ZONE, KEEP_OTHERS, {} };
    }

    for (int i = 0; i < count; ++i)
        listed[names++] = mods[i].name;

    t7_zoneload_keep_streams_of(listed, names);
    t7_zoneload_level_start(t7_cmd::FRONTEND_MAP);
    t7_zoneload_level_last(mods[count - 1].name);

    for (int i = 0; i < count; ++i)
    {
        calls[filled++] = { mods[i].name, MODE_ZONE | mods[i].mark, KEEP_OTHERS, {} };

        if (filled == CALL_ZONES || i + 1 == count)
        {
            g_loading = true;
            load_zones(calls, filled);
            g_loading = false;
            filled = 0;
        }
    }

    forget_tables();

    return true;
}
