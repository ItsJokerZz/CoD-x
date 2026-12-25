#include "TITLES/S1/includes.hpp"

using column_value_t = const char* (*)(uint64_t table, uint32_t row, uint32_t column);

enum unlock_kind_t
{
    UNLOCK_WEAPONS,
    UNLOCK_ATTACHMENTS,
    UNLOCK_RETICLES,
    UNLOCK_SCORESTREAKS,
    UNLOCK_PERKS,
    UNLOCK_ITEMS,
    UNLOCK_LOOT,
    UNLOCK_CHALLENGES,
    UNLOCK_CLASSES,
    UNLOCK_CAMOS,
    UNLOCK_EMBLEMS,
    UNLOCK_CARDS,
    UNLOCK_SUPPLY_DROPS,
    UNLOCK_ADVANCED_DROPS,
    UNLOCK_COUNT,
};

static iw_toggle_t g_toggles[UNLOCK_COUNT] = {
    { "cg_unlockall_weapons", 0, -1 },
    { "cg_unlockall_attachments", 0, -1 },
    { "cg_unlockall_reticles", 0, -1 },
    { "cg_unlockall_scorestreaks", 0, -1 },
    { "cg_unlockall_perks", 0, -1 },
    { "cg_unlockall_items", 0, -1 },
    { "cg_unlockall_loot", 0, -1 },
    { "cg_unlockall_challenges", 0, -1 },
    { "cg_unlockall_classes", 0, -1 },
    { "cg_unlockall_camos", 0, -1 },
    { "cg_unlockall_emblems", 0, -1 },
    { "cg_unlockall_cards", 0, -1 },
    { "cg_unlimited_supply_drops", 0, -1 },
    { "cg_unlimited_advanced_drops", 0, -1 },
};

struct unlock_type_t
{
    const char*   type;
    unlock_kind_t kind;
};

static const unlock_type_t EXACT_TYPES[] = {
    { "title", UNLOCK_CARDS },
    { "icon", UNLOCK_EMBLEMS },
    { "weaponCamo", UNLOCK_CAMOS },
    { "weapon", UNLOCK_WEAPONS },
    { "loot", UNLOCK_LOOT },
};

static const unlock_type_t PART_TYPES[] = {
    { "ttachment", UNLOCK_ATTACHMENTS },
    { "eticle", UNLOCK_RETICLES },
    { "treak", UNLOCK_SCORESTREAKS },
    { "perk", UNLOCK_PERKS },
    { "Perk", UNLOCK_PERKS },
};

static constexpr uint32_t UNLOCK_TYPE_COLUMN = 1;
static constexpr uint32_t LOCKED_BY_CHALLENGE = 1;
static constexpr uint32_t ITEM_SOURCE_DEFAULT = 0;
static constexpr uint32_t ITEM_SOURCE_LOOT = 1;
static constexpr uint32_t ITEM_SOURCE_STORE = 2;
static constexpr uint32_t ITEM_SOURCE_ENTITLEMENT = 3;
static constexpr int OWNED_MAX = 1024;
static constexpr uint32_t LOOT_FLAG = 0x40000000;
static constexpr size_t OWNED_TEXT = 1024;

static void* LiveStorage_IsItemUnlockedFromTable_LocalClient_s = nullptr;
static void* LiveStorage_IsItemUnlockedFromTable_s = nullptr;
static void* LiveStorage_GetLootItemSource_s = nullptr;
static void* LiveStorage_GetItemPackLock_s = nullptr;
static void* LiveStorage_GetItemEntitlementLock_s = nullptr;
static uint32_t g_owned[OWNED_MAX] = {};
static int g_owned_count = 0;
static bool g_owned_ready = false;
static uintptr_t g_owned_parts = 0;

static unlock_kind_t kind_for_row(uint64_t table, uint32_t row)
{
    const char* const type = table ? ((column_value_t)((uintptr_t)get_base_address() + s1_addr::content::StringTable_GetColumnValueForRow))(table, row, UNLOCK_TYPE_COLUMN) : nullptr;

    if (!type || !*type)
        return UNLOCK_ITEMS;

    unlock_kind_t kind = UNLOCK_ITEMS;
    bool found = false;

    for (const unlock_type_t& entry : EXACT_TYPES)
        if (!strcmp(type, entry.type))
        {
            kind = entry.kind;
            found = true;
            break;
        }

    if (!found)
        for (const unlock_type_t& entry : PART_TYPES)
            if (strstr(type, entry.type))
            {
                kind = entry.kind;
                break;
            }

    return kind;
}

static bool row_unlocked(uint64_t table, uint32_t row)
{
    return iw_toggle_on(kind_for_row(table, row));
}

static uint32_t LiveStorage_IsItemUnlockedFromTable_LocalClient_d(uint32_t controller, uint64_t table, uint32_t row)
{
    if (row_unlocked(table, row))
        return 0;

    const uint32_t locked = ((uint32_t (*)(uint32_t, uint64_t, uint32_t))LiveStorage_IsItemUnlockedFromTable_LocalClient_s)(controller, table, row);

    return locked == LOCKED_BY_CHALLENGE && iw_toggle_on(UNLOCK_CHALLENGES) ? 0 : locked;
}

static uint32_t LiveStorage_IsItemUnlockedFromTable_d(uint32_t controller, uint64_t buffer, uint64_t table, uint32_t row, uint64_t extra)
{
    if (row_unlocked(table, row))
        return 0;

    const uint32_t locked = ((uint32_t (*)(uint32_t, uint64_t, uint64_t, uint32_t, uint64_t))LiveStorage_IsItemUnlockedFromTable_s)(controller, buffer, table, row, extra);

    return locked == LOCKED_BY_CHALLENGE && iw_toggle_on(UNLOCK_CHALLENGES) ? 0 : locked;
}

static bool dlc_owned(uint32_t guid)
{
    const uint32_t key = guid & ~LOOT_FLAG;

    for (int i = 0; i < g_owned_count; ++i)
        if (g_owned[i] == key)
            return true;

    return false;
}

static void read_owned()
{
    if (g_owned_ready)
        return;

    if (!g_owned_parts)
        g_owned_parts = iw_dvar_find("codx_dlc_guids_count");

    char text[OWNED_TEXT];

    if (!g_owned_parts || !iw_dvar_text(g_owned_parts, IW_DVAR_CURRENT, text, sizeof(text)) || atoi(text) <= 0)
        return;

    const int parts = atoi(text);
    int count = 0;

    for (int part = 0; part < parts; ++part)
    {
        char name[48];
        snprintf(name, sizeof(name), "codx_dlc_guids_%d", part);

        const uintptr_t dvar = iw_dvar_find(name);

        if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, text, sizeof(text)))
            continue;

        for (char* at = text; *at && count < OWNED_MAX;)
        {
            char* end = nullptr;
            const unsigned long value = strtoul(at, &end, 16);

            if (end == at)
                break;

            g_owned[count++] = (uint32_t)value & ~LOOT_FLAG;
            at = end;

            while (*at == ' ')
                ++at;
        }
    }

    __sync_synchronize();
    g_owned_count = count;
    g_owned_ready = true;
}

static uint32_t LiveStorage_GetLootItemSource_d(uint32_t guid)
{
    const uint32_t source = ((uint32_t (*)(uint32_t))LiveStorage_GetLootItemSource_s)(guid);

    if (source == ITEM_SOURCE_ENTITLEMENT)
        return ITEM_SOURCE_DEFAULT;

    if ((source == ITEM_SOURCE_STORE || source == ITEM_SOURCE_LOOT) && (iw_toggle_on(UNLOCK_LOOT) || dlc_owned(guid) || s1_loot_owned(guid)))
        return ITEM_SOURCE_DEFAULT;

    return source;
}

static uint32_t LiveStorage_GetItemPackLock_d(uint32_t user, const char* packs, const char* season_pass, uint64_t* out)
{
    return 0;
}

static uint32_t LiveStorage_GetItemEntitlementLock_d(uint32_t user, const char* entitlements, uint64_t* out)
{
    return 0;
}

bool s1_unlock_emblems()
{
    return iw_toggle_on(UNLOCK_EMBLEMS) || iw_toggle_on(UNLOCK_CHALLENGES);
}

void s1_unlock_frame()
{
    if (iw_console_ready())
        read_owned();
}

bool s1_unlock_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int hooked = 0;

    iw_toggles_use(g_toggles, UNLOCK_COUNT);

    hooked += HOOK(LiveStorage_IsItemUnlockedFromTable_LocalClient, base + s1_addr::content::LiveStorage_IsItemUnlockedFromTable_LocalClient) ? 1 : 0;
    hooked += HOOK(LiveStorage_IsItemUnlockedFromTable, base + s1_addr::content::LiveStorage_IsItemUnlockedFromTable) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetLootItemSource, base + s1_addr::content::LiveStorage_GetLootItemSource) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetItemPackLock, base + s1_addr::content::LiveStorage_GetItemPackLock) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetItemEntitlementLock, base + s1_addr::content::LiveStorage_GetItemEntitlementLock) ? 1 : 0;

    if (hooked != 5)
        log_warning("unlock", "some items may stay locked, %d of 5 functions were hooked", hooked);

    return hooked == 5;
}
