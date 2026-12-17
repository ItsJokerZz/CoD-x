#include "TITLES/H1/includes.hpp"


enum unlock_kind_t
{
    UNLOCK_WEAPONS,
    UNLOCK_ATTACHMENTS,
    UNLOCK_RETICLES,
    UNLOCK_KILLSTREAKS,
    UNLOCK_PERKS,
    UNLOCK_ITEMS,
    UNLOCK_LOOT,
    UNLOCK_CHALLENGES,
    UNLOCK_CLASSES,
    UNLOCK_CAMOS,
    UNLOCK_COUNT,
};

struct toggle_t
{
    const char* dvar;
    uintptr_t   handle;
    int         seen;
};

static toggle_t g_toggles[UNLOCK_COUNT] = {
    { "cg_unlockall_weapons", 0, -1 },
    { "cg_unlockall_attachments", 0, -1 },
    { "cg_unlockall_reticles", 0, -1 },
    { "cg_unlockall_killstreaks", 0, -1 },
    { "cg_unlockall_perks", 0, -1 },
    { "cg_unlockall_items", 0, -1 },
    { "cg_unlockall_loot", 0, -1 },
    { "cg_unlockall_challenges", 0, -1 },
    { "cg_unlockall_classes", 0, -1 },
    { "cg_unlockall_camos", 0, -1 },
};

struct unlock_type_t
{
    const char*   type;
    unlock_kind_t kind;
};

static const unlock_type_t EXACT_TYPES[] = {
    { "weaponCamo", UNLOCK_CAMOS },
    { "weapon", UNLOCK_WEAPONS },
    { "loot", UNLOCK_LOOT },
};

static const unlock_type_t PART_TYPES[] = {
    { "ttachment", UNLOCK_ATTACHMENTS },
    { "eticle", UNLOCK_RETICLES },
    { "treak", UNLOCK_KILLSTREAKS },
    { "perk", UNLOCK_PERKS },
    { "Perk", UNLOCK_PERKS },
};

static constexpr uint32_t UNLOCK_TYPE_COLUMN = 1;
static constexpr uint32_t LOCKED_BY_CHALLENGE = 1;
static constexpr int32_t ITEM_SOURCE_DEFAULT = 0;
static constexpr int32_t ITEM_SOURCE_ENTITLEMENT = 3;
static constexpr int32_t ITEM_SOURCE_CHALLENGE = 4;
static constexpr size_t STRING_TABLE_COLUMNS = 8;
static constexpr size_t STRING_TABLE_ROWS = 12;
static constexpr size_t STRING_TABLE_VALUES = 16;
static constexpr size_t STRING_TABLE_CELL = 16;

static void* LiveStorage_IsItemUnlockedFromTable_LocalClient_s = nullptr;
static void* LiveStorage_IsItemUnlockedFromTable_s = nullptr;
static void* LiveStorage_GetLootItemSource_s = nullptr;
static volatile bool g_ready = false;

static bool toggle_on(int index)
{
    const uintptr_t dvar = g_toggles[index].handle;

    return dvar && *(const uint8_t*)(dvar + IW_DVAR_CURRENT) != 0;
}

static unlock_kind_t kind_for_row(uint64_t table, uint32_t row)
{
    const char* type = nullptr;

    if (table && readable((uintptr_t)table, STRING_TABLE_VALUES + sizeof(uintptr_t)))
    {
        const int32_t columns = *(const int32_t*)(table + STRING_TABLE_COLUMNS);
        const int32_t rows = *(const int32_t*)(table + STRING_TABLE_ROWS);
        const uintptr_t values = *(const uintptr_t*)(table + STRING_TABLE_VALUES);

        if (values && (int32_t)row < rows && (int32_t)UNLOCK_TYPE_COLUMN < columns)
            type = *(const char* const*)(values + ((size_t)row * (size_t)columns + UNLOCK_TYPE_COLUMN) * STRING_TABLE_CELL);
    }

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
    return toggle_on(kind_for_row(table, row));
}

static uint32_t LiveStorage_IsItemUnlockedFromTable_LocalClient_d(uint32_t controller, uint64_t table, uint32_t row)
{
    if (row_unlocked(table, row))
        return 0;

    const uint32_t locked = ((uint32_t (*)(uint32_t, uint64_t, uint32_t))LiveStorage_IsItemUnlockedFromTable_LocalClient_s)(controller, table, row);


    return locked == LOCKED_BY_CHALLENGE && toggle_on(UNLOCK_CHALLENGES) ? 0 : locked;
}

static uint32_t LiveStorage_IsItemUnlockedFromTable_d(uint32_t controller, uint64_t stats, uint64_t common, uint64_t table, uint32_t row, uint64_t extra)
{
    if (row_unlocked(table, row))
        return 0;

    const uint32_t locked = ((uint32_t (*)(uint32_t, uint64_t, uint64_t, uint64_t, uint32_t, uint64_t))LiveStorage_IsItemUnlockedFromTable_s)(controller, stats, common, table, row, extra);


    return locked == LOCKED_BY_CHALLENGE && toggle_on(UNLOCK_CHALLENGES) ? 0 : locked;
}

static int32_t LiveStorage_GetLootItemSource_d(uint32_t guid)
{
    const int32_t source = ((int32_t (*)(uint32_t))LiveStorage_GetLootItemSource_s)(guid);

    if (source == ITEM_SOURCE_ENTITLEMENT)
        return ITEM_SOURCE_DEFAULT;

    if (source == ITEM_SOURCE_CHALLENGE)
        return toggle_on(UNLOCK_CHALLENGES) ? ITEM_SOURCE_DEFAULT : source;

    if (source > ITEM_SOURCE_DEFAULT && toggle_on(UNLOCK_LOOT))
        return ITEM_SOURCE_DEFAULT;

    return source;
}

bool h1_unlock_ready()
{
    return g_ready;
}

static void register_toggles()
{
    for (toggle_t& toggle : g_toggles)
    {
        const uintptr_t existing = iw_dvar_find(toggle.dvar);
        toggle.handle = existing ? existing : h1_dvar_register_bool(toggle.dvar, false, 0);
    }

    __sync_synchronize();
    g_ready = true;
}

static void save_changes()
{
    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        const int now = toggle_on(i) ? 1 : 0;

        if (now == g_toggles[i].seen)
            continue;

        const bool first = g_toggles[i].seen < 0;
        g_toggles[i].seen = now;

        if (first)
            continue;

        char path[256];
        char line[64];
        snprintf(line, sizeof(line), "%s %d", g_toggles[i].dvar, now);

        if (!console_config_path(path, sizeof(path)) || !console_config_set_in(path, g_toggles[i].dvar, line))
            printf("[unlock] %s could not be saved to config.cfg\n", g_toggles[i].dvar);
    }
}

void h1_unlock_frame()
{
    if (!iw_console_ready())
        return;

    if (!g_ready)
        register_toggles();

    save_changes();
}

static constexpr char UNLOCK_PREFIX[] = "cg_unlockall_";

static const char* toggle_name(int index)
{
    const char* const dvar = g_toggles[index].dvar;

    if (!strncmp(dvar, UNLOCK_PREFIX, sizeof(UNLOCK_PREFIX) - 1))
        return dvar + sizeof(UNLOCK_PREFIX) - 1;

    return dvar;
}

static void report_toggles(const bool* states)
{
    char text[512];
    int length = snprintf(text, sizeof(text), "unlock:");

    for (int i = 0; i < UNLOCK_COUNT && length > 0 && (size_t)length < sizeof(text); ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, " %s %s%s", toggle_name(i), states[i] ? "on" : "off", i + 1 < UNLOCK_COUNT ? "," : "");

    console_reply("unlock", "%s", text + sizeof("unlock:"));
}

static void apply_toggles(const bool* states)
{
    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        char command[80];

        snprintf(command, sizeof(command), "set %s %d\n", g_toggles[i].dvar, states[i] ? 1 : 0);
        iw_cbuf_add(command);
    }

    report_toggles(states);
}

static bool toggles_usable(const char* tag)
{
    if (g_ready)
        return true;

    console_error(tag, "the game is still starting, try again in a moment");
    return false;
}

void h1_unlockall(const char* value)
{
    if (!toggles_usable("unlockall"))
        return;

    const bool on = !value[0] || parse_bool_or(value, true);
    bool states[UNLOCK_COUNT];

    for (int i = 0; i < UNLOCK_COUNT; ++i)
        states[i] = on;

    apply_toggles(states);

    if (on)
    {
        iw_cbuf_add("set codx_stats_max 1\n");
        console_reply("unlockall", "prestige goes to one below the STATS menu's top and level to the top at the menus");
    }
}

void h1_unlock(const char* name, const char* value)
{
    if (!toggles_usable("unlock"))
        return;

    bool states[UNLOCK_COUNT];

    for (int i = 0; i < UNLOCK_COUNT; ++i)
        states[i] = toggle_on(i);

    if (!name[0])
    {
        report_toggles(states);
        return;
    }

    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        if (strcasecmp(name, toggle_name(i)))
            continue;

        states[i] = value[0] ? parse_bool_or(value, states[i]) : !states[i];
        apply_toggles(states);
        return;
    }

    console_error("unlock", "no toggle named %s, type unlock to list them", name);
}

static constexpr uint8_t LEA_R12 = 0x25;
static constexpr uint8_t LEA_R13 = 0x2D;

static bool point_lea(uintptr_t base, uintptr_t site, uintptr_t target, uint8_t reg)
{
    const uint8_t lea[] = { 0x4C, 0x8D, reg };
    const int32_t displacement = (int32_t)((int64_t)target - (int64_t)(site + sizeof(lea) + sizeof(int32_t)));
    uint8_t code[sizeof(lea) + sizeof(int32_t)];

    memcpy(code, lea, sizeof(lea));
    memcpy(code + sizeof(lea), &displacement, sizeof(displacement));
    return patch_code(base + site, code, sizeof(code));
}

static bool restore_lock_state(uintptr_t base)
{
    static const uint8_t state[] = { 0x85, 0xC0, 0x0F, 0x85, 0x2E, 0x01, 0x00, 0x00 };
    static const uint8_t status[] = { 0xC5, 0xFA, 0x2A, 0x45, 0xC8 };
    static const uint8_t reason[] = { 0x0F, 0x84, 0x09, 0x01, 0x00, 0x00 };
    static const uint8_t status_by_ref[] = { 0xC4, 0xC1, 0x7A, 0x2A, 0xC6 };
    static const uint8_t quantity[] = { 0x75, 0x4B };

    bool ok = patch_code(base + h1_addr::content::Lua_GetItemLockState_state, state, sizeof(state));
    ok = patch_code(base + h1_addr::content::Lua_GetItemLockState_status, status, sizeof(status)) && ok;
    ok = patch_code(base + h1_addr::content::Lua_GetItemLockState_reason, reason, sizeof(reason)) && ok;
    ok = point_lea(base, h1_addr::content::Lua_GetItemLockState_locked, h1_addr::content::lockStateLocked, LEA_R12) && ok;
    ok = point_lea(base, h1_addr::content::Lua_GetItemLockState_unloaded, h1_addr::content::lockStateLocked, LEA_R12) && ok;
    ok = patch_code(base + h1_addr::content::Lua_GetItemLockStateByItemRef_status, status_by_ref, sizeof(status_by_ref)) && ok;
    ok = point_lea(base, h1_addr::content::Lua_GetItemLockStateByItemRef_locked, h1_addr::content::lockStateLocked, LEA_R13) && ok;
    ok = point_lea(base, h1_addr::content::Lua_GetItemLockStateByItemRef_unloaded, h1_addr::content::lockStateLocked, LEA_R13) && ok;
    ok = patch_code(base + h1_addr::content::Lua_Inventory_GetItemQuantity_source, quantity, sizeof(quantity)) && ok;
    return ok;
}

bool h1_unlock_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int hooked = 0;

    if (!restore_lock_state(base))
        printf("[unlock] the game's item lock check could not be restored, items may show unlocked\n");

    hooked += HOOK(LiveStorage_IsItemUnlockedFromTable_LocalClient, base + h1_addr::content::LiveStorage_IsItemUnlockedFromTable_LocalClient) ? 1 : 0;
    hooked += HOOK(LiveStorage_IsItemUnlockedFromTable, base + h1_addr::content::LiveStorage_IsItemUnlockedFromTable) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetLootItemSource, base + h1_addr::content::LiveStorage_GetLootItemSource) ? 1 : 0;

    if (hooked != 3)
        printf("[unlock] only %d of 3 unlock hooks are on, some items stay locked\n", hooked);

    return hooked == 3;
}
