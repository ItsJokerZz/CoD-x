#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using set_item_t = void (*)(uint64_t controller, uint64_t id, uint64_t quantity, uint64_t f2, uint64_t f3, uint64_t flags);
using set_currency_t = uint64_t (*)(uint64_t controller, uint64_t currency, uint64_t amount);
using json_parse_t = uint64_t (*)(const char* name, const char* text, int32_t length, uint8_t* document);
using json_release_t = void (*)(uintptr_t root);
using reply_callback_t = void (*)(uint64_t controller, uint64_t status, uint64_t document, uint64_t userdata);
using table_get_t = void (*)(const char* name, uintptr_t* asset);
using currency_id_t = uint32_t (*)(uint32_t currency);
using item_id_t = uint32_t (*)(const char* name);
using purchase_sku_t = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);

static constexpr int CONTROLLERS = LOCAL_PLAYERS;
static constexpr size_t INVENTORY_STRIDE = 80824;
static constexpr size_t INV_CURRENCY_STATE = 151 * 4;
static constexpr size_t INV_ITEMS = 154 * 4;
static constexpr size_t INV_ITEM_COUNT = 20154 * 4;
static constexpr size_t INV_ITEM_STATE = 20156 * 4;
static constexpr int32_t INV_MAX_ITEMS = 4000;
static constexpr size_t SLOT_STRIDE = 544 * 4;
static constexpr size_t SLOT_PENDING = 2;
static constexpr size_t SLOT_BUSY = 3;
static constexpr size_t SLOT_USERDATA = 540;
static constexpr size_t SLOT_CALLBACK = 542;
static constexpr size_t PLATFORM_USER_SIGNIN = 48;
static constexpr int32_t ACTION_REPORT_VIALS = 1;
static constexpr int32_t ACTION_BUY_CRATE = 2;
static constexpr int32_t ACTION_MEGA_CHEW = 3;
static constexpr int32_t ACTION_COOK_RECIPE = 4;
static constexpr int32_t RECIPE_POOL_STEP = 1000;
static constexpr int32_t RECIPE_COST_FALLBACK = 10;
static constexpr int RECIPE_INGREDIENTS_MAX = 8;
static constexpr uint32_t CRATE_TYPES = 5;
static constexpr int32_t CRATE_BRIBE = 2;
static constexpr int32_t CRATE_ITEMS = 3;
static constexpr uint32_t CURRENCY_BUNDLE = 4;
static constexpr size_t INV_PURCHASE_RESULT = 0x13B0C;
static constexpr int32_t PURCHASE_FAILURE = 3;
static constexpr int32_t PURCHASE_SUCCESS = 2;
static constexpr int32_t SIX_PACK_DROPS = 6;
static constexpr int32_t DAILY_DOUBLE_DROPS = 2;
static constexpr int32_t BUNDLE_KEY_COST = 45;
static constexpr int32_t BLACKJACK_KEY_COST = 90;
static constexpr int32_t BLACKJACK_SKU_FALLBACK = 99023;
static constexpr int32_t DISTILL_FREE_SKU = 99037;
static constexpr int32_t DISTILL_FREE_BALANCE = 99039;
static constexpr int32_t DISTILL_PAID_BALANCE = 99052;
static constexpr int DISTILL_PACKS = 3;
static constexpr uint32_t BUNDLE_COOLDOWN_SECONDS = 24 * 60 * 60;
static constexpr char BUNDLES_SIGNAL[] = "codx_bundles";
static constexpr char EPOCH_SIGNAL[] = "codx_epoch";
static constexpr char CONTRACTS_NOW[] = "contracts_now";
static constexpr char BRIBE_SIGNAL[] = "codx_bribe";
static constexpr char BRIBE_WAIT_SIGNAL[] = "codx_bribe_wait";
static constexpr char RECIPE_INDEX_SIGNAL[] = "codx_recipe_index";
static constexpr char DAY_SIGNAL[] = "codx_day";
static constexpr char RECIPE_WAIT_SIGNAL[] = "codx_recipe_wait";
static constexpr char RECIPE_SECONDS_DVAR[] = "codx_recipe_seconds";
static constexpr char RECIPE_TABLE[] = "gamedata/tables/zm/zm_gobblegumrecipescheduleutc.csv";
static constexpr uint32_t RECIPE_DAY_SECONDS = 24 * 60 * 60;
static constexpr uint32_t BRIBE_SECONDS = 2 * 24 * 60 * 60;
static constexpr uint8_t KIND_TAUNT = 1;
static constexpr uint8_t KIND_GESTURE = 2;
static constexpr uint8_t KIND_OUTFIT = 4;
static constexpr int32_t TIERS = 4;
static constexpr int32_t TIER_UNKNOWN = -1;
static constexpr uint32_t CURRENCY_VIALS = 3;
static constexpr uint32_t CURRENCY_KEYS = 2;
static constexpr int32_t MAX_KEYS = 99999;
static constexpr char KEYS_REQUEST[] = "codx_set_keys";
static constexpr char VIALS_REQUEST[] = "codx_set_vials";
static constexpr char KEYS_ADD[] = "codx_add_keys";
static constexpr uint32_t CURRENCY_LOOT_XP = 1;
static constexpr char KEYS_NOW[] = "codx_keys_now";
static constexpr char VIALS_NOW[] = "codx_vials_now";
static constexpr char DISTILLS_REQUEST[] = "codx_set_distills";
static constexpr char DISTILLS_NOW[] = "codx_distills_now";
static constexpr uint32_t KEYS_POLL_EVERY = 30;
static constexpr uint32_t REPLY_OK = 1;
static constexpr uint32_t REPLY_FAILED = 4;
static constexpr int32_t ZOMBIES_QUANTITY = 255;
static constexpr int32_t GUM_SHOWN_MAX = 255;
static constexpr int32_t OWNED_QUANTITY = 1;
static constexpr int32_t MAX_VIALS = 99999;
static constexpr int32_t MAX_QUANTITY = 2147483647;
static constexpr int32_t MAX_DISTILLS = 99999;
static constexpr int32_t VIAL_REPORT_MAX = 1000;
static constexpr uint32_t REPLY_DELAY = 20;
static constexpr int SYNC_EVERY = 30;
static constexpr uint32_t TABLE_ATTEMPTS = 30;
static constexpr int32_t ECON_MAX_ITEMS = 1024;
static constexpr size_t TEXT_MAX = 64 * 1024;
static constexpr size_t SAVE_MAX = 40 * 1024;
static constexpr uint32_t EXTRAS_REFS_MAX = 256;
static constexpr size_t EXTRAS_MATCH_MIN = 6;
static constexpr int32_t EXTRAS_SKIP_FIRST = 1;
static constexpr int32_t EXTRAS_SKIP_LAST = 3;
static constexpr char LOOT_FILE[] = "loot_inventory";
static constexpr char LOOT_SEAL[] = "loot_inventory";
static constexpr char EXTRA_SLOTS_NAME[] = "extra_slots";

static constexpr uint8_t RARITY_CLASSIC = 0;
static constexpr uint8_t RARITY_MEGA = 1;
static constexpr uint8_t RARITY_RARE = 2;
static constexpr uint8_t RARITY_ULTRA = 3;
static constexpr uint8_t RARITY_WHIMSICAL = 4;
static constexpr uint8_t RARITY_UNKNOWN = 0xFF;

struct loot_item_t
{
    uint32_t id;
    uint32_t quantity;
    uint32_t f2;
    uint32_t f3;
    uint32_t flags;
};

struct gum_row_t
{
    uint32_t id;
    uint8_t  rarity;
};

struct econ_item_t
{
    uint32_t id;
    int32_t  quantity;
    uint32_t stamp;
};

struct economy_t
{
    bool        loaded;
    int32_t     vials;
    int32_t     keys;
    int32_t     count;
    uint32_t    revision;
    uint32_t    daily_double;
    uint32_t    six_pack;
    econ_item_t items[ECON_MAX_ITEMS];
};

struct drop_row_t
{
    uint32_t id;
    uint8_t  tier;
    uint8_t  kind;
};

struct reply_t
{
    bool     pending;
    int32_t  action;
    int32_t  amount;
    int32_t  extra;
    uint32_t delay;
    uint64_t callback;
    uint64_t userdata;
};

struct table_t
{
    int32_t   columns;
    int32_t   rows;
    uintptr_t cells;
};

struct special_range_t
{
    uint32_t first;
    uint32_t last;
};

static const special_range_t SPECIAL_ITEMS[] = {
    { 99003, 99003 }, { 99018, 99021 }, { 99025, 99025 }, { 90047, 90064 }
};

static void* SpendZMVials_s = nullptr;
static void* BuyLootCrate_s = nullptr;
static void* PurchaseSku_s = nullptr;
static void* Loot_Consume_s = nullptr;
static void* Loot_Request_s = nullptr;

static uintptr_t g_base = 0;
static gum_row_t g_zm_rows[INV_MAX_ITEMS];
static int g_zm_count = -1;
static uint32_t g_mp_ids[INV_MAX_ITEMS];
static int g_mp_count = -1;
static drop_row_t g_drops[INV_MAX_ITEMS];
static int g_drop_count = 0;
static volatile int32_t g_crate_type[CONTROLLERS] = { -1, -1 };
static volatile int32_t g_crate_currency[CONTROLLERS] = { -1, -1 };
static uint32_t g_extras_ids[INV_MAX_ITEMS];
static int g_extras_count = -1;
static uint32_t g_extras_attempts = 0;
static uint32_t g_table_attempts = 0;
static uint32_t g_extra_slots_id = 0;
static bool g_rarity_known = false;
static economy_t g_econ[CONTROLLERS];
static uint32_t g_view_key[CONTROLLERS] = { 0xFFFFFFFFu, 0xFFFFFFFFu };
static uint32_t g_ticks[CONTROLLERS];
static int32_t g_shown_keys[CONTROLLERS] = { -1, -1 };
static int32_t g_shown_vials[CONTROLLERS] = { -1, -1 };
static int32_t g_shown_distills[CONTROLLERS] = { -1, -1 };
static reply_t g_replies[CONTROLLERS];
static volatile int32_t g_spend[CONTROLLERS];
static uint32_t g_random = 0;
static char g_text[TEXT_MAX + 1];
static char g_save[SAVE_MAX];
static uint8_t g_sealed[TEXT_MAX + SEAL_OVERHEAD];

static bool is_special(uint32_t id)
{
    for (const special_range_t& range : SPECIAL_ITEMS)
        if (id >= range.first && id <= range.last)
            return true;

    return false;
}

static int compare_rows(const void* a, const void* b)
{
    return compare_u32(&((const gum_row_t*)a)->id, &((const gum_row_t*)b)->id);
}

static int find_zm(uint32_t id)
{
    return sorted_find(g_zm_count, id, [](int index) { return g_zm_rows[index].id; });
}

static int find_mp(uint32_t id)
{
    return ids_find(g_mp_ids, g_mp_count, id);
}

static bool parse_id(const char* text, uint32_t* id)
{
    uint64_t value = 0;

    if (!text || !*text)
        return false;

    for (const char* p = text; *p; ++p)
    {
        if (*p < '0' || *p > '9')
            return false;

        value = value * 10 + (uint64_t)(*p - '0');

        if (value > 0x7FFFFFFF)
            return false;
    }

    *id = (uint32_t)value;

    return true;
}

static bool has_word(const char* text, const char* word)
{
    const size_t length = strlen(word);

    for (const char* p = text; p && *p; ++p)
    {
        size_t i = 0;

        while (i < length && p[i] && ((p[i] | 0x20) == word[i]))
            ++i;

        if (i == length)
            return true;
    }

    return false;
}

static uint8_t parse_rarity(const char* text)
{
    uint32_t number = 0;

    if (parse_id(text, &number))
        return number < RARITY_UNKNOWN ? (uint8_t)number : RARITY_UNKNOWN;

    if (has_word(text, "ultra") || has_word(text, "legend") || has_word(text, "epic"))
        return RARITY_ULTRA;

    if (has_word(text, "rare"))
        return RARITY_RARE;

    if (has_word(text, "whims"))
        return RARITY_WHIMSICAL;

    if (has_word(text, "classic"))
        return RARITY_CLASSIC;

    if (has_word(text, "mega") || has_word(text, "common"))
        return RARITY_MEGA;

    return RARITY_UNKNOWN;
}

static bool open_table(const char* name, table_t* table)
{
    uintptr_t asset = 0;

    ((table_get_t)(g_base + t7_addr::assets::StringTable_Get))(name, &asset);

    if (!asset)
        return false;

    table->columns = *(const int32_t*)(asset + 8);
    table->rows = *(const int32_t*)(asset + 12);
    table->cells = *(const uintptr_t*)(asset + 16);

    return table->columns >= 2 && table->rows > 0 && table->cells;
}

static const char* cell(const table_t& table, int32_t row, int32_t column)
{
    if (column >= table.columns)
        return "";

    const char* text = *(const char* const*)(table.cells + 16 * ((size_t)row * (size_t)table.columns + (size_t)column));

    return text ? text : "";
}

static int load_zombies_table()
{
    table_t table = {};

    if (!open_table("gamedata/loot/zmlootitems.csv", &table))
        return -1;

    int count = 0;

    for (int32_t row = 0; row < table.rows && count < INV_MAX_ITEMS; ++row)
    {
        uint32_t id = 0;

        if (!parse_id(cell(table, row, 1), &id) || !id)
            continue;

        uint8_t rarity = parse_rarity(cell(table, row, 3));

        if (rarity == RARITY_UNKNOWN)
            rarity = parse_rarity(cell(table, row, 2));

        g_zm_rows[count].id = id;
        g_zm_rows[count].rarity = rarity;
        ++count;
    }

    qsort(g_zm_rows, (size_t)count, sizeof(gum_row_t), compare_rows);

    int unique = 0;

    for (int i = 0; i < count; ++i)
        if (!unique || g_zm_rows[unique - 1].id != g_zm_rows[i].id)
            g_zm_rows[unique++] = g_zm_rows[i];

    int per[6] = {};

    for (int i = 0; i < unique; ++i)
        ++per[g_zm_rows[i].rarity <= RARITY_WHIMSICAL ? g_zm_rows[i].rarity : 5];

    g_rarity_known = per[RARITY_MEGA] + per[RARITY_RARE] + per[RARITY_ULTRA] > 0;

    if (!g_rarity_known)
        for (int i = 0; i < unique; ++i)
            g_zm_rows[i].rarity = RARITY_UNKNOWN;

    return unique;
}

static int mp_tier_word(const char* text)
{
    if (has_word(text, "epic"))
        return 3;

    if (has_word(text, "legend"))
        return 2;

    if (has_word(text, "rare"))
        return 1;

    if (has_word(text, "common"))
        return 0;

    return TIER_UNKNOWN;
}

static int mp_tier(const table_t& table, int32_t row)
{
    static const int32_t FIRST[] = { 3, 2 };

    for (const int32_t column : FIRST)
    {
        const int tier = mp_tier_word(cell(table, row, column));

        if (tier != TIER_UNKNOWN)
            return tier;
    }

    for (int32_t column = 4; column < table.columns; ++column)
    {
        const int tier = mp_tier_word(cell(table, row, column));

        if (tier != TIER_UNKNOWN)
            return tier;
    }

    return TIER_UNKNOWN;
}

static void load_drop_pool(const table_t& table)
{
    int named = 0;

    g_drop_count = 0;

    for (int32_t row = 0; row < table.rows && g_drop_count < INV_MAX_ITEMS; ++row)
    {
        uint32_t id = 0;

        if (!parse_id(cell(table, row, 1), &id) || !id || is_special(id) || !cell(table, row, 0)[0])
            continue;

        const int tier = mp_tier(table, row);
        const char* const ref = cell(table, row, 0);
        const char* const type = cell(table, row, 2);
        uint8_t kind = 0;

        if (has_word(ref, "taunt") || has_word(type, "taunt"))
            kind |= KIND_TAUNT;

        if (has_word(ref, "gesture") || has_word(type, "gesture"))
            kind |= KIND_GESTURE;

        if (has_word(type, "head") || has_word(type, "body") || has_word(type, "outfit") || has_word(ref, "outfit"))
            kind |= KIND_OUTFIT;

        ++named;

        if (tier != TIER_UNKNOWN)
        {
            g_drops[g_drop_count].id = id;
            g_drops[g_drop_count].tier = (uint8_t)tier;
            g_drops[g_drop_count].kind = kind;
            ++g_drop_count;
        }
    }

    const bool recognised = g_drop_count > 0;

    if (!recognised && named > 0)
    {
        for (int32_t row = 0; row < table.rows && g_drop_count < INV_MAX_ITEMS; ++row)
        {
            uint32_t id = 0;

            if (parse_id(cell(table, row, 1), &id) && id && !is_special(id) && cell(table, row, 0)[0])
            {
                g_drops[g_drop_count].id = id;
                g_drops[g_drop_count].tier = 0;
                ++g_drop_count;
            }
        }
    }
}

static int load_multiplayer_table()
{
    table_t table = {};

    if (!open_table("gamedata/loot/mplootitems.csv", &table))
        return -1;

    int count = 0;

    load_drop_pool(table);

    for (int32_t row = 0; row < table.rows && count < INV_MAX_ITEMS; ++row)
    {
        uint32_t id = 0;

        if (parse_id(cell(table, row, 1), &id) && id)
            g_mp_ids[count++] = id;
    }

    return ids_sort_unique(g_mp_ids, count);
}

static int find_extras(uint32_t id)
{
    return ids_find(g_extras_ids, g_extras_count, id);
}

static bool text_has(const char* text, const char* part)
{
    const size_t length = strlen(part);

    if (!length)
        return false;

    for (const char* p = text; *p; ++p)
    {
        size_t i = 0;

        while (i < length && p[i] && tolower((unsigned char)p[i]) == tolower((unsigned char)part[i]))
            ++i;

        if (i == length)
            return true;
    }

    return false;
}

static int load_extras()
{
    const char* refs[EXTRAS_REFS_MAX];
    const uint32_t ref_count = t7_unlock_extras(refs, EXTRAS_REFS_MAX);
    table_t table = {};

    if (!ref_count || !open_table("gamedata/loot/mplootitems.csv", &table))
        return -1;

    int count = 0;

    for (int32_t row = 0; row < table.rows && count < INV_MAX_ITEMS; ++row)
    {
        uint32_t id = 0;

        if (!parse_id(cell(table, row, 1), &id) || !id)
            continue;

        bool match = false;

        for (int32_t column = 0; column < table.columns && !match; ++column)
        {
            if (column >= EXTRAS_SKIP_FIRST && column <= EXTRAS_SKIP_LAST)
                continue;

            const char* const text = cell(table, row, column);

            if (strlen(text) < EXTRAS_MATCH_MIN)
                continue;

            for (uint32_t r = 0; r < ref_count && !match; ++r)
                match = text_has(refs[r], text) || text_has(text, refs[r]);
        }

        if (match)
            g_extras_ids[count++] = id;
    }

    const int unique = ids_sort_unique(g_extras_ids, count);

    return unique;
}

static bool free_gum(uint32_t id)
{
    const int row = find_zm(id);

    return row >= 0 && g_rarity_known && (g_zm_rows[row].rarity == RARITY_CLASSIC || g_zm_rows[row].rarity == RARITY_WHIMSICAL);
}

static bool econ_path(uint32_t controller, char* out, size_t size)
{
    return t7_user_file((int)controller, LOOT_FILE, out, size);
}

static uint32_t game_now()
{
    return codx_clock_now();
}

static econ_item_t* econ_find(uint32_t controller, uint32_t id)
{
    economy_t& econ = g_econ[controller];

    for (int32_t i = 0; i < econ.count; ++i)
        if (econ.items[i].id == id)
            return &econ.items[i];

    return nullptr;
}

static int32_t econ_quantity(uint32_t controller, uint32_t id)
{
    const econ_item_t* item = econ_find(controller, id);

    return item ? item->quantity : 0;
}

static int32_t econ_add(uint32_t controller, uint32_t id, int32_t delta)
{
    economy_t& econ = g_econ[controller];
    econ_item_t* item = econ_find(controller, id);

    if (!item)
    {
        if (delta <= 0 || econ.count >= ECON_MAX_ITEMS)
            return 0;

        item = &econ.items[econ.count++];
        item->id = id;
        item->quantity = 0;
        item->stamp = 0;
    }

    if (delta > 0)
        item->stamp = game_now();

    int64_t quantity = (int64_t)item->quantity + delta;

    if (quantity < 0)
        quantity = 0;

    if (quantity > MAX_QUANTITY)
        quantity = MAX_QUANTITY;

    item->quantity = (int32_t)quantity;

    return item->quantity;
}

static void econ_load(uint32_t controller)
{
    economy_t& econ = g_econ[controller];
    char path[260];
    size_t size = 0;

    econ.loaded = true;
    econ.vials = 0;
    econ.keys = 0;
    econ.count = 0;
    econ.daily_double = 0;
    econ.six_pack = 0;

    size_t sealed_size = 0;

    if (!econ_path(controller, path, sizeof(path)) || !file_read(path, g_sealed, sizeof(g_sealed), &sealed_size) || !sealed_size)
        return;

    if (!seal_open(LOOT_SEAL, t7_user_id((int)controller), g_sealed, sealed_size, (uint8_t*)g_text, TEXT_MAX, &size))
    {
        log_error("loot", "The saved inventory of player %u could not be read, starting empty.", controller + 1);
        return;
    }

    g_text[size] = 0;

    for (char* line = g_text; line && *line;)
    {
        char* next = strchr(line, '\n');

        if (next)
            *next++ = 0;

        if (!strncmp(line, "vials ", 6))
        {
            const long vials = strtol(line + 6, nullptr, 10);

            econ.vials = vials < 0 ? 0 : (vials > MAX_VIALS ? MAX_VIALS : (int32_t)vials);
        }
        else if (!strncmp(line, "keys ", 5))
        {
            const long keys = strtol(line + 5, nullptr, 10);

            econ.keys = keys < 0 ? 0 : (keys > MAX_KEYS ? MAX_KEYS : (int32_t)keys);
        }
        else if (!strncmp(line, "daily ", 6))
        {
            econ.daily_double = (uint32_t)strtoul(line + 6, nullptr, 10);
        }
        else if (!strncmp(line, "sixpack ", 8))
        {
            econ.six_pack = (uint32_t)strtoul(line + 8, nullptr, 10);
        }
        else if (!strncmp(line, "item ", 5))
        {
            char* end = nullptr;
            const unsigned long first = strtoul(line + 5, &end, 10);
            char* stamp_end = nullptr;
            const unsigned long second = end ? strtoul(end, &stamp_end, 10) : 0;
            const unsigned long third = stamp_end ? strtoul(stamp_end, nullptr, 10) : 0;

            if (first && first <= 0x7FFFFFFF && second)
            {
                const bool distill = first == (unsigned long)DISTILL_FREE_BALANCE || first == (unsigned long)DISTILL_PAID_BALANCE;
                const int32_t limit = distill ? MAX_DISTILLS : MAX_QUANTITY;

                econ_add(controller, (uint32_t)first, second > (unsigned long)limit ? limit : (int32_t)second);
                econ_item_t* const item = econ_find(controller, (uint32_t)first);

                if (item)
                    item->stamp = (uint32_t)third;
            }
        }

        line = next;
    }

    log_info("loot", "Player %u inventory: %d Liquid Divinium, %d Cryptokeys, %d item(s)", controller + 1, econ.vials, econ.keys, econ.count);
}

static void econ_save(uint32_t controller)
{
    const economy_t& econ = g_econ[controller];
    char path[260];

    if (!econ_path(controller, path, sizeof(path)))
        return;

    int length = snprintf(g_save, sizeof(g_save), "vials %d\nkeys %d\ndaily %u\nsixpack %u\n", econ.vials, econ.keys, econ.daily_double, econ.six_pack);

    for (int32_t i = 0; i < econ.count && length > 0 && (size_t)length < sizeof(g_save); ++i)
        if (econ.items[i].quantity > 0)
            length += snprintf(g_save + length, sizeof(g_save) - (size_t)length, "item %u %d %u\n", econ.items[i].id, econ.items[i].quantity, econ.items[i].stamp);

    if (length <= 0 || (size_t)length >= sizeof(g_save))
        return;

    const size_t sealed = seal_pack(LOOT_SEAL, t7_user_id((int)controller), g_save, (size_t)length, g_sealed, sizeof(g_sealed));

    if (!sealed)
    {
        log_error("loot", "The inventory of player %u could not be saved.", controller + 1);
        return;
    }

    file_backup_once(path);

    if (!file_write_atomic(path, g_sealed, sealed))
        log_error("loot", "Couldn't write %s.", path);
}

static uintptr_t inventory_block(uint32_t controller)
{
    return g_base + t7_addr::loot::Loot_Inventory + (uintptr_t)controller * INVENTORY_STRIDE;
}

static int32_t view_quantity(uint32_t controller, uint32_t id)
{
    const bool all_zm = t7_unlock_loot_zm(controller);
    const bool all_mp = t7_unlock_loot_mp(controller);

    if (find_extras(id) >= 0)
        return OWNED_QUANTITY;

    if (find_zm(id) >= 0 && (all_zm || free_gum(id)))
        return ZOMBIES_QUANTITY;

    if (all_mp && (find_mp(id) >= 0 || is_special(id)))
        return OWNED_QUANTITY;

    int32_t quantity = econ_quantity(controller, id);

    if (find_zm(id) >= 0 && quantity > GUM_SHOWN_MAX)
        quantity = GUM_SHOWN_MAX;

    if (id && id == g_extra_slots_id && t7_unlock_slots(controller) && quantity < 1)
        quantity = 1;

    return quantity;
}

static uint32_t view_key(uint32_t controller)
{
    uint32_t key = g_econ[controller].revision << 7;

    key |= t7_unlock_loot_mp(controller) ? 1u : 0u;
    key |= t7_unlock_loot_zm(controller) ? 64u : 0u;
    key |= t7_unlock_slots(controller) ? 2u : 0u;
    key |= g_zm_count > 0 ? 4u : 0u;
    key |= g_mp_count > 0 ? 8u : 0u;
    key |= g_extra_slots_id ? 16u : 0u;
    key |= g_extras_count > 0 ? 32u : 0u;

    return key;
}

static void rebuild_view(uint32_t controller)
{
    const uintptr_t inventory = inventory_block(controller);
    loot_item_t* const items = (loot_item_t*)(inventory + INV_ITEMS);
    const economy_t& econ = g_econ[controller];
    const bool all_zm = t7_unlock_loot_zm(controller);
    const bool all_mp = t7_unlock_loot_mp(controller);
    const bool slots = t7_unlock_slots(controller);
    int32_t count = 0;
    uint32_t last_id = 0;
    int32_t last_quantity = 0;
    uint32_t last_stamp = 0;
    bool have_slots = false;

    *(int32_t*)(inventory + INV_CURRENCY_STATE) = 3;
    *(int32_t*)(inventory + INV_ITEM_STATE) = 4;

    const auto add = [&](uint32_t id, int32_t quantity, uint32_t stamp)
    {
        if (count >= INV_MAX_ITEMS || quantity <= 0)
            return;

        items[count].id = id;
        items[count].quantity = (uint32_t)quantity;
        items[count].f2 = stamp;
        items[count].f3 = stamp;
        items[count].flags = 0;
        ++count;
        last_id = id;
        last_quantity = quantity;
        last_stamp = stamp;
        have_slots = have_slots || id == g_extra_slots_id;
    };

    for (int i = 0; i < g_zm_count; ++i)
        if (all_zm || free_gum(g_zm_rows[i].id))
            add(g_zm_rows[i].id, ZOMBIES_QUANTITY, 0);

    if (all_mp)
    {
        for (int i = 0; i < g_mp_count; ++i)
            add(g_mp_ids[i], OWNED_QUANTITY, 0);

        for (const special_range_t& range : SPECIAL_ITEMS)
            for (uint32_t id = range.first; id <= range.last; ++id)
                if (find_mp(id) < 0)
                    add(id, OWNED_QUANTITY, 0);
    }

    if (!all_mp)
        for (int i = 0; i < g_extras_count; ++i)
            add(g_extras_ids[i], OWNED_QUANTITY, 0);

    for (int32_t i = 0; i < econ.count; ++i)
    {
        const uint32_t id = econ.items[i].id;
        const bool shown = find_extras(id) >= 0 || (find_zm(id) >= 0 ? (all_zm || free_gum(id)) : (all_mp && (find_mp(id) >= 0 || is_special(id))));

        if (!shown)
            add(id, econ.items[i].quantity, econ.items[i].stamp);
    }

    if (slots && g_extra_slots_id && !have_slots)
        add(g_extra_slots_id, OWNED_QUANTITY, 0);

    *(int32_t*)(inventory + INV_ITEM_COUNT) = count;

    if (last_id)
        ((set_item_t)(g_base + t7_addr::loot::Inventory_SetItem))(controller, last_id, (uint64_t)last_quantity, last_stamp, last_stamp, 0);

    ((set_currency_t)(g_base + t7_addr::loot::Inventory_SetCurrency))(controller, CURRENCY_VIALS, (uint64_t)(int64_t)econ.vials);
    ((set_currency_t)(g_base + t7_addr::loot::Inventory_SetCurrency))(controller, CURRENCY_KEYS, (uint64_t)(int64_t)econ.keys);

    g_view_key[controller] = view_key(controller);
}

static void sync_loot(uint32_t controller)
{
    const uintptr_t user = *(const uintptr_t*)(g_base + t7_addr::account::platformUsers + (uintptr_t)controller * sizeof(uintptr_t));

    if (!user || *(const int32_t*)(user + PLATFORM_USER_SIGNIN) <= 0)
        return;

    if (!g_econ[controller].loaded)
        econ_load(controller);

    if ((g_zm_count < 0 || g_mp_count < 0 || !g_extra_slots_id) && g_table_attempts < TABLE_ATTEMPTS)
    {
        ++g_table_attempts;

        if (g_zm_count < 0)
            g_zm_count = load_zombies_table();

        if (g_mp_count < 0)
            g_mp_count = load_multiplayer_table();

        if (!g_extra_slots_id)
            g_extra_slots_id = ((item_id_t)(g_base + t7_addr::loot::Inventory_ItemId))(EXTRA_SLOTS_NAME);
    }

    if (g_extras_count < 0 && g_mp_count > 0 && g_extras_attempts < TABLE_ATTEMPTS)
    {
        ++g_extras_attempts;
        g_extras_count = load_extras();
    }

    const uintptr_t inventory = inventory_block(controller);
    const int32_t item_count = *(const int32_t*)(inventory + INV_ITEM_COUNT);

    if (view_key(controller) != g_view_key[controller] || *(const int32_t*)(inventory + INV_ITEM_STATE) != 4 || *(const int32_t*)(inventory + INV_CURRENCY_STATE) != 3 || item_count < 0 || item_count > INV_MAX_ITEMS)
        rebuild_view(controller);
}

static uint32_t next_random()
{
    if (!g_random)
        g_random = (uint32_t)(sceKernelGetProcessTime() & 0xFFFFFFFF) | 1u;

    g_random ^= g_random << 13;
    g_random ^= g_random >> 17;
    g_random ^= g_random << 5;

    return g_random;
}

static int32_t json_int(const char* text, const char* key)
{
    const char* at = text ? strstr(text, key) : nullptr;

    if (!at)
        return 0;

    at += strlen(key);

    while (*at == '"' || *at == ' ' || *at == '\t' || *at == ':')
        ++at;

    return atoi(at);
}

static int pick_gum(uint32_t vats)
{
    static const int WEIGHTS[3][3] = { { 60, 30, 10 }, { 50, 35, 15 }, { 40, 40, 20 } };
    int tiers[3] = {};
    int eligible = 0;

    for (int i = 0; i < g_zm_count; ++i)
    {
        const uint8_t rarity = g_zm_rows[i].rarity;

        if (rarity >= RARITY_MEGA && rarity <= RARITY_ULTRA)
            ++tiers[rarity - RARITY_MEGA];

        if (rarity != RARITY_CLASSIC && rarity != RARITY_WHIMSICAL)
            ++eligible;
    }

    if (g_zm_count <= 0)
        return -1;

    if (tiers[0] + tiers[1] + tiers[2] == 0)
    {
        int pick = (int)(next_random() % (uint32_t)(eligible ? eligible : g_zm_count));

        for (int i = 0; i < g_zm_count; ++i)
        {
            const uint8_t rarity = g_zm_rows[i].rarity;

            if (eligible && (rarity == RARITY_CLASSIC || rarity == RARITY_WHIMSICAL))
                continue;

            if (pick-- == 0)
                return i;
        }

        return -1;
    }

    const int* const weights = WEIGHTS[vats >= 3 ? 2 : (vats ? vats - 1 : 0)];
    int total = 0;

    for (int t = 0; t < 3; ++t)
        total += tiers[t] ? weights[t] : 0;

    int roll = (int)(next_random() % (uint32_t)total);
    int tier = 0;

    for (int t = 0; t < 3; ++t)
    {
        if (!tiers[t])
            continue;

        tier = t;

        if (roll < weights[t])
            break;

        roll -= weights[t];
    }

    int pick = (int)(next_random() % (uint32_t)tiers[tier]);

    for (int i = 0; i < g_zm_count; ++i)
        if (g_zm_rows[i].rarity == RARITY_MEGA + tier && pick-- == 0)
            return i;

    return -1;
}

static const char* const CRATE_IDS[CRATE_TYPES] = { "common", "rare", "bribe", "legendary", "epic" };
static const char* const CRATE_NAMES[CRATE_TYPES] = { "Common", "Rare", "Bribe", "Legendary", "Epic" };
static const int CRATE_WEIGHTS[CRATE_TYPES][TIERS] = { { 72, 20, 6, 2 }, { 0, 70, 22, 8 }, { 0, 70, 22, 8 }, { 0, 0, 100, 0 }, { 0, 0, 0, 100 } };

static bool crate_supported(int32_t type)
{
    return type >= 0 && type < (int32_t)CRATE_TYPES;
}

static int32_t crate_cost(int32_t type, int32_t currency)
{
    const bool keys = currency == (int32_t)CURRENCY_KEYS;
    table_t table = {};
    char prefix[64];

    snprintf(prefix, sizeof(prefix), "%s", CRATE_IDS[type]);

    if (open_table("gamedata/loot/loot_crate.csv", &table))
    {
        for (int32_t row = 0; row < table.rows; ++row)
        {
            if (has_word(cell(table, row, 0), CRATE_IDS[type]) && strlen(cell(table, row, 0)) == strlen(CRATE_IDS[type]) && cell(table, row, 1)[0])
            {
                snprintf(prefix, sizeof(prefix), "%s", cell(table, row, 1));
                break;
            }
        }
    }

    char name[96];

    snprintf(name, sizeof(name), "%s%s", prefix, keys ? "_cryptoCost" : "_cpCost");

    const char* const text = t7_dvar_text(name);

    static const int32_t FALLBACK[CRATE_TYPES] = { 10, 30, 60, 60, 60 };

    if (!text || !text[0])
        return FALLBACK[type];

    const long cost = strtol(text, nullptr, 10);

    return cost < 0 ? 0 : (int32_t)cost;
}

static int32_t dvar_int(const char* name)
{
    return t7_dvar_number(name, 0);
}

static int32_t dvar_or(const char* name, int32_t fallback)
{
    const int32_t value = dvar_int(name);

    return value > 0 ? value : fallback;
}

static uint32_t bundle_drop_id(int32_t type)
{
    const int32_t id = dvar_int(type == 0 ? "loot_sixPack_drop_id" : "loot_dailyDouble_drop_id");

    return id > 0 ? (uint32_t)id : 0u;
}

static int pick_tier(int32_t type)
{
    int total = 0;

    for (int tier = 0; tier < TIERS; ++tier)
        total += CRATE_WEIGHTS[type][tier];

    if (total <= 0)
        return 0;

    int roll = (int)(next_random() % (uint32_t)total);

    for (int tier = 0; tier < TIERS; ++tier)
    {
        if (roll < CRATE_WEIGHTS[type][tier])
            return tier;

        roll -= CRATE_WEIGHTS[type][tier];
    }

    return 0;
}

static bool listed(const uint32_t* ids, int count, uint32_t id)
{
    for (int i = 0; i < count; ++i)
        if (ids[i] == id)
            return true;

    return false;
}

static int pick_drop(uint32_t controller, int tier, const uint32_t* taken, int taken_count, uint8_t mask)
{
    for (int attempt = 0; attempt < TIERS; ++attempt)
    {
        const int want = (tier + attempt) % TIERS;
        int fresh = 0;
        int any = 0;

        for (int i = 0; i < g_drop_count; ++i)
        {
            if (g_drops[i].tier != want || (mask && !(g_drops[i].kind & mask)) || listed(taken, taken_count, g_drops[i].id))
                continue;

            ++any;

            if (view_quantity(controller, g_drops[i].id) <= 0)
                ++fresh;
        }

        if (!any)
            continue;

        int pick = (int)(next_random() % (uint32_t)(fresh ? fresh : any));

        for (int i = 0; i < g_drop_count; ++i)
        {
            if (g_drops[i].tier != want || (mask && !(g_drops[i].kind & mask)) || listed(taken, taken_count, g_drops[i].id) || (fresh && view_quantity(controller, g_drops[i].id) > 0))
                continue;

            if (pick-- == 0)
                return i;
        }
    }

    return -1;
}

static int32_t bribe_pick(uint32_t period)
{
    int32_t set = dvar_int("codx_bribe_set");
    int32_t options[4] = {};
    int count = 0;

    if (set <= 0)
        set = 15;

    for (int32_t i = 0; i < 4; ++i)
        if (set & (1 << i))
            options[count++] = i;

    if (count <= 0)
        return 0;

    const uint32_t pick = (period * 2654435761u >> 16) % (uint32_t)count;

    if (period && count > 1 && pick == ((period - 1) * 2654435761u >> 16) % (uint32_t)count)
        return options[(pick + 1) % (uint32_t)count];

    return options[pick];
}

static uint8_t bribe_mask(int32_t bribe)
{
    switch (bribe)
    {
    case 0:
        return KIND_OUTFIT;
    case 1:
        return KIND_TAUNT;
    case 2:
        return KIND_GESTURE;
    default:
        return KIND_OUTFIT | KIND_TAUNT | KIND_GESTURE;
    }
}

static void bundle_changed(uint32_t controller, uint32_t id)
{
    static uint32_t signal = 0;
    char text[16];

    if (id && *(const int32_t*)(inventory_block(controller) + INV_ITEM_STATE) == 4)
    {
        const econ_item_t* const item = econ_find(controller, id);
        const uint32_t stamp = item ? item->stamp : 0;

        ((set_item_t)(g_base + t7_addr::loot::Inventory_SetItem))(controller, id, (uint64_t)econ_quantity(controller, id), stamp, stamp, 0);
    }

    snprintf(text, sizeof(text), "%u", ++signal);
    t7_lua_dvar(BUNDLES_SIGNAL, text);
}

static bool build_crate_reply(uint32_t controller, const reply_t& reply, char* json, size_t size)
{
    economy_t& econ = g_econ[controller];
    const int32_t type = reply.amount - 1;
    const int32_t currency = reply.extra;
    const bool keys = currency == (int32_t)CURRENCY_KEYS;
    const bool bundle = currency == (int32_t)CURRENCY_BUNDLE;

    if (!crate_supported(type) || g_drop_count <= 0)
    {
        log_warning("loot", "Supply drop declined, the item tables are not loaded.");
        return false;
    }

    const int32_t cost = keys ? crate_cost(type, currency) : 0;
    const int32_t before = econ.keys;
    const uint32_t spend_id = bundle ? bundle_drop_id(type) : 0u;

    if (keys && before < cost)
    {
        log_info("loot", "Supply drop declined, it costs %d Cryptokeys and you have %d.", cost, before);
        return false;
    }

    if (bundle && (!spend_id || econ_quantity(controller, spend_id) <= 0))
    {
        log_info("loot", "Supply drop declined, no bundle drops are left.");
        return false;
    }

    uint32_t ids[CRATE_ITEMS] = {};
    int32_t totals[CRATE_ITEMS] = {};
    int tiers[CRATE_ITEMS] = {};
    int picked = 0;

    const int32_t bribe = bribe_pick(game_now() / BRIBE_SECONDS);

    for (int item = 0; item < CRATE_ITEMS; ++item)
    {
        const uint8_t mask = type == CRATE_BRIBE && item == 0 ? bribe_mask(bribe) : 0;
        int row = pick_drop(controller, pick_tier(type), ids, picked, mask);

        if (row < 0 && mask)
            row = pick_drop(controller, pick_tier(type), ids, picked, 0);

        if (row < 0)
            break;

        ids[picked] = g_drops[row].id;
        tiers[picked] = g_drops[row].tier;
        ++picked;
    }

    if (picked <= 0)
        return false;

    for (int item = 0; item < picked; ++item)
    {
        totals[item] = econ_add(controller, ids[item], 1);

        if (totals[item] <= 0)
            return false;
    }

    if (bundle)
    {
        econ_add(controller, spend_id, -1);
        bundle_changed(controller, spend_id);
    }

    ++econ.revision;
    econ_save(controller);

    const int32_t key_id = (int32_t)((currency_id_t)(g_base + t7_addr::loot::Inventory_CurrencyId))(CURRENCY_KEYS);
    int n = snprintf(json, size, "{\"Status\":\"ok\",\"Currencies\":{");

    if (keys && n > 0)
        n += snprintf(json + n, size - (size_t)n, "\"%d\":{\"old_balance\":%d,\"new_balance\":%d}", key_id, before, econ.keys);

    if (n > 0 && (size_t)n < size)
        n += snprintf(json + n, size - (size_t)n, "},\"GrantedItems\":{");

    for (int item = 0; item < picked && n > 0 && (size_t)n < size; ++item)
        n += snprintf(json + n, size - (size_t)n, "%s\"%u\":1", item ? "," : "", ids[item]);

    if (n > 0 && (size_t)n < size)
        n += snprintf(json + n, size - (size_t)n, "},\"DetailedInventory\":[");

    for (int item = 0; item < picked && n > 0 && (size_t)n < size; ++item)
        n += snprintf(json + n, size - (size_t)n, "%s{\"item_id\":%u,\"mod_date_time\":%u,\"collision_field\":0,\"item_quantity\":%d}", item ? "," : "", ids[item], game_now(), totals[item]);

    if (n > 0 && (size_t)n < size)
        n += snprintf(json + n, size - (size_t)n, "]}");

    if (n <= 0 || (size_t)n >= size)
        return false;

    log_info("loot", "Player %u opened a %s supply drop, %d Cryptokeys left.", controller + 1, CRATE_NAMES[type], econ.keys);

    return true;
}

static uint32_t zm_item_id(const table_t& items, const char* ref)
{
    if (!ref || !ref[0])
        return 0;

    for (int32_t row = 0; row < items.rows; ++row)
    {
        if (strcasecmp(cell(items, row, 0), ref))
            continue;

        uint32_t id = 0;

        if (parse_id(cell(items, row, 1), &id) && id)
            return id;
    }

    return 0;
}

static bool cell_number(const char* text, int32_t* out)
{
    if (!text || !text[0])
        return false;

    char* end = nullptr;
    const long value = strtol(text, &end, 10);

    if (end == text || *end)
        return false;

    *out = (int32_t)value;

    return true;
}

static bool build_recipe_reply(uint32_t controller, const reply_t& reply, char* json, size_t size)
{
    economy_t& econ = g_econ[controller];
    const int32_t code = reply.amount;
    const int32_t index = code % RECIPE_POOL_STEP;
    const int32_t pool = code / RECIPE_POOL_STEP;
    table_t recipes = {};
    table_t items = {};

    if (!open_table("gamedata/tables/zm/zm_gobblegumrecipes.csv", &recipes) || !open_table("gamedata/loot/zmlootitems.csv", &items))
    {
        log_warning("loot", "Recipe declined, the item tables are not loaded.");
        return false;
    }

    int32_t row = -1;

    for (int32_t r = 0; r < recipes.rows; ++r)
    {
        int32_t number = 0;

        if (cell_number(cell(recipes, r, 0), &number) && number == index)
        {
            row = r;
            break;
        }
    }

    if (row < 0)
    {
        log_warning("loot", "Recipe %d declined, it does not exist.", index);
        return false;
    }

    const uint32_t result_id = zm_item_id(items, cell(recipes, row, 1));
    int32_t result_count = 1;

    cell_number(cell(recipes, row, 2), &result_count);

    if (result_count <= 0)
        result_count = 1;

    struct ingredient_t
    {
        uint32_t id;
        int32_t  count;
        bool     spent;
    };

    ingredient_t ingredients[RECIPE_INGREDIENTS_MAX] = {};
    int ingredient_count = 0;

    for (int32_t col = 3; col + 1 < recipes.columns && ingredient_count < RECIPE_INGREDIENTS_MAX; col += 2)
    {
        const char* const ref = cell(recipes, row, col);

        if (!ref[0] || ref[0] == '#')
            continue;

        int32_t count = 0;
        const uint32_t id = zm_item_id(items, ref);

        if (!id || !cell_number(cell(recipes, row, col + 1), &count) || count <= 0)
        {
            log_warning("loot", "Recipe %d declined, ingredient '%s' does not exist.", index, ref);
            return false;
        }

        ingredients[ingredient_count].id = id;
        ingredients[ingredient_count].count = count;
        ingredients[ingredient_count].spent = !(t7_unlock_loot_zm(controller) || free_gum(id));
        ++ingredient_count;
    }

    if (!result_id)
    {
        log_warning("loot", "Recipe %d declined, '%s' does not exist.", index, cell(recipes, row, 1));
        return false;
    }

    const int32_t cost = dvar_or("loot_recipe_distill_cost", RECIPE_COST_FALLBACK);
    const uint32_t free_balance = (uint32_t)dvar_or("loot_distill_free_balance_id", DISTILL_FREE_BALANCE);
    const uint32_t paid_balance = (uint32_t)dvar_or("loot_distill_paid_balance_id", DISTILL_PAID_BALANCE);
    const uint32_t first = pool == 2 ? paid_balance : free_balance;
    const uint32_t second = pool == 2 ? free_balance : paid_balance;
    uint32_t spend_id = 0;

    if (econ_quantity(controller, first) >= cost)
        spend_id = first;
    else if (econ_quantity(controller, second) >= cost)
        spend_id = second;

    if (!spend_id)
    {
        log_info("loot", "Recipe declined, it costs %d Distills.", cost);
        return false;
    }

    for (int i = 0; i < ingredient_count; ++i)
    {
        if (ingredients[i].spent && econ_quantity(controller, ingredients[i].id) < ingredients[i].count)
        {
            log_info("loot", "Recipe declined, an ingredient is missing.");
            return false;
        }
    }

    for (int i = 0; i < ingredient_count; ++i)
        if (ingredients[i].spent)
            econ_add(controller, ingredients[i].id, -ingredients[i].count);

    if (econ_add(controller, result_id, result_count) <= 0)
    {
        log_warning("loot", "Recipe declined, the inventory is full.");
        return false;
    }

    ++econ.revision;
    econ_save(controller);
    bundle_changed(controller, spend_id);

    for (int i = 0; i < ingredient_count; ++i)
        if (ingredients[i].spent)
            bundle_changed(controller, ingredients[i].id);

    const int32_t quantity = view_quantity(controller, result_id);
    const int n = snprintf(json, size, "{\"Status\":\"ok\",\"Currencies\":{},\"NewInventory\":{\"%u\":%d}}", result_id, quantity);

    if (n <= 0 || (size_t)n >= size)
        return false;

    return true;
}

static bool build_reply(uint32_t controller, const reply_t& reply, char* json, size_t size)
{
    economy_t& econ = g_econ[controller];

    if (!econ.loaded)
        econ_load(controller);

    if (reply.action == ACTION_BUY_CRATE)
        return build_crate_reply(controller, reply, json, size);

    if (reply.action == ACTION_COOK_RECIPE)
        return build_recipe_reply(controller, reply, json, size);

    const int32_t vial_id = (int32_t)((currency_id_t)(g_base + t7_addr::loot::Inventory_CurrencyId))(CURRENCY_VIALS);
    const int32_t before = econ.vials;

    if (reply.action == ACTION_REPORT_VIALS)
    {
        const int32_t add = reply.amount > VIAL_REPORT_MAX ? VIAL_REPORT_MAX : reply.amount;

        snprintf(json, size, "{\"Status\":\"ok\",\"VialIncrease\":%d,\"Currencies\":{\"%d\":{\"old_balance\":%d,\"new_balance\":%d}}}", add, vial_id, before, econ.vials);

        return true;
    }

    const uint32_t vats = reply.amount < 1 ? 1 : (reply.amount > 3 ? 3 : (uint32_t)reply.amount);

    if (g_zm_count <= 0)
    {
        log_warning("loot", "Dr. Monty's Factory declined, the item tables are not loaded.");
        return false;
    }

    if (before < (int32_t)vats)
    {
        log_info("loot", "Dr. Monty's Factory declined, it costs %u Liquid Divinium and you have %d.", vats, before);
        return false;
    }

    struct grant_t
    {
        uint32_t id;
        int32_t  count;
    };

    grant_t grants[3] = {};
    uint32_t made[3] = {};
    int granted = 0;

    for (uint32_t vat = 0; vat < vats; ++vat)
    {
        const int row = pick_gum(vats);

        if (row < 0)
            return false;

        const uint32_t id = g_zm_rows[row].id;
        const int32_t count = (next_random() % 10) == 0 ? 2 : 1;
        int g = 0;

        while (g < granted && grants[g].id != id)
            ++g;

        if (g == granted)
        {
            grants[g].id = id;
            grants[g].count = 0;
            ++granted;
        }

        grants[g].count += count;
        made[vat] = id;
    }

    for (int g = 0; g < granted; ++g)
        econ_add(controller, grants[g].id, grants[g].count);

    ++econ.revision;
    econ_save(controller);

    int n = snprintf(json, size, "{\"Status\":\"ok\",\"Currencies\":{\"%d\":{\"old_balance\":%d,\"new_balance\":%d}},\"GrantedItems\":{", vial_id, before, econ.vials);

    for (int g = 0; g < granted && n > 0 && (size_t)n < size; ++g)
        n += snprintf(json + n, size - (size_t)n, "%s\"%u\":%d", g ? "," : "", grants[g].id, grants[g].count);

    if (n > 0 && (size_t)n < size)
        n += snprintf(json + n, size - (size_t)n, "},\"AllItems\":[");

    for (uint32_t vat = 0; vat < vats && n > 0 && (size_t)n < size; ++vat)
        n += snprintf(json + n, size - (size_t)n, "%s%u", vat ? "," : "", made[vat]);

    if (n > 0 && (size_t)n < size)
        n += snprintf(json + n, size - (size_t)n, "],\"NewInventory\":{");

    for (int g = 0; g < granted && n > 0 && (size_t)n < size; ++g)
        n += snprintf(json + n, size - (size_t)n, "%s\"%u\":%d", g ? "," : "", grants[g].id, view_quantity(controller, grants[g].id));

    if (n > 0 && (size_t)n < size)
        n += snprintf(json + n, size - (size_t)n, "}}");

    if (n <= 0 || (size_t)n >= size)
        return false;

    log_info("loot", "Player %u used %u Liquid Divinium in Dr. Monty's Factory, %d left.", controller + 1, vats, econ.vials);

    return true;
}

static void serve_loot(uint32_t controller)
{
    reply_t& reply = g_replies[controller];

    if (!reply.pending)
        return;

    if (reply.delay)
    {
        --reply.delay;
        return;
    }

    reply.pending = false;

    char json[4096];
    uint8_t document[512];
    const bool built = build_reply(controller, reply, json, sizeof(json));

    memset(document, 0, sizeof(document));

    const bool parsed = built && (uint8_t)((json_parse_t)(g_base + t7_addr::loot::Json_Parse))("reportRewardResult", json, (int32_t)strlen(json), document) != 0;

    if (built && !parsed)
        log_error("loot", "The game could not read the loot reply.");

    if (reply.callback)
        ((reply_callback_t)reply.callback)(controller, parsed ? REPLY_OK : REPLY_FAILED, parsed ? (uint64_t)(uintptr_t)document : 0, reply.userdata);

    memset((void*)(g_base + t7_addr::loot::Loot_Slots + (uintptr_t)controller * SLOT_STRIDE), 0, SLOT_STRIDE);

    const uintptr_t root = *(const uintptr_t*)(document + 8);

    if (parsed && root)
    {
        int64_t* const refs = (int64_t*)(root + 8);

        if (*refs != -1 && --(*refs) == 0)
            ((json_release_t)(g_base + t7_addr::loot::Json_Release))(root);
    }

    if (*(const int32_t*)(inventory_block(controller) + INV_ITEM_STATE) == 4)
        g_view_key[controller] = view_key(controller);
}

static int32_t lua_number(uint64_t state, int index)
{
    const uint64_t base = *(const uint64_t*)(state + LUA_STATE_BASE);
    const uint64_t top = *(const uint64_t*)(state + LUA_STATE_TOP);
    const uint64_t value = base + 16 * (uint64_t)index;

    if (value >= top || (*(const uint32_t*)value & 0xF) != LUA_NUMBER)
        return -1;

    float number = 0.0f;

    memcpy(&number, (const void*)(value + 8), sizeof(number));

    return (int32_t)number;
}

static uint64_t Loot_Request_d(uint64_t controller, uint64_t action, uint64_t body, uint64_t callback, uint64_t userdata, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const uint32_t c = (uint32_t)controller;
    const int32_t act = (int32_t)action;

    const bool crate = c < CONTROLLERS && act == ACTION_BUY_CRATE && crate_supported(g_crate_type[c]);

    const bool cook = c < CONTROLLERS && act == ACTION_COOK_RECIPE;

    if (c >= CONTROLLERS || (act != ACTION_REPORT_VIALS && act != ACTION_MEGA_CHEW && !crate && !cook))
        return ((hook_passthrough_t)Loot_Request_s)(controller, action, body, callback, userdata, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    int32_t* const slot = (int32_t*)(g_base + t7_addr::loot::Loot_Slots + (uintptr_t)c * SLOT_STRIDE);

    if (g_replies[c].pending || slot[SLOT_PENDING] != 0)
        return 0;

    const char* const text = (const char*)(uintptr_t)body;
    int32_t amount = 0;

    int32_t extra = 0;

    if (crate)
    {
        amount = g_crate_type[c] + 1;
        extra = g_crate_currency[c];
    }
    else if (cook)
    {
        if (!text || !strstr(text, "Recipe"))
            return 0;

        amount = json_int(text, "Recipe");
    }
    else if (act == ACTION_REPORT_VIALS)
    {
        amount = json_int(text, "VialIncrease");
    }
    else
    {
        amount = g_spend[c];
        g_spend[c] = 0;

        if (amount <= 0)
            amount = json_int(text, ":");
    }

    if (amount <= 0 && !cook)
        return 0;

    slot[SLOT_PENDING] = 1;
    slot[SLOT_BUSY] = 1;
    *(uint64_t*)&slot[SLOT_USERDATA] = userdata;
    *(uint64_t*)&slot[SLOT_CALLBACK] = callback;

    reply_t& reply = g_replies[c];

    reply.action = act;
    reply.amount = amount;
    reply.extra = extra;
    reply.delay = REPLY_DELAY;
    reply.callback = callback;
    reply.userdata = userdata;
    reply.pending = true;

    return 1;
}

static uint64_t BuyLootCrate_d(uint64_t state, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const int32_t controller = lua_number(state, 0);
    const bool valid = controller >= 0 && controller < CONTROLLERS;

    if (valid)
    {
        int32_t type = lua_number(state, 1);
        const int32_t currency = lua_number(state, 2);

        if (type > (int32_t)CRATE_TYPES && currency == (int32_t)CURRENCY_BUNDLE && type == dvar_int("loot_dailyDouble_rare_crate_dwid"))
            type = 1;

        if (!crate_supported(type))
            log_warning("loot", "Supply drop type %d is unknown.", type);

        g_crate_type[controller] = type;
        g_crate_currency[controller] = currency;
    }

    const uint64_t result = ((hook_passthrough_t)BuyLootCrate_s)(state, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    if (valid)
        g_crate_type[controller] = -1;

    return result;
}

static uint32_t bundle_cooldown(int bundle)
{
    const int32_t seconds = dvar_int(bundle == 0 ? "loot_sixPack_cooloffSeconds" : "loot_dailyDouble_cooloffSeconds");

    return seconds > 0 ? (uint32_t)seconds : BUNDLE_COOLDOWN_SECONDS;
}

static uint32_t bundle_wait(uint32_t bought, uint32_t now, uint32_t cooldown)
{
    if (!bought || now < bought)
        return 0;

    const uint32_t elapsed = now - bought;

    return elapsed < cooldown ? cooldown - elapsed : 0;
}

static bool g_recipe_ready = false;
static uint32_t g_recipe_start = 0;
static int32_t g_recipe_rows = 0;

static void recipe_schedule_load()
{
    table_t table = {};

    if (!open_table(RECIPE_TABLE, &table))
        return;

    const unsigned long first_end = strtoul(cell(table, 0, 1), nullptr, 10);

    if (!first_end || first_end <= RECIPE_DAY_SECONDS)
        return;

    g_recipe_start = (uint32_t)(first_end - RECIPE_DAY_SECONDS);
    g_recipe_rows = table.rows;
    g_recipe_ready = true;
}

static void publish_recipe_clock(uint32_t now)
{
    static uint32_t shown_index = 0xFFFFFFFFu;
    static uint32_t shown_wait = 0xFFFFFFFFu;
    char text[16];

    if (!g_recipe_ready)
        recipe_schedule_load();

    if (!g_recipe_ready || now < g_recipe_start)
        return;

    int32_t slot = dvar_int(RECIPE_SECONDS_DVAR);

    if (slot <= 0)
        slot = (int32_t)RECIPE_DAY_SECONDS;

    const uint32_t elapsed = now - g_recipe_start;
    const uint32_t index = (elapsed / (uint32_t)slot) % (uint32_t)g_recipe_rows;
    const uint32_t wait = (uint32_t)slot - elapsed % (uint32_t)slot;

    if (index != shown_index)
    {
        shown_index = index;
        snprintf(text, sizeof(text), "%u", index);
        t7_lua_dvar(RECIPE_INDEX_SIGNAL, text);
    }

    if (wait != shown_wait)
    {
        shown_wait = wait;
        snprintf(text, sizeof(text), "%u", wait);
        t7_lua_dvar(RECIPE_WAIT_SIGNAL, text);
    }
}

static void publish_contracts_clock(uint32_t now)
{
    static int reported = -1;
    char text[16];

    snprintf(text, sizeof(text), "%u", now);

    const bool set = t7_lua_dvar(CONTRACTS_NOW, text);
    const uintptr_t dvar = t7_dvar_find(CONTRACTS_NOW);
    int state = set ? 1 : 0;

    if (dvar && dvar_int(CONTRACTS_NOW) != (int32_t)now)
    {
        *(volatile int32_t*)(dvar + T7_DVAR_CURRENT) = (int32_t)now;
        state = dvar_int(CONTRACTS_NOW) == (int32_t)now ? 2 : 3;
    }

    if (state != reported)
    {
        reported = state;
    }
}

static void publish_waits(uint32_t controller)
{
    static uint32_t epoch = 0;
    static uint32_t shown[CONTROLLERS][2] = { { 0xFFFFFFFFu, 0xFFFFFFFFu }, { 0xFFFFFFFFu, 0xFFFFFFFFu } };
    static const char* const NAMES[2][2] = { { "codx_six_wait", "codx_daily_wait" }, { "codx_six_wait_p1", "codx_daily_wait_p1" } };

    economy_t& econ = g_econ[controller];

    if (!econ.loaded)
        econ_load(controller);

    const uint32_t now = game_now();
    char text[16];

    if (controller == 0 && now != epoch)
    {
        epoch = now;
        snprintf(text, sizeof(text), "%u", now);
        t7_lua_dvar(EPOCH_SIGNAL, text);
        publish_contracts_clock(now);

        const uint32_t period = now / BRIBE_SECONDS;

        snprintf(text, sizeof(text), "%d", bribe_pick(period));
        t7_lua_dvar(BRIBE_SIGNAL, text);
        snprintf(text, sizeof(text), "%u", (period + 1) * BRIBE_SECONDS - now);
        t7_lua_dvar(BRIBE_WAIT_SIGNAL, text);

        publish_recipe_clock(now);

        snprintf(text, sizeof(text), "%u", now / RECIPE_DAY_SECONDS);
        t7_lua_dvar(DAY_SIGNAL, text);
    }

    const uint32_t waits[2] = { bundle_wait(econ.six_pack, now, bundle_cooldown(0)), bundle_wait(econ.daily_double, now, bundle_cooldown(1)) };

    for (int bundle = 0; bundle < 2; ++bundle)
    {
        if (waits[bundle] == shown[controller][bundle])
            continue;

        shown[controller][bundle] = waits[bundle];
        snprintf(text, sizeof(text), "%u", waits[bundle]);
        t7_lua_dvar(NAMES[controller][bundle], text);
    }
}

static bool local_blackjack(uint32_t controller, int32_t sku)
{
    economy_t& econ = g_econ[controller];
    int32_t cost = dvar_int("blackjack_contract_ck_cost");
    int32_t* const result = (int32_t*)(inventory_block(controller) + INV_PURCHASE_RESULT);

    if (cost <= 0)
        cost = BLACKJACK_KEY_COST;

    if (econ.keys < cost || econ_add(controller, (uint32_t)sku, 1) <= 0)
    {
        *result = PURCHASE_FAILURE;
        log_info("loot", "Mercenary Contract declined, it costs %d Cryptokeys and you have %d.", cost, econ.keys);
        return true;
    }

    ++econ.revision;
    econ_save(controller);
    bundle_changed(controller, (uint32_t)sku);
    ((set_currency_t)(g_base + t7_addr::loot::Inventory_SetCurrency))(controller, CURRENCY_KEYS, (uint64_t)(int64_t)econ.keys);
    *result = PURCHASE_SUCCESS;
    log_info("loot", "Player %u bought a Mercenary Contract, %d Cryptokeys left.", controller + 1, econ.keys);

    return true;
}

struct distill_pack_t
{
    const char* name;
    int32_t     vial_sku;
    int32_t     quantity;
    int32_t     vial_cost;
};

static const distill_pack_t DISTILL_PACK_TABLE[DISTILL_PACKS] = {
    { "x3", 99041, 30, 3 },
    { "x6", 99045, 60, 6 },
    { "x9", 99049, 90, 9 },
};

static int32_t distill_pack_value(const distill_pack_t& pack, const char* suffix, int32_t fallback)
{
    char name[96];

    snprintf(name, sizeof(name), "loot_distill_paid_%s_%s", pack.name, suffix);

    return dvar_or(name, fallback);
}

static bool local_distill(uint32_t controller, int32_t sku)
{
    economy_t& econ = g_econ[controller];
    const int32_t free_sku = dvar_or("loot_distill_free_sku", DISTILL_FREE_SKU);
    int pack = -1;

    for (int i = 0; i < DISTILL_PACKS; ++i)
        if (sku == distill_pack_value(DISTILL_PACK_TABLE[i], "vial_sku", DISTILL_PACK_TABLE[i].vial_sku))
            pack = i;

    if (!sku || (sku != free_sku && pack < 0))
        return false;

    int32_t* const result = (int32_t*)(inventory_block(controller) + INV_PURCHASE_RESULT);
    const uint32_t balance = (uint32_t)(sku == free_sku ? dvar_or("loot_distill_free_balance_id", DISTILL_FREE_BALANCE) : dvar_or("loot_distill_paid_balance_id", DISTILL_PAID_BALANCE));

    if (sku == free_sku)
    {
        ++econ.revision;
        econ_save(controller);
        bundle_changed(controller, balance);
        *result = PURCHASE_SUCCESS;

        return true;
    }

    const distill_pack_t& chosen = DISTILL_PACK_TABLE[pack];
    const int32_t cost = distill_pack_value(chosen, "vialCost", chosen.vial_cost);
    const int32_t quantity = distill_pack_value(chosen, "quantity", chosen.quantity);

    if (econ.vials < cost)
    {
        *result = PURCHASE_FAILURE;
        log_info("loot", "Distills declined, they cost %d Liquid Divinium and you have %d.", cost, econ.vials);
        return true;
    }

    ++econ.revision;
    econ_save(controller);
    bundle_changed(controller, balance);
    ((set_currency_t)(g_base + t7_addr::loot::Inventory_SetCurrency))(controller, CURRENCY_VIALS, (uint64_t)(int64_t)econ.vials);
    *result = PURCHASE_SUCCESS;
    log_info("loot", "Player %u bought %d Distills, %d Liquid Divinium left.", controller + 1, quantity, econ.vials);

    return true;
}

static bool local_bundle(uint32_t controller, int32_t sku, int32_t currency)
{
    economy_t& econ = g_econ[controller];

    if (!econ.loaded)
        econ_load(controller);

    const int32_t blackjack = dvar_int("blackjack_contract_dwid");

    if (sku && (sku == blackjack || (!blackjack && sku == BLACKJACK_SKU_FALLBACK)))
        return local_blackjack(controller, sku);

    if (local_distill(controller, sku))
        return true;

    const int32_t six_sku = dvar_int("loot_sixPack_crate_dwid");
    const int32_t double_sku = dvar_int("loot_dailyDouble_dwid");
    const int32_t six_drop = dvar_int("loot_sixPack_drop_id");
    const int32_t double_drop = dvar_int("loot_dailyDouble_drop_id");

    int bundle = -1;

    if (sku && sku == six_sku)
        bundle = 0;
    else if (sku && sku == double_sku)
        bundle = 1;

    if (bundle < 0)
        return false;

    const int32_t drop = bundle == 0 ? six_drop : double_drop;
    const int32_t grant = bundle == 0 ? SIX_PACK_DROPS : DAILY_DOUBLE_DROPS;
    const bool keys = currency == (int32_t)CURRENCY_KEYS;
    int32_t* const result = (int32_t*)(inventory_block(controller) + INV_PURCHASE_RESULT);

    const uint32_t now = game_now();

    const uint32_t remaining = bundle_wait(bundle == 0 ? econ.six_pack : econ.daily_double, now, bundle_cooldown(bundle));

    if (remaining)
    {
        *result = PURCHASE_FAILURE;
        log_info("loot", "%s was already bought today.", bundle == 0 ? "Six Pack" : "Daily Double");
        return true;
    }

    if (drop <= 0 || (keys && econ.keys < BUNDLE_KEY_COST) || econ_add(controller, (uint32_t)drop, grant) <= 0)
    {
        *result = PURCHASE_FAILURE;
        log_info("loot", "%s declined, it costs %d Cryptokeys and you have %d.", bundle == 0 ? "Six Pack" : "Daily Double", BUNDLE_KEY_COST, econ.keys);
        return true;
    }

    if (bundle == 0)
        econ.six_pack = now;
    else
        econ.daily_double = now;

    ++econ.revision;
    econ_save(controller);
    bundle_changed(controller, (uint32_t)drop);

    if (keys)
        ((set_currency_t)(g_base + t7_addr::loot::Inventory_SetCurrency))(controller, CURRENCY_KEYS, (uint64_t)(int64_t)econ.keys);

    *result = PURCHASE_SUCCESS;
    log_info("loot", "Player %u bought the %s, %d Cryptokeys left.", controller + 1, bundle == 0 ? "Six Pack" : "Daily Double", econ.keys);

    return true;
}

static uint64_t PurchaseSku_d(uint64_t controller, uint64_t skus, uint64_t count, uint64_t quantities, uint64_t currency, uint64_t flag, uint64_t a7, uint64_t a8)
{
    const uint32_t c = (uint32_t)controller;

    if (c < CONTROLLERS && skus && count >= 1 && local_bundle(c, *(const int32_t*)(uintptr_t)skus, (int32_t)currency))
        return 1;

    return ((purchase_sku_t)PurchaseSku_s)(controller, skus, count, quantities, currency, flag, a7, a8);
}

static uint64_t Loot_Consume_d(uint64_t controller, uint64_t ids, uint64_t counts, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const uint32_t c = (uint32_t)controller;

    if (c >= CONTROLLERS || !ids || !counts)
        return ((hook_passthrough_t)Loot_Consume_s)(controller, ids, counts, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    const uint32_t id = *(const uint32_t*)(uintptr_t)ids;
    const int32_t used = *(const int32_t*)(uintptr_t)counts;

    if (!id || used <= 0)
        return 0;

    if (t7_unlock_loot_zm((uint32_t)c) || free_gum(id))
        return 0;

    if (!g_econ[c].loaded)
        econ_load(c);

    const int32_t left = econ_find(c, id) ? econ_add(c, id, -used) : 0;

    ++g_econ[c].revision;
    econ_save(c);

    if (*(const int32_t*)(inventory_block(c) + INV_ITEM_STATE) == 4)
    {
        ((set_item_t)(g_base + t7_addr::loot::Inventory_SetItem))(c, id, (uint64_t)left, 0, 0, 0);
        g_view_key[c] = view_key(c);
    }

    return 0;
}

static uint64_t SpendZMVials_d(uint64_t state, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const int32_t controller = lua_number(state, 0);

    if (controller >= 0 && controller < CONTROLLERS)
        g_spend[controller] = lua_number(state, 1);

    return ((hook_passthrough_t)SpendZMVials_s)(state, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

static void apply_currency_request(uint32_t controller, const char* base, int32_t maximum, int32_t economy_t::* field, const char* label)
{
    char name[32];

    t7_dvar_player_name(name, sizeof(name), base, controller);

    const char* const text = t7_dvar_text(name);

    if (!text || !text[0])
        return;

    const long wanted = strtol(text, nullptr, 10);

    if (wanted < 0)
        return;

    t7_lua_dvar(name, "-1");

    economy_t& econ = g_econ[controller];

    if (!econ.loaded)
        econ_load(controller);

    econ.*field = wanted > maximum ? maximum : (int32_t)wanted;
    ++econ.revision;
    econ_save(controller);
    log_info("loot", "Player %u %s set to %d.", controller + 1, label, econ.*field);
}

static void apply_key_gain(uint32_t controller)
{
    char name[32];

    t7_dvar_player_name(name, sizeof(name), KEYS_ADD, controller);

    const char* const text = t7_dvar_text(name);

    if (!text || !text[0])
        return;

    const long gained = strtol(text, nullptr, 10);

    if (gained <= 0)
        return;

    t7_lua_dvar(name, "-1");

    economy_t& econ = g_econ[controller];

    if (!econ.loaded)
        econ_load(controller);

    const uintptr_t inventory = inventory_block(controller);

    if (*(const int32_t*)(inventory + INV_CURRENCY_STATE) == 3)
        ((set_currency_t)(g_base + t7_addr::loot::Inventory_SetCurrency))(controller, CURRENCY_LOOT_XP, 0);
}

static void apply_distill_request(uint32_t controller)
{
    char name[32];

    t7_dvar_player_name(name, sizeof(name), DISTILLS_REQUEST, controller);

    const char* const text = t7_dvar_text(name);

    if (!text || !text[0])
        return;

    const long wanted = strtol(text, nullptr, 10);

    if (wanted < 0)
        return;

    t7_lua_dvar(name, "-1");

    economy_t& econ = g_econ[controller];

    if (!econ.loaded)
        econ_load(controller);

    const uint32_t free_balance = (uint32_t)dvar_or("loot_distill_free_balance_id", DISTILL_FREE_BALANCE);
    const uint32_t paid_balance = (uint32_t)dvar_or("loot_distill_paid_balance_id", DISTILL_PAID_BALANCE);
    const int32_t target = wanted > MAX_DISTILLS ? MAX_DISTILLS : (int32_t)wanted;

    econ_add(controller, free_balance, -econ_quantity(controller, free_balance));
    econ_add(controller, paid_balance, target - econ_quantity(controller, paid_balance));
    ++econ.revision;
    econ_save(controller);
    log_info("loot", "Player %u Distills set to %d.", controller + 1, econ_quantity(controller, paid_balance));
}

static int32_t distill_total(uint32_t controller)
{
    return econ_quantity(controller, (uint32_t)dvar_or("loot_distill_free_balance_id", DISTILL_FREE_BALANCE)) +
           econ_quantity(controller, (uint32_t)dvar_or("loot_distill_paid_balance_id", DISTILL_PAID_BALANCE));
}

static void publish_currency(uint32_t controller, const char* base, int32_t value, int32_t& sent)
{
    if (value == sent)
        return;

    char name[32];
    char text[16];

    t7_dvar_player_name(name, sizeof(name), base, controller);

    snprintf(text, sizeof(text), "%d", value);

    if (t7_lua_dvar(name, text))
        sent = value;
}

static void apply_currency_requests(uint32_t controller)
{
    apply_currency_request(controller, KEYS_REQUEST, MAX_KEYS, &economy_t::keys, "Cryptokeys");
    apply_currency_request(controller, VIALS_REQUEST, MAX_VIALS, &economy_t::vials, "Liquid Divinium");
    apply_distill_request(controller);
    apply_key_gain(controller);

    const economy_t& econ = g_econ[controller];

    if (econ.loaded)
    {
        publish_currency(controller, KEYS_NOW, econ.keys, g_shown_keys[controller]);
        publish_currency(controller, VIALS_NOW, econ.vials, g_shown_vials[controller]);
        publish_currency(controller, DISTILLS_NOW, distill_total(controller), g_shown_distills[controller]);
    }
}

void t7_loot_pump(uint32_t controller)
{
    if (!g_base || controller >= CONTROLLERS)
        return;

    if (controller == 0 && (g_ticks[controller] % SYNC_EVERY) == 0)
    {
        t7_loot_tables_prefetch();

        if (t7_cmd::on_frontend())
            t7_lui_prefetch_kept();
    }

    if ((g_ticks[controller] % KEYS_POLL_EVERY) == 0)
        apply_currency_requests(controller);

    serve_loot(controller);
    publish_waits(controller);

    if ((g_ticks[controller]++ % SYNC_EVERY) == 0)
        sync_loot(controller);
}

bool t7_loot_install()
{
    g_base = (uintptr_t)get_base_address();

    int hooked = 0;

    hooked += HOOK(SpendZMVials, g_base + t7_addr::loot::SpendZMVials) ? 1 : 0;
    hooked += HOOK(Loot_Consume, g_base + t7_addr::loot::Loot_Consume) ? 1 : 0;
    hooked += HOOK(Loot_Request, g_base + t7_addr::loot::Loot_Request) ? 1 : 0;
    hooked += HOOK(BuyLootCrate, g_base + t7_addr::loot::BuyLootCrate) ? 1 : 0;
    hooked += HOOK(PurchaseSku, g_base + t7_addr::loot::PurchaseSku) ? 1 : 0;

    if (!t7_loot_tables_install())
        log_warning("loot", "Loot menus may be empty in a match, a hook failed.");

    if (hooked != 5)
        log_warning("loot", "Supply drops and GobbleGums may not work, a hook failed.");

    return hooked == 5;
}

bool t7_loot_gum(uint32_t controller, const char* name, bool* consumable, int32_t* quantity)
{
    if (!name || !name[0] || controller >= (uint32_t)CONTROLLERS)
        return false;

    const uint32_t id = ((item_id_t)(g_base + t7_addr::loot::Inventory_ItemId))(name);
    const int row = id ? find_zm(id) : -1;

    if (row < 0 || !g_rarity_known)
        return false;

    if (consumable)
        *consumable = g_zm_rows[row].rarity != RARITY_CLASSIC;

    if (quantity)
        *quantity = view_quantity(controller, id);

    return true;
}
