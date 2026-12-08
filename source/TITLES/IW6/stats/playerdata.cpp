#include "TITLES/IW6/includes.hpp"

using get_reserved_t = int32_t (*)(uint8_t* body, const char* name, uint32_t group);
using set_reserved_t = bool (*)(uint8_t* body, const char* name, uint32_t value, int64_t spare, int32_t group, int32_t unused);
using stricmp_t = int32_t (*)(const char* a, const char* b);
using get_def_t = void* (*)(const char* name, uint32_t size);
using init_state_t = void (*)(void* def, void* state, uint32_t group);
using move_to_path_t = char (*)(void* state, const uint32_t* path, int32_t count, int32_t* resolved);
using set_bool_t = int32_t (*)(void* state, void* buffer, int64_t flags, char value);
using set_int_t = int32_t (*)(void* state, void* buffer, int64_t flags, int64_t value);
using set_float_t = int32_t (*)(void* state, void* buffer, int64_t flags, float value);
using set_uint_t = int32_t (*)(void* state, void* buffer, int64_t flags, uint32_t value);
using sl_get_string_t = uint32_t (*)(const char* name, uint32_t user);
using sl_int_t = uint32_t (*)(int32_t value);
using sl_text_t = const char* (*)(uint32_t id);
using table_asset_t = void* (*)(const char* name, void** out);
using table_rows_t = int32_t (*)(void* table);
using table_cell_t = const char* (*)(void* table, int32_t row, int32_t column);
using cbuf_add_text_t = void (*)(int client, const char* text);
using find_row_t = int32_t (*)(void* table, int32_t column, const char* value);

struct ddl_buffer_t
{
    uint8_t* data;
    int32_t  size;
    int32_t  pad;
};

static constexpr char PLAYERDATA_DEF[] = "mp/playerdata.def";
static constexpr uint32_t DEF_SIZE = 0x93FC;
static constexpr uint32_t GROUP_RANKED = 0;
static constexpr uint32_t GROUP_COOP = 2;
static constexpr uint32_t GROUP_COMMON = 3;
static constexpr int32_t GROUP_COUNT = 4;
static constexpr size_t RESERVED_STRIDE = 0x28;
static constexpr int32_t TYPE_BYTE = 2;
static constexpr int32_t TYPE_INT = 4;
static constexpr int32_t TYPE_FLOAT = 8;
static constexpr int32_t TYPE_SHORT = 9;
static constexpr int32_t SHORT_MAX = 32767;
static constexpr uint32_t TYPE_WIDE_SET = 0xE3;
static constexpr size_t DEF_STRUCT_COUNT = 24;
static constexpr size_t DEF_STRUCTS = 32;
static constexpr size_t STRUCT_PROP_COUNT = 0;
static constexpr size_t STRUCT_PROPS = 8;
static constexpr size_t STRUCT_STRIDE = 24;
static constexpr size_t PROP_STRIDE = 20;
static constexpr uint32_t SL_ID_MAX = 0x100000;
static constexpr int32_t STRUCTS_MAX = 256;
static constexpr int32_t PROPS_MAX = 4096;
static constexpr int32_t SQUAD_COUNT = 10;
static constexpr int32_t LOADOUT_COUNT = 6;
static constexpr int32_t SQUAD_MAX_XP = 1230080;
static constexpr int32_t UNLOCK_POINTS = 5000;
static constexpr int32_t PURCHASE_FIRST_ROW = 112;
static constexpr int32_t PURCHASE_LAST_ROW = 152;
static constexpr int32_t PURCHASE_ROW_STEP = 4;
static constexpr int32_t CHALLENGE_TIERS = 8;
static constexpr int32_t CHALLENGE_TIER_COLUMN = 9;
static constexpr uint32_t PLAYER = 0;
static constexpr int32_t CLAN_CHALLENGE_STATE = 2;
static constexpr int32_t CLAN_CHALLENGE_PROGRESS = 30000;
static constexpr uint32_t CLAN_FRAMES = 256;
static constexpr uint32_t STATS_FRAMES = 15;
static constexpr int32_t PRESTIGE_MAX = 11;
static constexpr int32_t LEVEL_MAX = 60;
static constexpr int32_t PRESTIGE_DAY = 86400;
static constexpr int32_t RANK_ID_COLUMN = 0;
static constexpr int32_t RANK_MIN_XP_COLUMN = 2;
static constexpr int32_t RANK_MAX_XP_COLUMN = 7;
static constexpr int32_t TYPE_INT32 = 0;
static constexpr char PRESTIGE_FIELD[] = "prestigeLevel";
static constexpr char PRESTIGE_REQUEST[] = "codx_stats_set_prestige";
static constexpr char LEVEL_REQUEST[] = "codx_stats_set_level";
static constexpr char PRESTIGE_NOW[] = "codx_stats_prestige_now";
static constexpr char LEVEL_NOW[] = "codx_stats_level_now";
static constexpr char EXTRA_CLASSES_FIELD[] = "extraCustomClassesPrestige";
static constexpr char CHALLENGE_PREFIX[] = "ch_";
static constexpr int32_t ITEM_NAME_COLUMN = 0;
static constexpr int32_t ITEM_TYPE_COLUMN = 1;
static constexpr int32_t UNLOCK_CHALLENGE_COLUMN = 7;
static constexpr size_t CHALLENGE_NAME_MAX = 64;
static constexpr int32_t SQUAD_ITEM_COLUMN = 0;
static constexpr int32_t SQUAD_PURCHASE_COLUMN = 3;
static constexpr int32_t STATS_CLASS_COLUMN = 2;
static constexpr int32_t STATS_WEAPON_COLUMN = 4;
static constexpr int32_t CAMO_KEY_COLUMN = 0;
static constexpr int32_t CAMO_CHALLENGE_COLUMN = 1;
static constexpr int32_t CAMO_STATE_COLUMN = 2;
static constexpr int32_t PURCHASED_STATE = 2;
static constexpr int32_t LOADOUTS_MAX = 32;
static constexpr int32_t WEAPONS_MAX = 256;
static constexpr int32_t POINTS_MAX = 100000;
static constexpr int32_t SLOT_IN_USE = 2;
static constexpr char EARNED_FILE[] = "earned";
static constexpr char EARNED_LABEL[] = "earned_stats";
static constexpr char EARNED_REQUEST[] = "codx_stats_reset_earned";
static constexpr char EARNED_NOW[] = "codx_stats_earned";
static constexpr uint32_t EARNED_VERSION = 2;
static constexpr char ALIEN_STATS[] = "alienPlayerStats";
static constexpr char TOKENS_FIELD[] = "extinction_tokens";
static constexpr char PURCHASE_FLAGS_FIELD[] = "extinction_purchase_flags";
static constexpr char ENABLED_FLAGS_FIELD[] = "upgrades_enabled_flags";
static constexpr char ALIEN_PRESTIGE_REQUEST[] = "codx_stats_set_alien_prestige";
static constexpr char ALIEN_LEVEL_REQUEST[] = "codx_stats_set_alien_level";
static constexpr char TEETH_REQUEST[] = "codx_stats_set_teeth";
static constexpr char ALIEN_RESET_REQUEST[] = "codx_stats_reset_alien";
static constexpr char ALIEN_PRESTIGE_NOW[] = "codx_stats_alien_prestige_now";
static constexpr char ALIEN_LEVEL_NOW[] = "codx_stats_alien_level_now";
static constexpr char TEETH_NOW[] = "codx_stats_teeth_now";
static constexpr char ALIEN_PRESTIGE_MAX[] = "codx_stats_alien_prestige_max";
static constexpr char ALIEN_LEVEL_MAX[] = "codx_stats_alien_level_max";
static constexpr char ALIEN_EARNED_NOW[] = "codx_stats_alien_earned";
static constexpr char ALIEN_MAX_RANK_KEY[] = "maxrank";
static constexpr char ALIEN_MAX_PRESTIGE_KEY[] = "maxprestige";
static constexpr int32_t ALIEN_KEY_VALUE_COLUMN = 1;
static constexpr int32_t ALIEN_PRESTIGE_FALLBACK = 25;
static constexpr int32_t ALIEN_PRESTIGE_EXTRA = 1;
static constexpr int32_t ALIEN_ICON_KEY_COLUMN = 0;
static constexpr size_t NUMBER_TEXT = 16;
static constexpr int32_t ALIEN_UNLOCK_RANK_COLUMN = 2;
static constexpr int32_t ALIEN_TREE_ROWS = 512;
static constexpr int32_t TEETH_MAX = 100000;
static constexpr int32_t VALUE_MAX = 0x7FFFFFFF;
static constexpr size_t TABLE_COLUMNS = 8;
static constexpr size_t TABLE_ROWS = 12;
static constexpr size_t TABLE_CELLS = 16;
static constexpr size_t CELL_STRIDE = 16;
static constexpr size_t CELL_HASH = 8;

struct field_value_t
{
    const char* field;
    int32_t     value;
};

static const field_value_t RESERVED_FIELDS[] = {
    { "prestigeLevel", 10 },
    { "extinction_tokens", 5000 },
    { "extinction_purchase_flags", -1 },
    { "extinction_crafted_flags", -1 },
    { "upgrades_enabled_flags", -1 },
    { "relics_enabled_flags", -1 },
    { "eggstra_state_flags", -1 },
    { "eggstra_award_flags", -1 },
};

static const field_value_t ALIEN_FIELDS[] = {
    { "prestige", 25 },
    { "experience", 1845000 },
    { "rank", 31 },
    { "revives", 100 },
    { "kills", 10000 },
    { "escaped", 10 },
    { "headShots", 5 },
};

static const field_value_t PAST_TITLE_FIELDS[] = {
    { "playedmw3", 1 },
    { "playedblackops2", 1 },
    { "mw3prestige", 20 },
    { "blackops2prestige", 11 },
};

static const char* const CLAN_CHALLENGES[] = { "ch_cam_clan_01", "ch_cam_clan_02", "ch_ret_clan" };
static const char* const SQUAD_TABLES[] = { "mp/squadunlocktable.csv", "mp/squadUnlockTable.csv" };
static const char* const CHALLENGE_TABLES[] = { "mp/allChallengesTable.csv", "mp/allchallengestable.csv" };
static const char* const UNLOCK_TABLES[] = { "mp/unlocktable.csv", "mp/unlockTable.csv" };
static const char* const RANK_TABLES[] = { "mp/rankTable.csv", "mp/ranktable.csv" };
static const char* const STATS_TABLES[] = { "mp/statsTable.csv", "mp/statstable.csv" };
static const char* const CAMO_TABLES[] = { "mp/camo_reticle_unlockTable.csv" };
static const char* const ALIEN_RANK_TABLES[] = { "mp/alien/rankTable.csv", "mp/alien/ranktable.csv" };
static const char* const ALIEN_ICON_TABLES[] = { "mp/alien/rankIconTable.csv", "mp/alien/rankicontable.csv" };
static const char* const ALIEN_TREES[] = { "mp/alien/perks_tree.csv", "mp/alien/dpad_tree.csv" };

struct item_kind_t
{
    const char*  type;
    iw6_unlock_t toggle;
};

static const item_kind_t ITEM_KINDS[] = {
    { "weapon", IW6_UNLOCK_WEAPONS_MP },
    { "weaponAttachment", IW6_UNLOCK_ATTACHMENTS_MP },
    { "weaponBuff", IW6_UNLOCK_ATTACHMENTS_MP },
    { "weaponCamo", IW6_UNLOCK_CAMOS_MP },
    { "weaponReticle", IW6_UNLOCK_RETICLES_MP },
    { "killstreak", IW6_UNLOCK_KILLSTREAKS_MP },
    { "perk", IW6_UNLOCK_PERKS_MP },
};

struct currency_t
{
    const char* field;
    const char* request;
    const char* now;
    int32_t     max;
    int32_t     shown;
};

static currency_t CURRENCIES[] = {
    { "unlockPoints", "codx_stats_set_points", "codx_stats_points_now", POINTS_MAX, -1 },
};

static uintptr_t g_base = 0;
static volatile bool g_requested = false;
static uint32_t g_written = 0;
static uint32_t g_refused = 0;
static uint32_t g_clan_frames = 0;
static bool g_clan_reported = false;
static uint32_t g_stats_frames = 0;
static int32_t g_prestige_shown = -1;
static int32_t g_level_shown = -1;
static uint8_t* g_squad_synced = nullptr;
static uint8_t g_force_kind[DEF_SIZE] = {};
static int32_t g_force_value[DEF_SIZE] = {};
static uint8_t g_force_bits[DEF_SIZE] = {};
static const uint8_t* volatile g_force_body = nullptr;
static bool g_force_built = false;
static uint32_t g_force_frames = 0;
static constexpr int32_t FORCE_TABLES = 5;
static void* g_force_tables[FORCE_TABLES] = {};
static void* DDL_GetInt_s = nullptr;
static void* DDL_GetBool_s = nullptr;
static void* DDL_GetShort_s = nullptr;

struct earned_member_t
{
    int32_t in_use;
    int32_t default_set;
    int32_t xp;
    int32_t xp_set;
    int32_t prestiged_on;
};

struct earned_alien_t
{
    int32_t marked;
    int32_t prestige;
    int32_t xp;
    int32_t xp_set;
    int32_t tokens;
    int32_t tokens_set;
};

struct earned_t
{
    uint32_t        version;
    int32_t         squad;
    int32_t         prestige;
    int32_t         active;
    earned_member_t members[SQUAD_COUNT];
    int32_t         points;
    int32_t         points_earned;
    int32_t         points_set;
    earned_alien_t  alien;
};

struct tree_patch_t
{
    void*       table;
    const char* text[ALIEN_TREE_ROWS];
    int32_t     hash[ALIEN_TREE_ROWS];
    bool        patched[ALIEN_TREE_ROWS];
};

static earned_t g_earned = {};
static bool g_earned_loaded = false;
static int32_t g_earned_shown = -1;
static uint8_t g_earned_sealed[sizeof(earned_t) + SEAL_OVERHEAD] = {};
static int32_t g_alien_prestige_shown = -1;
static int32_t g_alien_level_shown = -1;
static int32_t g_teeth_shown = -1;
static int32_t g_alien_prestige_max_shown = -1;
static int32_t g_alien_level_max_shown = -1;
static int32_t g_alien_earned_shown = -1;
static int32_t g_upgrades_was_on = -1;
static tree_patch_t g_trees[sizeof(ALIEN_TREES) / sizeof(ALIEN_TREES[0])] = {};
static void* LiveStorage_GetReservedByName_s = nullptr;

static bool field_group(const char* name, uint32_t* group);
static int32_t LiveStorage_GetReservedByName_d(uint8_t* body, const char* name, uint32_t group);

static uint64_t DDL_GetInt_d(const uint8_t* state, const uint8_t* const* buffer);
static uint8_t DDL_GetBool_d(const uint8_t* state, const uint8_t* const* buffer);
static int32_t DDL_GetShort_d(const uint8_t* state, const uint8_t* const* buffer);

template <typename T>
static T game(uintptr_t address)
{
    return (T)(g_base + address);
}

static uint8_t* active_body()
{
    uint8_t* const block = iw6_profile_body(PLAYER);

    if (!block)
        return nullptr;

    const uint32_t slot = game<uint32_t (*)(uint32_t)>(iw6_addr::profile::LiveStorage_GetActiveSlot)(PLAYER);

    return slot < 3 && block[IW6_PROFILE_SLOT_STRIDE * slot + IW6_PROFILE_BODY] ? block + IW6_PROFILE_SLOT_STRIDE * slot + sizeof(uint32_t) : nullptr;
}

static void* playerdata_def()
{
    return game<get_def_t>(iw6_addr::profile::DDL_GetDef)(PLAYERDATA_DEF, DEF_SIZE);
}

static uint32_t sl_int(int32_t value)
{
    return game<sl_int_t>(iw6_addr::profile::SL_GetStringForInt)(value);
}

static uint32_t sl_id(const char* name)
{
    return game<sl_get_string_t>(iw6_addr::content::SL_GetString)(name, 0);
}

static uint32_t field_id(const char* name)
{
    const uint8_t* const def = (const uint8_t*)playerdata_def();

    if (def)
    {
        const sl_text_t text = game<sl_text_t>(iw6_addr::profile::SL_ConvertToString);
        const int32_t structs_count = *(const int32_t*)(def + DEF_STRUCT_COUNT);
        const uint8_t* const structs = *(const uint8_t* const*)(def + DEF_STRUCTS);

        for (int32_t s = 0; structs && s < structs_count && structs_count <= STRUCTS_MAX; ++s)
        {
            const uint8_t* const entry = structs + (size_t)s * STRUCT_STRIDE;
            const int32_t props = *(const int32_t*)(entry + STRUCT_PROP_COUNT);
            const uint8_t* const list = *(const uint8_t* const*)(entry + STRUCT_PROPS);

            for (int32_t i = 0; list && i < props && props <= PROPS_MAX; ++i)
            {
                const uint32_t id = *(const uint32_t*)(list + (size_t)i * PROP_STRIDE);

                if (!id || id >= SL_ID_MAX)
                    continue;

                const char* const known = text(id);

                if (known && str_equals_nocase(known, name))
                    return id;
            }
        }
    }

    return sl_id(name);
}

static bool set_path(uint8_t* body, const uint32_t* path, int32_t count, int32_t value, uint32_t group)
{
    for (int32_t i = 0; i < count; ++i)
    {
        if (!path[i])
        {
            ++g_refused;
            return false;
        }
    }

    void* const def = playerdata_def();

    if (!def)
        return false;

    uint64_t state[8] = {};
    int32_t resolved = 0;

    game<init_state_t>(iw6_addr::profile::LiveStorage_InitPlayerDataState)(def, state, group);

    if (!game<move_to_path_t>(iw6_addr::profile::DDL_MoveToPath)(state, path, count, &resolved) || resolved != count)
    {
        ++g_refused;
        return false;
    }

    ddl_buffer_t buffer = { body, (int32_t)DEF_SIZE, 0 };
    const int32_t type = *(const int32_t*)(((void* const*)state)[1]);
    int32_t result = 2;

    if (type == TYPE_BYTE)
        result = game<set_bool_t>(iw6_addr::profile::DDL_SetBool)(state, &buffer, 0, (char)(value != 0));
    else if (type == TYPE_INT)
        result = game<set_int_t>(iw6_addr::profile::DDL_SetInt)(state, &buffer, 0, value);
    else if (type == TYPE_FLOAT)
        result = game<set_float_t>(iw6_addr::profile::DDL_SetFloat)(state, &buffer, 0, (float)value);
    else if (type == TYPE_SHORT)
        result = game<set_uint_t>(iw6_addr::profile::DDL_SetUInt)(state, &buffer, 0, (uint32_t)value);
    else if (type >= 0 && type <= 7 && ((TYPE_WIDE_SET >> type) & 1))
        result = game<set_uint_t>(iw6_addr::profile::DDL_SetWide)(state, &buffer, 0, (uint32_t)value);

    if (result >= 2)
    {
        ++g_refused;
        return false;
    }

    ++g_written;
    return true;
}

static bool get_path(uint8_t* body, const uint32_t* path, int32_t count, uint32_t group, int32_t* value)
{
    for (int32_t i = 0; i < count; ++i)
        if (!path[i])
            return false;

    void* const def = playerdata_def();

    if (!def)
        return false;

    uint64_t state[8] = {};
    int32_t resolved = 0;

    game<init_state_t>(iw6_addr::profile::LiveStorage_InitPlayerDataState)(def, state, group);

    if (!game<move_to_path_t>(iw6_addr::profile::DDL_MoveToPath)(state, path, count, &resolved) || resolved != count)
        return false;

    const int32_t type = *(const int32_t*)(((void* const*)state)[1]);
    const int32_t offset = (int32_t)(state[2] & 0xFFFFFFFF);

    if (type == TYPE_BYTE)
    {
        if (offset < 0 || (offset >> 3) >= (int32_t)DEF_SIZE)
            return false;

        *value = (body[offset >> 3] >> (offset & 7)) & 1;
        return true;
    }

    if (offset < 0 || offset + 4 > (int32_t)DEF_SIZE)
        return false;

    const uint8_t* const at = body + offset;

    if (type == TYPE_INT32)
        *value = (int32_t)((uint32_t)at[0] | ((uint32_t)at[1] << 8) | ((uint32_t)at[2] << 16) | ((uint32_t)at[3] << 24));
    else if (type == TYPE_SHORT)
        *value = (int16_t)(at[0] | (at[1] << 8));
    else if (type >= 0 && type <= 7 && ((TYPE_WIDE_SET >> type) & 1))
        *value = at[0];
    else
        return false;

    return true;
}

static int32_t reserved_group(const char* name)
{
    const uint32_t* const counts = game<const uint32_t*>(iw6_addr::profile::reservedCounts);
    const uint8_t* const* const tables = game<const uint8_t* const*>(iw6_addr::profile::reservedTables);
    const stricmp_t compare = game<stricmp_t>(iw6_addr::profile::I_stricmp);

    for (int32_t group = 0; group < GROUP_COUNT; ++group)
    {
        const uint8_t* entry = tables[group];

        for (uint32_t i = 0; entry && i < counts[group]; ++i, entry += RESERVED_STRIDE)
            if (!compare(name, (const char*)entry))
                return group;
    }

    return -1;
}

static int set_reserved(uint8_t* body)
{
    int set = 0;

    for (const field_value_t& field : RESERVED_FIELDS)
    {
        const int32_t group = reserved_group(field.field);

        if (group < 0)
            continue;

        game<set_reserved_t>(iw6_addr::profile::LiveStorage_SetReservedByName)(body, field.field, (uint32_t)field.value, 0, group, 0);

        if (game<get_reserved_t>(iw6_addr::profile::LiveStorage_GetReservedByName)(body, field.field, (uint32_t)group) == field.value)
            ++set;
    }

    return set;
}

static void* string_table(const char* const* names, size_t count)
{
    for (size_t i = 0; i < count; ++i)
    {
        void* table = nullptr;

        game<table_asset_t>(iw6_addr::profile::StringTable_GetAsset)(names[i], &table);

        if (table)
            return table;
    }

    return nullptr;
}

static const char* cell(void* table, int32_t row, int32_t column)
{
    return table ? game<table_cell_t>(iw6_addr::content::StringTable_GetColumnValueForRow)(table, row, column) : nullptr;
}

static int32_t rows(void* table)
{
    return table ? game<table_rows_t>(iw6_addr::profile::StringTable_GetRowCount)(table) : 0;
}

static void unlock_squad(uint8_t* body, void* squad_table)
{
    for (int32_t member = 0; member < SQUAD_COUNT; ++member)
    {
        uint32_t path[5] = { field_id("squadMembers"), sl_int(member), 0, 0, 0 };

        path[2] = field_id("inUse");
        set_path(body, path, 3, 1, GROUP_RANKED);
        path[2] = field_id("defaultSet");
        set_path(body, path, 3, 1, GROUP_RANKED);
        path[2] = field_id("squadMemXP");
        set_path(body, path, 3, SQUAD_MAX_XP, GROUP_RANKED);

        path[2] = field_id("loadouts");
        path[4] = field_id("inUse");

        for (int32_t loadout = 0; loadout < LOADOUT_COUNT; ++loadout)
        {
            path[3] = sl_int(loadout);
            set_path(body, path, 5, 1, GROUP_RANKED);
        }

        if (!squad_table)
            continue;

        path[2] = field_id("challengeState");

        for (int32_t row = 0, total = rows(squad_table); row < total; ++row)
        {
            const char* const item = cell(squad_table, row, 3);

            if (!item || !item[0])
                continue;

            path[3] = sl_id(item);
            set_path(body, path, 4, 2, GROUP_RANKED);
        }
    }
}

static void unlock_purchases(uint8_t* body, void* unlock_table)
{
    if (!unlock_table)
        return;

    const int32_t total = rows(unlock_table);

    for (int32_t row = PURCHASE_FIRST_ROW; row < PURCHASE_LAST_ROW && row < total; row += PURCHASE_ROW_STEP)
    {
        const char* const purchase = cell(unlock_table, row, 3);

        if (!purchase || !purchase[0])
            continue;

        uint32_t path[2] = { field_id("challengeState"), sl_id(purchase) };

        set_path(body, path, 2, 2, GROUP_RANKED);
        path[0] = field_id("challengeProgress");
        set_path(body, path, 2, 1, GROUP_RANKED);
    }
}

static void unlock_challenges(uint8_t* body, void* table)
{
    if (!table)
        return;

    const uint32_t state = field_id("challengeState");
    const uint32_t progress = field_id("challengeProgress");

    for (int32_t row = 0, total = rows(table); row < total; ++row)
    {
        const char* const challenge = cell(table, row, 0);

        if (!challenge || !challenge[0])
            continue;

        int32_t best_state = 0;
        int32_t best_progress = 0;

        for (int32_t tier = 0; tier < CHALLENGE_TIERS; ++tier)
        {
            const char* const target = cell(table, row, CHALLENGE_TIER_COLUMN + tier * 2);
            const int32_t amount = target ? atoi(target) : 0;

            if (!amount)
                break;

            best_state = tier + 2;
            best_progress = amount;
        }

        uint32_t path[2] = { state, sl_id(challenge) };

        set_path(body, path, 2, best_state, GROUP_RANKED);
        path[0] = progress;
        set_path(body, path, 2, best_progress, GROUP_RANKED);
    }
}

static int32_t alien_prestige_max();

static void unlock_coop_and_past_titles(uint8_t* body)
{
    uint32_t path[2] = { field_id("alienPlayerStats"), 0 };

    for (const field_value_t& field : ALIEN_FIELDS)
    {
        path[1] = field_id(field.field);
        set_path(body, path, 2, !strcmp(field.field, "prestige") ? alien_prestige_max() : field.value, GROUP_COOP);
    }

    path[0] = field_id("pastTitleData");

    for (const field_value_t& field : PAST_TITLE_FIELDS)
    {
        path[1] = field_id(field.field);
        set_path(body, path, 2, field.value, GROUP_COMMON);
    }
}

static void unlock_all()
{
    uint8_t* const body = active_body();

    if (!body)
    {
        console_error("unlockstats", "no profile is loaded yet, try again at the main menu");
        return;
    }

    iw6_profile_backup();
    g_written = 0;
    g_refused = 0;

    const int reserved = set_reserved(body);

    unlock_squad(body, string_table(SQUAD_TABLES, sizeof(SQUAD_TABLES) / sizeof(SQUAD_TABLES[0])));
    unlock_purchases(body, string_table(UNLOCK_TABLES, sizeof(UNLOCK_TABLES) / sizeof(UNLOCK_TABLES[0])));
    unlock_challenges(body, string_table(CHALLENGE_TABLES, sizeof(CHALLENGE_TABLES) / sizeof(CHALLENGE_TABLES[0])));
    unlock_coop_and_past_titles(body);

    uint32_t points[1] = { field_id("unlockPoints") };

    set_path(body, points, 1, UNLOCK_POINTS, GROUP_RANKED);

    console_reply("unlockstats", "%d reserved field(s) and %u player data value(s) written, %u refused; squad members, loadouts, challenges, Extinction and past titles are unlocked", reserved, g_written, g_refused);
    iw6_profile_save(PLAYER);
}

static void unlockstats_command(const console_args_t&)
{
    g_requested = true;
    console_reply("unlockstats", "unlocking everything on the next game frame");
}

void iw6_playerdata_install()
{
    g_base = (uintptr_t)get_base_address();
    console_command("unlockstats", unlockstats_command);

    const bool int_hooked = HOOK(DDL_GetInt, g_base + iw6_addr::profile::DDL_GetInt);
    const bool bool_hooked = HOOK(DDL_GetBool, g_base + iw6_addr::profile::DDL_GetBool);
    const bool short_hooked = HOOK(DDL_GetShort, g_base + iw6_addr::profile::DDL_GetShort);
    const bool reserved_hooked = HOOK(LiveStorage_GetReservedByName, g_base + iw6_addr::profile::LiveStorage_GetReservedByName);

    printf("[playerdata] player data readers %s, unlock toggles can show items as bought\n", int_hooked && bool_hooked && short_hooked ? "hooked" : "NOT hooked");
    printf("[playerdata] reserved field reader %s, Unlock Upgrades can show Extinction upgrades as bought\n", reserved_hooked ? "hooked" : "NOT hooked");
}

static void past_titles(uint8_t* body)
{
    uint32_t path[2] = { field_id("pastTitleData"), 0 };

    for (const field_value_t& field : PAST_TITLE_FIELDS)
    {
        path[1] = field_id(field.field);
        set_path(body, path, 2, field.value, GROUP_COMMON);
    }
}

static int32_t rank_cell(void* table, int32_t rank, int32_t column)
{
    if (!table || rank < 0)
        return -1;

    for (int32_t row = 0, total = rows(table); row < total; ++row)
    {
        const char* const id = cell(table, row, RANK_ID_COLUMN);
        const char* const text = cell(table, row, column);

        if (id && id[0] >= '0' && id[0] <= '9' && atoi(id) == rank && text && text[0] >= '0' && text[0] <= '9')
            return atoi(text);
    }

    return -1;
}

static int32_t rank_min_xp(void* table, int32_t level)
{
    return rank_cell(table, level - 1, RANK_MIN_XP_COLUMN);
}

static int32_t rank_max_xp(void* table)
{
    const int32_t xp = rank_cell(table, LEVEL_MAX - 1, RANK_MAX_XP_COLUMN);

    return xp > 0 ? xp : SQUAD_MAX_XP;
}

static int32_t rank_for_xp(void* table, int32_t xp)
{
    int32_t level = 1;

    for (int32_t next = 2; next <= LEVEL_MAX; ++next)
    {
        const int32_t needed = rank_min_xp(table, next);

        if (needed < 0 || xp < needed)
            break;

        level = next;
    }

    return level;
}

static int32_t active_member(uint8_t* body)
{
    const uint32_t path[1] = { field_id("activeSquadMember") };
    int32_t member = 0;

    return get_path(body, path, 1, GROUP_RANKED, &member) && member >= 0 && member < SQUAD_COUNT ? member : 0;
}

static int32_t member_xp(uint8_t* body, int32_t member)
{
    const uint32_t path[3] = { field_id("squadMembers"), sl_int(member), field_id("squadMemXP") };
    int32_t xp = 0;

    return get_path(body, path, 3, GROUP_RANKED, &xp) ? xp : 0;
}

static void set_member(uint8_t* body, int32_t member, const char* field, int32_t value)
{
    const uint32_t path[3] = { field_id("squadMembers"), sl_int(member), field_id(field) };

    set_path(body, path, 3, value, GROUP_RANKED);
}

static int32_t prestiged_on(uint8_t* body, int32_t member)
{
    const uint32_t path[2] = { field_id("characterXP"), sl_int(member) };
    int32_t value = 0;

    return get_path(body, path, 2, GROUP_RANKED, &value) ? value : 0;
}

static void set_prestiged_on(uint8_t* body, int32_t member, int32_t value)
{
    const uint32_t path[2] = { field_id("characterXP"), sl_int(member) };

    set_path(body, path, 2, value, GROUP_RANKED);
}

static void order_prestige_dates(uint8_t* body, int32_t count, bool force)
{
    bool ordered = !force;

    for (int32_t member = 0, last = 0; ordered && member < count; ++member)
    {
        const int32_t date = prestiged_on(body, member);

        ordered = date > last;
        last = date;
    }

    if (ordered)
        return;

    SceKernelTimeval now = {};

    sceKernelGettimeofday(&now);

    for (int32_t member = 0; member < count; ++member)
        set_prestiged_on(body, member, (int32_t)now.tv_sec - (count - member) * PRESTIGE_DAY);
}

static int32_t prestiged_count(int32_t prestige)
{
    return prestige < 0 ? 0 : (prestige < SQUAD_COUNT ? prestige : SQUAD_COUNT);
}

static int32_t playing_member(int32_t prestige)
{
    const int32_t count = prestiged_count(prestige);

    return count < SQUAD_COUNT ? count : SQUAD_COUNT - 1;
}

static void open_prestiged(uint8_t* body, void* ranks, int32_t prestige, bool force_dates)
{
    const int32_t max_xp = rank_max_xp(ranks);
    const int32_t count = prestiged_count(prestige);

    for (int32_t member = 0; member <= playing_member(prestige); ++member)
    {
        set_member(body, member, "inUse", 1);
        set_member(body, member, "defaultSet", 1);

        if (member < count)
            set_member(body, member, "squadMemXP", max_xp);
    }

    order_prestige_dates(body, count, force_dates);

    const uint32_t path[1] = { field_id("prestige") };

    set_path(body, path, 1, prestige, GROUP_RANKED);
}

static void sync_squad(uint8_t* body, void* ranks, int32_t group)
{
    if (g_squad_synced == body || group < 0 || !ranks)
        return;

    g_squad_synced = body;

    const int32_t prestige = game<get_reserved_t>(iw6_addr::profile::LiveStorage_GetReservedByName)(body, PRESTIGE_FIELD, (uint32_t)group);

    if (prestige <= 0 || prestige > PRESTIGE_MAX)
        return;

    open_prestiged(body, ranks, prestige, false);
    iw6_profile_save(PLAYER);
    printf("[playerdata] prestige %d on the profile: squad members 1-%d prestiged at max xp, %d squad member(s) open\n", prestige, prestiged_count(prestige),
           playing_member(prestige) + 1);
}

static void apply_prestige(uint8_t* body, void* ranks, int32_t prestige, int32_t group)
{
    const int32_t count = prestiged_count(prestige);
    const int32_t playing = playing_member(prestige);

    game<set_reserved_t>(iw6_addr::profile::LiveStorage_SetReservedByName)(body, PRESTIGE_FIELD, (uint32_t)prestige, 0, group, 0);

    for (int32_t member = count; member < SQUAD_COUNT; ++member)
    {
        if (member > playing)
            set_member(body, member, "inUse", 0);

        set_member(body, member, "squadMemXP", 0);
        set_prestiged_on(body, member, 0);
    }

    open_prestiged(body, ranks, prestige, true);

    const uint32_t active[1] = { field_id("activeSquadMember") };

    set_path(body, active, 1, playing, GROUP_RANKED);
    printf("[playerdata] prestige set to %d from the STATS menu: squad members 1-%d prestiged at max xp, member %d is active\n", prestige, count, playing + 1);
}

static int32_t take_request(const char* name)
{
    const uintptr_t dvar = iw6_dvar_find(name);
    char value[16];

    if (!dvar || !iw6_dvar_text(dvar, IW6_DVAR_CURRENT, value, sizeof(value)) || value[0] < '0' || value[0] > '9')
        return -1;

    char command[96];

    snprintf(command, sizeof(command), "set %s -1\n", name);
    game<cbuf_add_text_t>(iw6_addr::console::Cbuf_AddText)(0, command);
    return atoi(value);
}

static void show_value(const char* name, int32_t value, int32_t* shown)
{
    if (*shown == value)
        return;

    char command[96];

    *shown = value;
    snprintf(command, sizeof(command), "set %s %d\n", name, value);
    game<cbuf_add_text_t>(iw6_addr::console::Cbuf_AddText)(0, command);
}

static int32_t member_value(uint8_t* body, int32_t member, const char* field)
{
    const uint32_t path[3] = { field_id("squadMembers"), sl_int(member), field_id(field) };
    int32_t value = 0;

    return get_path(body, path, 3, GROUP_RANKED, &value) ? value : 0;
}

static int32_t clamp_value(int64_t value, int32_t high)
{
    return value < 0 ? 0 : (value > high ? high : (int32_t)value);
}

static bool earned_mp_marked()
{
    return g_earned.squad || g_earned.points;
}

static bool earned_marked()
{
    return earned_mp_marked() || g_earned.alien.marked;
}

static bool earned_path(char* out, size_t size)
{
    return iw6_user_file(EARNED_FILE, out, size);
}

static bool earned_load()
{
    if (g_earned_loaded)
        return true;

    if (!iw6_user_ready())
        return false;

    g_earned_loaded = true;
    memset(&g_earned, 0, sizeof(g_earned));

    char path[SANDBOX_PATH_SIZE];
    size_t sealed_size = 0;
    size_t size = 0;
    earned_t loaded = {};

    if (!earned_path(path, sizeof(path)) || !file_exists(path) || !file_read(path, g_earned_sealed, sizeof(g_earned_sealed), &sealed_size) || !sealed_size)
        return true;

    if (!seal_open(EARNED_LABEL, iw6_user_id(), g_earned_sealed, sealed_size, (uint8_t*)&loaded, sizeof(loaded), &size) || size != sizeof(loaded) ||
        loaded.version != EARNED_VERSION)
    {
        printf("[playerdata] %s is not a valid sealed file, the earned stats are not restored from it\n", path);
        return true;
    }

    g_earned = loaded;
    printf("[playerdata] earned stats are kept in %s\n", path);
    return true;
}

static void earned_save()
{
    char path[SANDBOX_PATH_SIZE];

    if (!earned_path(path, sizeof(path)))
        return;

    if (!earned_marked())
    {
        if (file_exists(path))
            file_remove(path);
        return;
    }

    g_earned.version = EARNED_VERSION;

    const size_t sealed = seal_pack(EARNED_LABEL, iw6_user_id(), &g_earned, sizeof(g_earned), g_earned_sealed, sizeof(g_earned_sealed));

    if (!sealed || !file_write_atomic(path, g_earned_sealed, sealed))
        printf("[playerdata] could not save the earned stats to %s\n", path);
}

static void earned_mark_squad(uint8_t* body, int32_t group)
{
    if (g_earned.squad || group < 0)
        return;

    g_earned.squad = 1;
    g_earned.prestige = game<get_reserved_t>(iw6_addr::profile::LiveStorage_GetReservedByName)(body, PRESTIGE_FIELD, (uint32_t)group);
    g_earned.active = active_member(body);

    for (int32_t member = 0; member < SQUAD_COUNT; ++member)
    {
        earned_member_t& saved = g_earned.members[member];

        saved.in_use = member_value(body, member, "inUse");
        saved.default_set = member_value(body, member, "defaultSet");
        saved.xp = member_xp(body, member);
        saved.xp_set = saved.xp;
        saved.prestiged_on = prestiged_on(body, member);
    }

    printf("[playerdata] earned prestige %d and squad xp saved before the first STATS change\n", g_earned.prestige);
}

static void earned_squad_written(uint8_t* body)
{
    for (int32_t member = 0; member < SQUAD_COUNT; ++member)
        g_earned.members[member].xp_set = member_xp(body, member);
}

static void earned_mark_points(int32_t before)
{
    if (g_earned.points)
        return;

    g_earned.points = 1;
    g_earned.points_earned = before;
    printf("[playerdata] earned squad points %d saved before the first STATS change\n", before);
}

static void earned_reset(uint8_t* body, void* ranks, int32_t group)
{
    if (!earned_mp_marked())
    {
        printf("[playerdata] reset to earned stats: nothing was changed from the STATS menu\n");
        return;
    }

    if (g_earned.squad && group >= 0)
    {
        const int32_t max_xp = rank_max_xp(ranks);

        game<set_reserved_t>(iw6_addr::profile::LiveStorage_SetReservedByName)(body, PRESTIGE_FIELD, (uint32_t)g_earned.prestige, 0, group, 0);

        for (int32_t member = 0; member < SQUAD_COUNT; ++member)
        {
            const earned_member_t& saved = g_earned.members[member];
            const int32_t xp = clamp_value((int64_t)saved.xp + member_xp(body, member) - saved.xp_set, max_xp);

            set_member(body, member, "inUse", saved.in_use);
            set_member(body, member, "defaultSet", saved.default_set);
            set_member(body, member, "squadMemXP", xp);
            set_prestiged_on(body, member, saved.prestiged_on);
        }

        const uint32_t active[1] = { field_id("activeSquadMember") };

        set_path(body, active, 1, g_earned.active, GROUP_RANKED);
        printf("[playerdata] reset to earned stats: prestige %d, squad member %d active, xp gained since kept\n", g_earned.prestige, g_earned.active + 1);
    }

    if (g_earned.points)
    {
        const uint32_t path[1] = { field_id(CURRENCIES[0].field) };
        uint32_t points_group = GROUP_RANKED;
        int32_t now = 0;

        if (field_group(CURRENCIES[0].field, &points_group) && get_path(body, path, 1, points_group, &now))
        {
            const int32_t points = clamp_value((int64_t)g_earned.points_earned + now - g_earned.points_set, POINTS_MAX);

            set_path(body, path, 1, points, points_group);
            printf("[playerdata] reset to earned stats: %d squad points\n", points);
        }
    }

    const earned_alien_t alien = g_earned.alien;

    memset(&g_earned, 0, sizeof(g_earned));
    g_earned.alien = alien;
    earned_save();
    iw6_profile_save(PLAYER);
}

static int32_t reserved_real(uint8_t* body, const char* name, int32_t group)
{
    const get_reserved_t read = LiveStorage_GetReservedByName_s ? (get_reserved_t)LiveStorage_GetReservedByName_s
                                                                  : game<get_reserved_t>(iw6_addr::profile::LiveStorage_GetReservedByName);

    return group < 0 ? 0 : read(body, name, (uint32_t)group);
}

static void set_reserved_value(uint8_t* body, const char* name, int32_t value, int32_t group)
{
    if (group >= 0)
        game<set_reserved_t>(iw6_addr::profile::LiveStorage_SetReservedByName)(body, name, (uint32_t)value, 0, group, 0);
}

static int32_t LiveStorage_GetReservedByName_d(uint8_t* body, const char* name, uint32_t group)
{
    const int32_t value = ((get_reserved_t)LiveStorage_GetReservedByName_s)(body, name, group);

    if (group == GROUP_COOP && name && !strcasecmp(name, PURCHASE_FLAGS_FIELD) && iw6_unlock_on(IW6_UNLOCK_UPGRADES_ALIEN))
        return -1;

    return value;
}

static int32_t alien_stat(uint8_t* body, const char* field)
{
    const uint32_t path[2] = { field_id(ALIEN_STATS), field_id(field) };
    int32_t value = 0;

    return get_path(body, path, 2, GROUP_COOP, &value) ? value : 0;
}

static void set_alien_stat(uint8_t* body, const char* field, int32_t value)
{
    const uint32_t path[2] = { field_id(ALIEN_STATS), field_id(field) };

    set_path(body, path, 2, value, GROUP_COOP);
}

static int32_t table_key_value(void* table, const char* key)
{
    for (int32_t row = 0, total = table ? rows(table) : 0; row < total; ++row)
    {
        const char* const name = cell(table, row, 0);
        const char* const text = cell(table, row, ALIEN_KEY_VALUE_COLUMN);

        if (name && !strcasecmp(name, key) && text && text[0] >= '0' && text[0] <= '9')
            return atoi(text);
    }

    return -1;
}

static int32_t alien_prestige_max()
{
    const int32_t value = table_key_value(string_table(ALIEN_ICON_TABLES, sizeof(ALIEN_ICON_TABLES) / sizeof(ALIEN_ICON_TABLES[0])), ALIEN_MAX_PRESTIGE_KEY);

    return value > 0 ? value : ALIEN_PRESTIGE_FALLBACK;
}

static int32_t alien_max_xp(void* ranks, int32_t rank_max)
{
    const int32_t xp = rank_cell(ranks, rank_max, RANK_MAX_XP_COLUMN);

    return xp > 0 ? xp : VALUE_MAX;
}

static int32_t alien_rank_for_xp(void* ranks, int32_t rank_max, int32_t xp)
{
    int32_t rank = 0;

    for (int32_t next = 1; next <= rank_max; ++next)
    {
        const int32_t needed = rank_cell(ranks, next, RANK_MIN_XP_COLUMN);

        if (needed < 0 || xp < needed)
            break;

        rank = next;
    }

    return rank;
}

static void alien_mark(uint8_t* body, int32_t token_group)
{
    earned_alien_t& alien = g_earned.alien;

    if (alien.marked)
        return;

    alien.marked = 1;
    alien.prestige = alien_stat(body, "prestige");
    alien.xp = alien_stat(body, "experience");
    alien.xp_set = alien.xp;
    alien.tokens = reserved_real(body, TOKENS_FIELD, token_group);
    alien.tokens_set = alien.tokens;
    printf("[playerdata] earned Extinction prestige %d, %d xp and %d teeth saved before the first STATS change\n", alien.prestige, alien.xp, alien.tokens);
}

static void alien_reset(uint8_t* body, void* ranks, int32_t rank_max, int32_t token_group)
{
    earned_alien_t& alien = g_earned.alien;

    if (!alien.marked)
    {
        printf("[playerdata] Extinction reset to earned stats: nothing was changed from the STATS menu\n");
        return;
    }

    const int32_t xp = clamp_value((int64_t)alien.xp + alien_stat(body, "experience") - alien.xp_set, ranks && rank_max >= 0 ? alien_max_xp(ranks, rank_max) : VALUE_MAX);
    const int32_t tokens = clamp_value((int64_t)alien.tokens + reserved_real(body, TOKENS_FIELD, token_group) - alien.tokens_set, VALUE_MAX);

    set_alien_stat(body, "prestige", alien.prestige);
    set_alien_stat(body, "experience", xp);

    if (ranks && rank_max >= 0)
        set_alien_stat(body, "rank", alien_rank_for_xp(ranks, rank_max, xp));

    set_reserved_value(body, TOKENS_FIELD, tokens, token_group);
    printf("[playerdata] Extinction reset to earned stats: prestige %d, %d xp, %d teeth, gains since kept\n", alien.prestige, xp, tokens);
    memset(&alien, 0, sizeof(alien));
}

static void upgrades_frame(uint8_t* body, bool* changed)
{
    if (!iw6_unlock_ready())
        return;

    const int32_t on = iw6_unlock_on(IW6_UNLOCK_UPGRADES_ALIEN) ? 1 : 0;
    const bool turned_off = g_upgrades_was_on == 1 && !on;

    g_upgrades_was_on = on;

    if (!turned_off)
        return;

    const int32_t purchase_group = reserved_group(PURCHASE_FLAGS_FIELD);
    const int32_t enabled_group = reserved_group(ENABLED_FLAGS_FIELD);
    const int32_t purchased = reserved_real(body, PURCHASE_FLAGS_FIELD, purchase_group);
    const int32_t enabled = reserved_real(body, ENABLED_FLAGS_FIELD, enabled_group);

    if (purchase_group < 0 || enabled_group < 0 || !(enabled & ~purchased))
        return;

    set_reserved_value(body, ENABLED_FLAGS_FIELD, enabled & purchased, enabled_group);
    *changed = true;
    printf("[playerdata] Unlock Upgrades is off: upgrades that were never bought are no longer equipped\n");
}

static int32_t zero_cell(void* table, const char** text)
{
    const uint8_t* const cells = *(const uint8_t* const*)((const uint8_t*)table + TABLE_CELLS);
    const int32_t count = *(const int32_t*)((const uint8_t*)table + TABLE_COLUMNS) * *(const int32_t*)((const uint8_t*)table + TABLE_ROWS);

    for (int32_t i = 0; cells && i < count; ++i)
    {
        const char* const value = *(const char* const*)(cells + CELL_STRIDE * (size_t)i);

        if (value && value[0] == '0' && !value[1])
        {
            *text = value;
            return *(const int32_t*)(cells + CELL_STRIDE * (size_t)i + CELL_HASH);
        }
    }

    return 0;
}

static void restore_tree(tree_patch_t& tree, void* current)
{
    if (tree.table && tree.table == current)
    {
        uint8_t* const cells = *(uint8_t* const*)((uint8_t*)tree.table + TABLE_CELLS);
        const int32_t columns = *(const int32_t*)((uint8_t*)tree.table + TABLE_COLUMNS);

        for (int32_t row = 0; cells && row < ALIEN_TREE_ROWS; ++row)
        {
            if (!tree.patched[row])
                continue;

            uint8_t* const at = cells + CELL_STRIDE * (size_t)(row * columns + ALIEN_UNLOCK_RANK_COLUMN);

            *(const char**)at = tree.text[row];
            *(int32_t*)(at + CELL_HASH) = tree.hash[row];
        }
    }

    memset(&tree, 0, sizeof(tree));
}

static void patch_tree(tree_patch_t& tree, void* table)
{
    const char* zero = nullptr;
    const int32_t zero_hash = zero_cell(table, &zero);
    uint8_t* const cells = *(uint8_t* const*)((uint8_t*)table + TABLE_CELLS);
    const int32_t columns = *(const int32_t*)((uint8_t*)table + TABLE_COLUMNS);
    const int32_t total = rows(table);
    int32_t opened = 0;

    memset(&tree, 0, sizeof(tree));
    tree.table = table;

    if (!zero)
        zero = "0";

    if (!cells || columns <= ALIEN_UNLOCK_RANK_COLUMN)
        return;

    for (int32_t row = 0; row < total && row < ALIEN_TREE_ROWS; ++row)
    {
        uint8_t* const at = cells + CELL_STRIDE * (size_t)(row * columns + ALIEN_UNLOCK_RANK_COLUMN);
        const char* const value = *(const char* const*)at;

        if (!value || value[0] < '1' || value[0] > '9')
            continue;

        tree.text[row] = value;
        tree.hash[row] = *(const int32_t*)(at + CELL_HASH);
        tree.patched[row] = true;
        *(const char**)at = zero;
        *(int32_t*)(at + CELL_HASH) = zero_hash;
        ++opened;
    }

    printf("[playerdata] Unlock Ability Levels: %d row(s) of %s open at rank 0\n", opened, ALIEN_TREES[&tree - g_trees]);
}

static void abilities_frame()
{
    const bool on = iw6_unlock_on(IW6_UNLOCK_ABILITIES_ALIEN);

    for (size_t i = 0; i < sizeof(ALIEN_TREES) / sizeof(ALIEN_TREES[0]); ++i)
    {
        void* const table = string_table(&ALIEN_TREES[i], 1);
        tree_patch_t& tree = g_trees[i];

        if (tree.table && (!on || tree.table != table))
            restore_tree(tree, table);

        if (on && table && !tree.table)
            patch_tree(tree, table);
    }
}

struct prestige_patch_t
{
    void*    table;
    int32_t  max;
    bool     row_added;
};

static prestige_patch_t g_prestige = {};
static char g_prestige_max_text[NUMBER_TEXT] = {};
static char g_prestige_row_text[NUMBER_TEXT] = {};

static int32_t table_hash(const char* text)
{
    uint32_t hash = 0;

    for (; *text; ++text)
    {
        uint8_t c = (uint8_t)*text;

        if (c >= 'A' && c <= 'Z')
            c = (uint8_t)(c + ('a' - 'A'));

        hash = hash * 31 + c;
    }

    return (int32_t)hash;
}

static uint8_t* raw_cell(uint8_t* cells, int32_t columns, int32_t row, int32_t column)
{
    return cells + CELL_STRIDE * (size_t)(row * columns + column);
}

static int32_t key_row(uint8_t* cells, int32_t columns, int32_t total, const char* key)
{
    for (int32_t row = 0; row < total; ++row)
    {
        const char* const value = *(const char* const*)raw_cell(cells, columns, row, ALIEN_ICON_KEY_COLUMN);

        if (value && !strcasecmp(value, key))
            return row;
    }

    return -1;
}

static void set_cell(uint8_t* at, const char* text)
{
    *(const char**)at = text;
    *(int32_t*)(at + CELL_HASH) = table_hash(text);
}

static void prestige_frame()
{
    void* const table = string_table(ALIEN_ICON_TABLES, sizeof(ALIEN_ICON_TABLES) / sizeof(ALIEN_ICON_TABLES[0]));

    if (!table || table == g_prestige.table)
        return;

    memset(&g_prestige, 0, sizeof(g_prestige));
    g_prestige.table = table;

    uint8_t* const cells = *(uint8_t* const*)((uint8_t*)table + TABLE_CELLS);
    const int32_t columns = *(const int32_t*)((uint8_t*)table + TABLE_COLUMNS);
    const int32_t total = *(const int32_t*)((uint8_t*)table + TABLE_ROWS);

    if (!cells || columns <= ALIEN_KEY_VALUE_COLUMN || total <= 0)
        return;

    const int32_t max_row = key_row(cells, columns, total, ALIEN_MAX_PRESTIGE_KEY);
    const char* const max_text = max_row >= 0 ? *(const char* const*)raw_cell(cells, columns, max_row, ALIEN_KEY_VALUE_COLUMN) : nullptr;
    const int32_t game_max = max_text ? atoi(max_text) : 0;

    if (game_max <= 0)
    {
        printf("[playerdata] the Extinction rank icon table has no maxprestige row (%d columns, %d rows)\n", columns, total);
        return;
    }

    char last_key[NUMBER_TEXT];

    snprintf(last_key, sizeof(last_key), "%d", game_max);
    snprintf(g_prestige_row_text, sizeof(g_prestige_row_text), "%d", game_max + ALIEN_PRESTIGE_EXTRA);
    snprintf(g_prestige_max_text, sizeof(g_prestige_max_text), "%d", game_max + ALIEN_PRESTIGE_EXTRA);

    const int32_t last_row = key_row(cells, columns, total, last_key);
    const bool add_row = last_row >= 0 && key_row(cells, columns, total, g_prestige_row_text) < 0;
    const int32_t grown = total + (add_row ? 1 : 0);
    uint8_t* const copy = (uint8_t*)codx_malloc(CELL_STRIDE * (size_t)columns * (size_t)grown);

    if (!copy)
    {
        printf("[playerdata] no memory for the Extinction prestige %d row\n", game_max + ALIEN_PRESTIGE_EXTRA);
        return;
    }

    memcpy(copy, cells, CELL_STRIDE * (size_t)columns * (size_t)total);

    if (add_row)
    {
        memcpy(raw_cell(copy, columns, total, 0), raw_cell(cells, columns, last_row, 0), CELL_STRIDE * (size_t)columns);
        set_cell(raw_cell(copy, columns, total, ALIEN_ICON_KEY_COLUMN), g_prestige_row_text);
    }

    set_cell(raw_cell(copy, columns, max_row, ALIEN_KEY_VALUE_COLUMN), g_prestige_max_text);

    *(int32_t*)((uint8_t*)table + TABLE_ROWS) = grown;
    __sync_synchronize();
    *(uint8_t**)((uint8_t*)table + TABLE_CELLS) = copy;

    g_prestige.max = game_max + ALIEN_PRESTIGE_EXTRA;
    g_prestige.row_added = add_row;

    char shape[256] = {};
    size_t used = 0;

    for (int32_t column = 0; add_row && column < columns && used + 2 < sizeof(shape); ++column)
    {
        const char* const value = *(const char* const*)raw_cell(copy, columns, total, column);

        used += (size_t)snprintf(shape + used, sizeof(shape) - used, "%s%s", column ? "," : "", value ? value : "");
    }

    printf("[playerdata] Extinction prestige max raised from %d to %d (%d columns, %d rows, new row: %s)\n", game_max, g_prestige.max, columns, grown,
           add_row ? shape : "none, the table already had one or has no row per prestige");
}

static void alien_frame(uint8_t* body, bool* changed)
{
    void* const ranks = string_table(ALIEN_RANK_TABLES, sizeof(ALIEN_RANK_TABLES) / sizeof(ALIEN_RANK_TABLES[0]));
    const int32_t rank_max = table_key_value(ranks, ALIEN_MAX_RANK_KEY);
    const int32_t prestige_max = alien_prestige_max();
    const int32_t token_group = reserved_group(TOKENS_FIELD);
    const int32_t prestige = take_request(ALIEN_PRESTIGE_REQUEST);
    const int32_t level = take_request(ALIEN_LEVEL_REQUEST);
    const int32_t teeth = take_request(TEETH_REQUEST);
    const int32_t reset = take_request(ALIEN_RESET_REQUEST);

    abilities_frame();
    upgrades_frame(body, changed);

    if (reset == 1)
    {
        alien_reset(body, ranks, rank_max, token_group);
        *changed = true;
    }
    else
    {
        const bool set_prestige = prestige >= 0 && prestige <= prestige_max;
        const int32_t xp = ranks && rank_max >= 0 && level >= 1 && level <= rank_max + 1 ? rank_cell(ranks, level - 1, RANK_MIN_XP_COLUMN) : -1;
        const bool set_teeth = teeth >= 0 && teeth <= TEETH_MAX && token_group >= 0;

        if (set_prestige || xp >= 0 || set_teeth)
            alien_mark(body, token_group);

        if (set_prestige)
        {
            set_alien_stat(body, "prestige", prestige);
            printf("[playerdata] Extinction prestige set to %d from the STATS menu\n", prestige);
        }

        if (xp >= 0)
        {
            set_alien_stat(body, "experience", xp);
            set_alien_stat(body, "rank", level - 1);
            printf("[playerdata] Extinction rank set to %d (%d xp) from the STATS menu\n", level, xp);
        }

        if (set_teeth)
        {
            set_reserved_value(body, TOKENS_FIELD, teeth, token_group);
            printf("[playerdata] Extinction teeth set to %d from the STATS menu\n", teeth);
        }

        if (set_prestige || xp >= 0 || set_teeth)
        {
            g_earned.alien.xp_set = alien_stat(body, "experience");
            g_earned.alien.tokens_set = reserved_real(body, TOKENS_FIELD, token_group);
            *changed = true;
        }
    }

    show_value(ALIEN_EARNED_NOW, g_earned.alien.marked ? 1 : 0, &g_alien_earned_shown);
    show_value(ALIEN_PRESTIGE_NOW, alien_stat(body, "prestige"), &g_alien_prestige_shown);
    show_value(ALIEN_PRESTIGE_MAX, prestige_max, &g_alien_prestige_max_shown);

    if (token_group >= 0)
        show_value(TEETH_NOW, reserved_real(body, TOKENS_FIELD, token_group), &g_teeth_shown);

    if (ranks && rank_max >= 0)
    {
        show_value(ALIEN_LEVEL_NOW, alien_stat(body, "rank") + 1, &g_alien_level_shown);
        show_value(ALIEN_LEVEL_MAX, rank_max + 1, &g_alien_level_max_shown);
    }
}

static bool locate(const uint32_t* path, int32_t count, int32_t* type, uint32_t* offset)
{
    for (int32_t i = 0; i < count; ++i)
        if (!path[i])
            return false;

    void* const def = playerdata_def();

    if (!def)
        return false;

    uint64_t state[8] = {};
    int32_t resolved = 0;

    game<init_state_t>(iw6_addr::profile::LiveStorage_InitPlayerDataState)(def, state, GROUP_RANKED);

    if (!game<move_to_path_t>(iw6_addr::profile::DDL_MoveToPath)(state, path, count, &resolved) || resolved != count)
        return false;

    *type = *(const int32_t*)(((void* const*)state)[1]);
    *offset = (uint32_t)(state[2] & 0xFFFFFFFF);
    return true;
}

static int32_t mark_value(const uint32_t* path, int32_t count, iw6_unlock_t toggle, int32_t value)
{
    int32_t type = 0;
    uint32_t offset = 0;

    if (value <= 0 || !locate(path, count, &type, &offset) || type == TYPE_BYTE || offset >= DEF_SIZE)
        return 0;

    if (type == TYPE_SHORT && value > SHORT_MAX)
        value = SHORT_MAX;

    if (!g_force_kind[offset])
        g_force_kind[offset] = (uint8_t)(toggle + 1);

    if (value > g_force_value[offset])
        g_force_value[offset] = value;

    return 1;
}

static iw6_unlock_t marked_toggle(const uint32_t* path, int32_t count, iw6_unlock_t fallback)
{
    int32_t type = 0;
    uint32_t offset = 0;

    if (!locate(path, count, &type, &offset) || type == TYPE_BYTE || offset >= DEF_SIZE || !g_force_kind[offset])
        return fallback;

    return (iw6_unlock_t)(g_force_kind[offset] - 1);
}

static int32_t mark_bit(const uint32_t* path, int32_t count, bool* found)
{
    int32_t type = 0;
    uint32_t offset = 0;

    *found = locate(path, count, &type, &offset);

    if (*found && type != TYPE_BYTE)
        return mark_value(path, count, IW6_UNLOCK_CLASS_SLOTS_MP, SLOT_IN_USE);

    if (!*found || (offset >> 3) >= DEF_SIZE)
        return 0;

    g_force_bits[offset >> 3] |= (uint8_t)(1u << (offset & 7));
    return 1;
}

static iw6_unlock_t item_toggle(void* unlocks, void* stats, const char* item)
{
    const find_row_t find_row = game<find_row_t>(iw6_addr::content::StringTable_FindRow);
    const int32_t row = unlocks ? find_row(unlocks, ITEM_NAME_COLUMN, item) : -1;

    if (row >= 0)
    {
        const char* const type = cell(unlocks, row, ITEM_TYPE_COLUMN);

        for (const item_kind_t& kind : ITEM_KINDS)
            if (type && !strcmp(type, kind.type))
                return kind.toggle;
    }

    if (stats && find_row(stats, STATS_WEAPON_COLUMN, item) >= 0)
        return IW6_UNLOCK_WEAPONS_MP;

    return IW6_UNLOCK_ITEMS_MP;
}

static void force_tables(void** tables)
{
    tables[0] = string_table(SQUAD_TABLES, sizeof(SQUAD_TABLES) / sizeof(SQUAD_TABLES[0]));
    tables[1] = string_table(UNLOCK_TABLES, sizeof(UNLOCK_TABLES) / sizeof(UNLOCK_TABLES[0]));
    tables[2] = string_table(STATS_TABLES, sizeof(STATS_TABLES) / sizeof(STATS_TABLES[0]));
    tables[3] = string_table(CAMO_TABLES, sizeof(CAMO_TABLES) / sizeof(CAMO_TABLES[0]));
    tables[4] = string_table(CHALLENGE_TABLES, sizeof(CHALLENGE_TABLES) / sizeof(CHALLENGE_TABLES[0]));
}

static void build_forced(void* const* tables)
{
    void* const squad = tables[0];
    void* const unlocks = tables[1];
    void* const stats = tables[2];
    void* const camos = tables[3];

    if (!playerdata_def())
        return;

    memset(g_force_kind, 0, sizeof(g_force_kind));
    memset(g_force_value, 0, sizeof(g_force_value));
    memset(g_force_bits, 0, sizeof(g_force_bits));

    const find_row_t find_row = game<find_row_t>(iw6_addr::content::StringTable_FindRow);
    const uint32_t members = field_id("squadMembers");
    const uint32_t challenges = field_id("challengeState");
    const uint32_t loadouts = field_id("loadouts");
    const uint32_t in_use = field_id("inUse");
    const char* weapons[WEAPONS_MAX];
    int32_t weapon_count = 0;
    int32_t purchases = 0;
    int32_t cosmetics = 0;
    int32_t slots = 0;
    int32_t loadout_count = 0;

    for (int32_t row = 0, total = rows(squad); row < total; ++row)
    {
        const char* const item = cell(squad, row, SQUAD_ITEM_COLUMN);
        const char* const purchase = cell(squad, row, SQUAD_PURCHASE_COLUMN);

        if (!item || !item[0])
            continue;

        const iw6_unlock_t toggle = item_toggle(unlocks, stats, item);

        if (toggle == IW6_UNLOCK_WEAPONS_MP && weapon_count < WEAPONS_MAX)
            weapons[weapon_count++] = item;

        if (!purchase || !purchase[0])
            continue;

        uint32_t path[4] = { members, 0, challenges, sl_id(purchase) };

        for (int32_t member = 0; member < SQUAD_COUNT; ++member)
        {
            path[1] = sl_int(member);
            purchases += mark_value(path, 4, toggle, PURCHASED_STATE);
        }
    }

    for (int32_t row = 0, total = rows(camos); row < total; ++row)
    {
        const char* const key = cell(camos, row, CAMO_KEY_COLUMN);
        const char* const challenge = cell(camos, row, CAMO_CHALLENGE_COLUMN);
        const char* const needed = cell(camos, row, CAMO_STATE_COLUMN);
        const int32_t state = needed ? atoi(needed) : 0;

        if (!key || !key[0] || !challenge || !challenge[0] || state <= 0)
            continue;

        if (!strncmp(challenge, CHALLENGE_PREFIX, sizeof(CHALLENGE_PREFIX) - 1))
        {
            const uint32_t path[2] = { challenges, sl_id(challenge) };

            cosmetics += mark_value(path, 2, IW6_UNLOCK_RETICLES_MP, state);
            continue;
        }

        for (int32_t w = 0; w < weapon_count; ++w)
        {
            const int32_t stats_row = stats ? find_row(stats, STATS_WEAPON_COLUMN, weapons[w]) : -1;
            const char* const weapon_class = stats_row >= 0 ? cell(stats, stats_row, STATS_CLASS_COLUMN) : nullptr;
            const size_t length = weapon_class ? strlen(weapon_class) : 0;

            if (!length || strncmp(key, weapon_class, length) || key[length] != '_')
                continue;

            char name[128];

            snprintf(name, sizeof(name), "%s%s%s", CHALLENGE_PREFIX, weapons[w], challenge);

            const uint32_t path[2] = { challenges, sl_id(name) };

            cosmetics += mark_value(path, 2, IW6_UNLOCK_CAMOS_MP, state);
        }
    }

    int32_t item_challenges = 0;
    const char* sample = nullptr;

    for (int32_t row = 0, total = rows(unlocks); row < total; ++row)
    {
        const char* const challenge = cell(unlocks, row, UNLOCK_CHALLENGE_COLUMN);
        const char* const type = cell(unlocks, row, ITEM_TYPE_COLUMN);

        if (!challenge || !challenge[0])
            continue;

        if (!sample)
            sample = challenge;

        iw6_unlock_t toggle = IW6_UNLOCK_ITEMS_MP;

        for (const item_kind_t& kind : ITEM_KINDS)
            if (type && !strcmp(type, kind.type))
                toggle = kind.toggle;

        for (const char* at = challenge; *at;)
        {
            while (*at == ';' || *at == ' ' || *at == '\t')
                ++at;

            size_t length = 0;

            while (at[length] && at[length] != ';' && at[length] != ' ' && at[length] != '\t')
                ++length;

            if (!length)
                break;

            char name[CHALLENGE_NAME_MAX];
            int32_t tier = 1;

            snprintf(name, sizeof(name), "%.*s", (int)length, at);
            at += length;

            const size_t size = strlen(name);

            if (size >= 3 && name[size - 2] == '_' && name[size - 1] >= '0' && name[size - 1] <= '9')
            {
                tier = name[size - 1] - '0';
                name[size - 2] = 0;
            }

            const uint32_t path[2] = { challenges, sl_id(name) };

            item_challenges += mark_value(path, 2, toggle, tier + 1);
        }
    }

    void* const challenge_table = tables[4];
    const uint32_t progresses = field_id("challengeProgress");
    int32_t completed = 0;

    for (int32_t row = 0, total = challenge_table ? rows(challenge_table) : 0; row < total; ++row)
    {
        const char* const challenge = cell(challenge_table, row, 0);

        if (!challenge || !challenge[0])
            continue;

        int32_t best_state = 0;
        int32_t best_progress = 0;

        for (int32_t tier = 0; tier < CHALLENGE_TIERS; ++tier)
        {
            const char* const target = cell(challenge_table, row, CHALLENGE_TIER_COLUMN + tier * 2);
            const int32_t amount = target ? atoi(target) : 0;

            if (!amount)
                break;

            best_state = tier + 2;
            best_progress = amount;
        }

        uint32_t path[2] = { challenges, sl_id(challenge) };
        const iw6_unlock_t toggle = marked_toggle(path, 2, IW6_UNLOCK_CHALLENGES_MP);

        completed += mark_value(path, 2, toggle, best_state);
        path[0] = progresses;
        mark_value(path, 2, toggle, best_progress);
    }

    for (int32_t member = 0; member < SQUAD_COUNT; ++member)
    {
        uint32_t path[5] = { members, sl_int(member), loadouts, 0, in_use };

        for (int32_t loadout = 0; loadout < LOADOUTS_MAX; ++loadout)
        {
            bool found = false;

            path[3] = sl_int(loadout);
            slots += mark_bit(path, 5, &found);

            if (!found)
                break;

            if (loadout + 1 > loadout_count)
                loadout_count = loadout + 1;
        }
    }

    const uint32_t extra[1] = { field_id(EXTRA_CLASSES_FIELD) };
    const int32_t extra_marked = mark_value(extra, 1, IW6_UNLOCK_CLASS_SLOTS_MP, loadout_count - LOADOUT_COUNT);

    g_force_built = true;
    memcpy(g_force_tables, tables, sizeof(g_force_tables));
    printf("[playerdata] unlock item challenges look like \"%s\"\n", sample ? sample : "(none)");
    printf("[playerdata] unlock tables loaded: squad %s, unlock %s, stats %s, camo %s, challenges %s\n", squad ? "yes" : "no", unlocks ? "yes" : "no", stats ? "yes" : "no",
           camos ? "yes" : "no", tables[4] ? "yes" : "no");
    printf("[playerdata] unlock toggles cover %d squad purchases (%d weapons), %d camo and reticle challenges, %d challenges shown complete (%d unlock items), %d class slots (%d per squad member, extra classes %s)\n",
           purchases, weapon_count, cosmetics, completed, item_challenges, slots, loadout_count, extra_marked ? "set" : "not set");
}

static uint64_t DDL_GetInt_d(const uint8_t* state, const uint8_t* const* buffer)
{
    const uint32_t offset = *(const uint32_t*)(state + 16);
    const uint8_t* const data = *buffer;
    uint32_t value = data[offset];

    if (**(const int32_t* const*)(state + 8) == TYPE_INT32)
        value |= ((uint32_t)data[offset + 1] << 8) | ((uint32_t)data[offset + 2] << 16) | ((uint32_t)data[offset + 3] << 24);

    if (data != g_force_body || offset >= DEF_SIZE || !g_force_kind[offset])
        return value;

    const int32_t forced = g_force_value[offset];

    if ((int32_t)value < forced && iw6_unlock_on((iw6_unlock_t)(g_force_kind[offset] - 1)))
        value = forced;

    return value;
}

static int32_t DDL_GetShort_d(const uint8_t* state, const uint8_t* const* buffer)
{
    const uint32_t offset = *(const uint32_t*)(state + 16);
    const uint8_t* const data = *buffer;
    int32_t value = (int16_t)(data[offset] | ((uint32_t)data[offset + 1] << 8));

    if (data != g_force_body || offset >= DEF_SIZE || !g_force_kind[offset])
        return value;

    const int32_t forced = g_force_value[offset];

    if (value < forced && iw6_unlock_on((iw6_unlock_t)(g_force_kind[offset] - 1)))
        value = forced;

    return value;
}

static uint8_t DDL_GetBool_d(const uint8_t* state, const uint8_t* const* buffer)
{
    const uint32_t bit = *(const uint32_t*)(state + 16);
    const uint8_t* const data = *buffer;
    const uint32_t index = bit >> 3;
    const uint8_t mask = (uint8_t)(1u << (bit & 7));

    if (data[index] & mask)
        return 1;

    return data == g_force_body && index < DEF_SIZE && (g_force_bits[index] & mask) && iw6_unlock_on(IW6_UNLOCK_CLASS_SLOTS_MP) ? 1 : 0;
}

static void forced_frame()
{
    uint8_t* const body = iw6_profile_loaded(PLAYER) ? active_body() : nullptr;

    if (body && ++g_force_frames >= STATS_FRAMES)
    {
        void* tables[FORCE_TABLES];

        g_force_frames = 0;
        force_tables(tables);

        if (!g_force_built || memcmp(tables, g_force_tables, sizeof(g_force_tables)))
        {
            g_force_built = false;
            build_forced(tables);
        }
    }

    g_force_body = g_force_built ? body : nullptr;
}

static bool field_group(const char* name, uint32_t* group)
{
    const uint32_t path[1] = { field_id(name) };
    uint8_t* const body = active_body();
    int32_t value = 0;

    const uint32_t candidates[] = { GROUP_RANKED, GROUP_COMMON };

    for (const uint32_t candidate : candidates)
    {
        if (body && get_path(body, path, 1, candidate, &value))
        {
            *group = candidate;
            return true;
        }
    }

    return false;
}

static void currency_frame(uint8_t* body, bool* changed)
{
    for (currency_t& currency : CURRENCIES)
    {
        uint32_t group = GROUP_RANKED;

        if (!field_group(currency.field, &group))
            continue;

        const uint32_t path[1] = { field_id(currency.field) };
        const int32_t requested = take_request(currency.request);
        int32_t before = 0;

        if (requested >= 0 && requested <= currency.max && get_path(body, path, 1, group, &before))
            earned_mark_points(before);

        if (requested >= 0 && requested <= currency.max && set_path(body, path, 1, requested, group))
        {
            g_earned.points_set = requested;
            *changed = true;
            printf("[playerdata] %s set to %d from the STATS menu\n", currency.field, requested);
        }

        int32_t value = 0;

        if (get_path(body, path, 1, group, &value))
            show_value(currency.now, value, &currency.shown);
    }
}

static void stats_frame()
{
    if (++g_stats_frames < STATS_FRAMES)
        return;

    g_stats_frames = 0;

    if (!iw6_profile_loaded(PLAYER) || !earned_load())
        return;

    uint8_t* const body = active_body();

    if (!body)
        return;

    void* const ranks = string_table(RANK_TABLES, sizeof(RANK_TABLES) / sizeof(RANK_TABLES[0]));
    const int32_t group = reserved_group(PRESTIGE_FIELD);
    const int32_t prestige = take_request(PRESTIGE_REQUEST);
    const int32_t level = take_request(LEVEL_REQUEST);
    const int32_t reset = take_request(EARNED_REQUEST);
    const bool was_marked = earned_marked();
    bool changed = false;

    sync_squad(body, ranks, group);
    alien_frame(body, &changed);

    if (reset == 1)
    {
        earned_reset(body, ranks, group);

        if (changed)
        {
            earned_save();
            iw6_profile_save(PLAYER);
        }

        show_value(EARNED_NOW, earned_mp_marked() ? 1 : 0, &g_earned_shown);
        return;
    }

    const int32_t xp = level >= 1 && level <= LEVEL_MAX ? rank_min_xp(ranks, level) : -1;
    const bool squad_change = (prestige >= 0 && prestige <= PRESTIGE_MAX && group >= 0) || xp >= 0;

    if (squad_change)
        earned_mark_squad(body, group);

    if (prestige >= 0 && prestige <= PRESTIGE_MAX && group >= 0)
    {
        apply_prestige(body, ranks, prestige, group);
        changed = true;
    }

    if (xp >= 0)
    {
        const int32_t member = active_member(body);

        set_member(body, member, "squadMemXP", xp);
        changed = true;
        printf("[playerdata] rank level set to %d (%d xp) on squad member %d from the STATS menu\n", level, xp, member + 1);
    }

    if (squad_change && g_earned.squad)
        earned_squad_written(body);

    currency_frame(body, &changed);

    if (changed || earned_marked() != was_marked)
        earned_save();

    if (changed)
        iw6_profile_save(PLAYER);

    show_value(EARNED_NOW, earned_mp_marked() ? 1 : 0, &g_earned_shown);

    if (group >= 0)
        show_value(PRESTIGE_NOW, game<get_reserved_t>(iw6_addr::profile::LiveStorage_GetReservedByName)(body, PRESTIGE_FIELD, (uint32_t)group), &g_prestige_shown);

    if (ranks)
        show_value(LEVEL_NOW, rank_for_xp(ranks, member_xp(body, active_member(body))), &g_level_shown);
}

static void clan_frame()
{
    if (++g_clan_frames < CLAN_FRAMES)
        return;

    g_clan_frames = 0;

    if (!iw6_profile_loaded(PLAYER))
        return;

    uint8_t* const body = active_body();

    if (!body)
        return;

    const uint32_t state = field_id("challengeState");
    const uint32_t progress = field_id("challengeProgress");
    int set = 0;

    for (const char* const challenge : CLAN_CHALLENGES)
    {
        uint32_t path[2] = { state, sl_id(challenge) };
        const bool done_state = set_path(body, path, 2, CLAN_CHALLENGE_STATE, GROUP_RANKED);

        path[0] = progress;

        if (set_path(body, path, 2, CLAN_CHALLENGE_PROGRESS, GROUP_RANKED) && done_state)
            ++set;
    }

    past_titles(body);

    if (g_clan_reported)
        return;

    g_clan_reported = true;
    printf("[playerdata] %d of %d Clan Wars challenges (clan camos and reticle) are complete on the profile, always on since Clan Wars is gone\n", set,
           (int)(sizeof(CLAN_CHALLENGES) / sizeof(CLAN_CHALLENGES[0])));
}

void iw6_playerdata_frame()
{
    forced_frame();
    clan_frame();
    prestige_frame();
    stats_frame();

    if (!g_requested)
        return;

    g_requested = false;
    unlock_all();
}
