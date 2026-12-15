#include "TITLES/S1/includes.hpp"

using register_bool_t = uintptr_t (*)(const char* name, uint8_t value, uint32_t flags);
using cbuf_add_text_t = void (*)(int client, const char* text);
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
    UNLOCK_SUPPLY_DROPS,
    UNLOCK_ADVANCED_DROPS,
    UNLOCK_COUNT,
    UNLOCK_ALWAYS = UNLOCK_COUNT,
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
    { "cg_unlockall_scorestreaks", 0, -1 },
    { "cg_unlockall_perks", 0, -1 },
    { "cg_unlockall_items", 0, -1 },
    { "cg_unlockall_loot", 0, -1 },
    { "cg_unlockall_challenges", 0, -1 },
    { "cg_unlockall_classes", 0, -1 },
    { "cg_unlockall_camos", 0, -1 },
    { "cg_unlimited_supply_drops", 0, -1 },
    { "cg_unlimited_advanced_drops", 0, -1 },
};

struct unlock_type_t
{
    const char*   type;
    unlock_kind_t kind;
};

static const unlock_type_t EXACT_TYPES[] = {
    { "title", UNLOCK_ALWAYS },
    { "icon", UNLOCK_ALWAYS },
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
static volatile bool g_ready = false;
static uint32_t g_owned[OWNED_MAX] = {};
static int g_owned_count = 0;
static bool g_owned_ready = false;
static uintptr_t g_owned_parts = 0;

static bool toggle_on(int index)
{
    const uintptr_t dvar = g_toggles[index].handle;

    return dvar && *(const uint8_t*)(dvar + IW_DVAR_CURRENT) != 0;
}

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
    const unlock_kind_t kind = kind_for_row(table, row);

    return kind == UNLOCK_ALWAYS || toggle_on(kind);
}

static uint32_t LiveStorage_IsItemUnlockedFromTable_LocalClient_d(uint32_t controller, uint64_t table, uint32_t row)
{
    if (row_unlocked(table, row))
        return 0;

    const uint32_t locked = ((uint32_t (*)(uint32_t, uint64_t, uint32_t))LiveStorage_IsItemUnlockedFromTable_LocalClient_s)(controller, table, row);

    return locked == LOCKED_BY_CHALLENGE && toggle_on(UNLOCK_CHALLENGES) ? 0 : locked;
}

static uint32_t LiveStorage_IsItemUnlockedFromTable_d(uint32_t controller, uint64_t buffer, uint64_t table, uint32_t row, uint64_t extra)
{
    if (row_unlocked(table, row))
        return 0;

    const uint32_t locked = ((uint32_t (*)(uint32_t, uint64_t, uint64_t, uint32_t, uint64_t))LiveStorage_IsItemUnlockedFromTable_s)(controller, buffer, table, row, extra);

    return locked == LOCKED_BY_CHALLENGE && toggle_on(UNLOCK_CHALLENGES) ? 0 : locked;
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

    if ((source == ITEM_SOURCE_STORE || source == ITEM_SOURCE_LOOT) && (toggle_on(UNLOCK_LOOT) || dlc_owned(guid) || s1_loot_owned(guid)))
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

bool s1_unlock_ready()
{
    return g_ready;
}

static void register_toggles()
{
    const register_bool_t register_bool = (register_bool_t)((uintptr_t)get_base_address() + s1_addr::console::Dvar_RegisterBool);

    for (toggle_t& toggle : g_toggles)
    {
        const uintptr_t existing = iw_dvar_find(toggle.dvar);
        toggle.handle = existing ? existing : register_bool(toggle.dvar, 0, 0);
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

void s1_unlock_frame()
{
    if (!iw_console_ready())
        return;

    if (!g_ready)
        register_toggles();

    read_owned();
    save_changes();
}

static constexpr char UNLOCK_PREFIX[] = "cg_unlockall_";
static constexpr char UNLIMITED_PREFIX[] = "cg_unlimited_";

static const char* toggle_name(int index)
{
    const char* const dvar = g_toggles[index].dvar;

    if (!strncmp(dvar, UNLOCK_PREFIX, sizeof(UNLOCK_PREFIX) - 1))
        return dvar + sizeof(UNLOCK_PREFIX) - 1;

    if (!strncmp(dvar, UNLIMITED_PREFIX, sizeof(UNLIMITED_PREFIX) - 1))
        return dvar + sizeof(UNLIMITED_PREFIX) - 1;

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
    const cbuf_add_text_t add_text = (cbuf_add_text_t)((uintptr_t)get_base_address() + s1_addr::console::Cbuf_AddText);

    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        char command[80];

        snprintf(command, sizeof(command), "set %s %d\n", g_toggles[i].dvar, states[i] ? 1 : 0);
        add_text(0, command);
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

void s1_unlockall(const char* value)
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
        const cbuf_add_text_t add_text = (cbuf_add_text_t)((uintptr_t)get_base_address() + s1_addr::console::Cbuf_AddText);

        add_text(0, "set codx_stats_max 1\n");
        console_reply("unlockall", "prestige goes to one below the STATS menu's top and level to the top at the menus");
    }
}

void s1_unlock(const char* name, const char* value)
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

bool s1_unlock_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int hooked = 0;

    hooked += HOOK(LiveStorage_IsItemUnlockedFromTable_LocalClient, base + s1_addr::content::LiveStorage_IsItemUnlockedFromTable_LocalClient) ? 1 : 0;
    hooked += HOOK(LiveStorage_IsItemUnlockedFromTable, base + s1_addr::content::LiveStorage_IsItemUnlockedFromTable) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetLootItemSource, base + s1_addr::content::LiveStorage_GetLootItemSource) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetItemPackLock, base + s1_addr::content::LiveStorage_GetItemPackLock) ? 1 : 0;
    hooked += HOOK(LiveStorage_GetItemEntitlementLock, base + s1_addr::content::LiveStorage_GetItemEntitlementLock) ? 1 : 0;


    if (hooked != 5)
        printf("[unlock] only %d of 5 unlock hooks are on, some items stay locked\n", hooked);

    return hooked == 5;
}
