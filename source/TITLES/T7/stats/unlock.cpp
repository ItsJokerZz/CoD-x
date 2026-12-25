#include "TITLES/T7/includes.hpp"

enum unlock_kind_t
{
    UNLOCK_PURCHASES,
    UNLOCK_CLASS_SLOTS,
    UNLOCK_OUTFITS,
    UNLOCK_ATTACHMENTS_CP,
    UNLOCK_ATTACHMENTS_MP,
    UNLOCK_ATTACHMENTS_ZM,
    UNLOCK_CAMOS_CP,
    UNLOCK_CAMOS_MP,
    UNLOCK_CAMOS_ZM,
    UNLOCK_RETICLES_CP,
    UNLOCK_RETICLES_MP,
    UNLOCK_RETICLES_ZM,
    UNLOCK_CARDS_CP,
    UNLOCK_CARDS_MP,
    UNLOCK_CARDS_ZM,
    UNLOCK_LOOT_MP,
    UNLOCK_LOOT_ZM,
    UNLOCK_COUNT
};

struct toggle_t
{
    const char* name;
    const char* saved;
};

static const toggle_t TOGGLES[UNLOCK_COUNT] = {
    { "purchases", "cg_unlockall_purchases" },
    { "slots", "cg_unlockall_cac_slots" },
    { "outfits", "cg_unlockall_specialists_outfits" },

    { "attachments_cp", "cg_unlockall_attachments_cp" },
    { "attachments_mp", "cg_unlockall_attachments_mp" },
    { "attachments_zm", "cg_unlockall_attachments_zm" },

    { "camos_cp", "cg_unlockall_camos_cp" },
    { "camos_mp", "cg_unlockall_camos_mp" },
    { "camos_zm", "cg_unlockall_camos_zm" },

    { "reticles_cp", "cg_unlockall_reticles_cp" },
    { "reticles_mp", "cg_unlockall_reticles_mp" },
    { "reticles_zm", "cg_unlockall_reticles_zm" },

    { "cards_cp", "cg_unlockall_calling_cards_cp" },
    { "cards_mp", "cg_unlockall_calling_cards_mp" },
    { "cards_zm", "cg_unlockall_calling_cards_zm" },

    { "loot_mp", "cg_unlockall_loot_mp" },
    { "loot_zm", "cg_unlockall_loot_zm" }
};

static constexpr int MODES_COUNT = 3;
static constexpr int MODE_FALLBACK = 1;
static constexpr size_t RETICLE_PREFIX = 7;

static constexpr int USERS = LOCAL_PLAYERS;
static constexpr size_t CONFIG_PATH = 256;
static constexpr size_t LINE_MAX_LENGTH = 96;
static constexpr size_t NAME_MAX_LENGTH = 64;
static constexpr int32_t INCENTIVE_UNAVAILABLE = 29;
static constexpr uint64_t CLASS_COUNT_ALL = 10;
static constexpr uint64_t CLASS_COUNT_BASE = 5;
static constexpr int HOOKS_TOTAL = 8;
static constexpr int READY_ENTRIES = 10;
static constexpr size_t READY_STRIDE = 48;
static constexpr size_t READY_CONTROLLER_SPAN = 0x8458;
static constexpr size_t READY_SLOT_FIRST = 0x10;
static constexpr size_t READY_SLOT_STRIDE = 0x210;
static constexpr size_t READY_SLOT_INSTANCE = 8;
static constexpr size_t READY_SLOT_STATE = 0x40;
static constexpr int READY_SLOTS = 64;
static constexpr uint32_t ITEMS_TRACKED = 256;
static constexpr size_t ITEM_MODE_STRIDE = 79216;
static constexpr size_t ITEM_STRIDE = 216;
static constexpr size_t ITEM_LEVEL = 24;
static constexpr size_t ITEM_PRESTIGE = 25;
static constexpr size_t ITEM_FLAGS = 27;
static constexpr size_t ITEM_RANKS = 48;
static constexpr size_t RANK_ROW = 12;
static constexpr size_t RANK_VALUE = 7;
static constexpr size_t RANK_ITEM = 8;
static constexpr int RANK_ROWS_MAX = 256;
static constexpr size_t USER_XUID = 0;
static constexpr size_t USER_LIVE_STATE = 48;
static constexpr size_t SLOT_OWNER = 0;
static constexpr uint32_t SLOT_LOADED = 1;
static constexpr int FRAMES_PER_SYNC = 15;
static constexpr size_t CODE_FIX_BYTES = 8;
static constexpr size_t OPTION_STRIDE = 112;
static constexpr size_t OPTION_REF = 24;
static constexpr size_t OPTION_FILTER = 72;
static constexpr size_t OPTION_VALID = 104;
static constexpr int OPTION_GROUPS = 7;
static constexpr size_t OPTION_NAME_MAX = 28;
static constexpr int CODE_FIX_EVERY = 120;
static constexpr char FREE_CAMO_REF[] = "camo_zm_lucid";
static constexpr char HELD_BACK_REF[] = "camo_loot_contract_crystals";
static constexpr char HELD_BACK_KEY[] = "MPUI_CAMO_LOOT_CONTRACT_CRYSTALS";
static constexpr size_t OPTION_NAME_KEY = 16;
static constexpr int OPTIONS_MAX = 512;
static constexpr int LOCALIZE_ASSET = 22;
static constexpr int DUPLICATE_ATTEMPTS = 400;
static constexpr char EASTER_EGG_DVAR[] = "all_ee_completed";
static constexpr char REQUEST_PREFIX[] = "codx_set_";
static constexpr size_t TOGGLE_PREFIX = 13;

static volatile bool g_on[USERS][UNLOCK_COUNT] = {};
static bool g_loaded[USERS] = {};
static int g_frames = 0;

static bool enabled(uint32_t controller, int toggle)
{
    return g_on[controller < (uint32_t)USERS ? controller : 0][toggle];
}

static int current_mode()
{
    const uint32_t mode = *(const uint32_t*)((uintptr_t)get_base_address() + t7_addr::client::sessionModes) & 0xF;

    return mode < (uint32_t)MODES_COUNT ? (int)mode : MODE_FALLBACK;
}

static bool enabled_for_mode(uint32_t controller, int first, uint32_t mode)
{
    const int resolved = mode < (uint32_t)MODES_COUNT ? (int)mode : current_mode();

    return enabled(controller, first + (MODES_COUNT - 1 - resolved));
}

static bool enabled_in_mode(uint32_t controller, int first)
{
    return enabled_for_mode(controller, first, (uint32_t)current_mode());
}

static constexpr int CARD_IDS = 800;
static constexpr int CARD_NIBBLES = CARD_IDS / 4;
static const char* const CARD_DVARS[MODES_COUNT] = { "codx_cards_cp", "codx_cards_mp", "codx_cards_zm" };

static bool g_card_ids[MODES_COUNT][CARD_IDS] = {};
static bool g_card_known[MODES_COUNT] = {};
static char g_card_text[MODES_COUNT][CARD_NIBBLES + 1] = {};

static int current_tag()
{
    return MODES_COUNT - 1 - current_mode();
}

static bool card_open(uint32_t controller, int32_t id)
{
    for (int tag = 0; tag < MODES_COUNT; ++tag)
    {
        if (!enabled(controller, UNLOCK_CARDS_CP + tag))
            continue;

        if (!g_card_known[tag])
        {
            if (tag == current_tag())
                return true;

            continue;
        }

        if (id >= 0 && id < CARD_IDS && g_card_ids[tag][id])
            return true;
    }

    return false;
}

static bool incentive_open(uint32_t controller, int32_t incentive)
{
    const uint32_t modes = t7_emblem_incentive_modes(incentive);

    for (int tag = 0; tag < MODES_COUNT; ++tag)
    {
        if (!enabled(controller, UNLOCK_CARDS_CP + tag))
            continue;

        if (!g_card_known[tag])
        {
            if (tag == current_tag() && t7_emblem_incentive_is_card(incentive))
                return true;

            continue;
        }

        if ((modes >> tag) & 1)
            return true;
    }

    return false;
}

static uint32_t lua_controller(uint64_t state)
{
    const uint64_t at = *(const uint64_t*)(state + LUA_STATE_BASE);

    if (at >= *(const uint64_t*)(state + LUA_STATE_TOP) || (*(const uint32_t*)at & 0xF) != LUA_NUMBER)
        return 0;

    const float value = *(const float*)(at + 8);

    return value >= 0.0f && value < (float)USERS ? (uint32_t)value : 0;
}

static int lua_number_argument(uint64_t state, int index)
{
    const uint64_t base = *(const uint64_t*)(state + LUA_STATE_BASE);
    const uint64_t top = *(const uint64_t*)(state + LUA_STATE_TOP);
    const uint64_t at = base + (uint64_t)index * 16;

    if (at >= top || (*(const uint32_t*)at & 0xF) != LUA_NUMBER)
        return -1;

    const float value = *(const float*)(at + 8);

    return value >= 0.0f ? (int)value : -1;
}

static void* IsItemPurchased_s = nullptr;
static void* GetGunCurrentRank_s = nullptr;
static void* IsItemAttachmentLocked_s = nullptr;
static void* IsAttachmentSlotLocked_s = nullptr;
static void* ItemOptionLocked_s = nullptr;
static void* EmblemBackgroundIsLocked_s = nullptr;
static void* IncentiveGranted_s = nullptr;
static void* CharacterCustomizationItemLocked_s = nullptr;
static void* GetCustomClassCount_s = nullptr;
static void* IsItemLocked_s = nullptr;
static void* IsItemLockedNative_s = nullptr;
static void* IsItemAttachmentLockedNative_s = nullptr;
static void* IsItemOptionLockedNative_s = nullptr;
static void* GetItemOptionLockedNative_s = nullptr;
static void* IsEmblemBackgroundLockedNative_s = nullptr;
static void* IsCharacterCustomizationItemLockedNative_s = nullptr;
static void* IsItemPurchasedNative_s = nullptr;
static void* GetCustomClassCountNative_s = nullptr;
static void* IsWeaponOptionLockedEntitlementNative_s = nullptr;
static void* HasEntitlementNative_s = nullptr;
static void* HasEntitlementByOwnershipNative_s = nullptr;
static void* EntitlementExistsNative_s = nullptr;
static volatile int g_answer = -1;
static volatile int g_purchased_answer = -1;
static volatile int g_attachment_answer = -1;
static volatile int g_option_last = -1;
static volatile int g_option_any = -1;
static volatile int g_incentive_answer = -1;
static volatile int g_customization_answer = -1;
static volatile int g_class_answer = -1;

static uintptr_t slot_block(uint32_t controller)
{
    return (uintptr_t)get_base_address() + t7_addr::unlock::StorageSlots + (size_t)controller * READY_CONTROLLER_SPAN;
}

static bool signed_in_user(uint32_t controller, uint64_t* xuid, uint32_t* state)
{
    const uintptr_t table = (uintptr_t)get_base_address() + t7_addr::account::platformUsers;

    if (controller >= (uint32_t)USERS || !readable(table, USERS * sizeof(uintptr_t)))
        return false;

    const uintptr_t user = ((const uintptr_t*)table)[controller];

    if (!user || !readable(user, USER_LIVE_STATE + sizeof(uint32_t)))
        return false;

    *xuid = *(const uint64_t*)(user + USER_XUID);
    *state = *(const uint32_t*)(user + USER_LIVE_STATE);

    return true;
}

static int slot_state_of(uint32_t controller, uint32_t type)
{
    const uintptr_t slots = slot_block(controller) + READY_SLOT_FIRST;

    for (int slot = 0; slot < READY_SLOTS; ++slot)
    {
        const uintptr_t at = slots + (size_t)slot * READY_SLOT_STRIDE;
        const uintptr_t descriptor = *(const uintptr_t*)at;

        if (descriptor && *(const uint32_t*)descriptor == type && *(const uint32_t*)(at + READY_SLOT_INSTANCE) == 0)
            return (int)*(const uint32_t*)(at + READY_SLOT_STATE);
    }

    return -1;
}

static bool any_stats_loaded(uint32_t controller)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (int i = 0; i < READY_ENTRIES; ++i)
    {
        const uint32_t type = *(const uint32_t*)(base + t7_addr::unlock::StatsReadyTable + (size_t)i * READY_STRIDE);

        if (slot_state_of(controller, type) == (int)SLOT_LOADED)
            return true;
    }

    return false;
}

static void align_slot_owner(uint32_t controller)
{
    uint64_t xuid = 0;
    uint32_t state = 0;

    if (!signed_in_user(controller, &xuid, &state) || !xuid || state == 0 || !any_stats_loaded(controller))
        return;

    uint64_t* const owner = (uint64_t*)(slot_block(controller) + SLOT_OWNER);

    if (*owner == xuid)
        return;

    *owner = xuid;
}

struct code_fix_t
{
    uint64_t offset;
    size_t size;
    uint8_t changed[CODE_FIX_BYTES];
    uint8_t stock[CODE_FIX_BYTES];
};

static const code_fix_t CODE_FIXES[] = {
    { 0xE6119B, 3, { 0x31, 0xC0, 0x90 }, { 0x0F, 0xB6, 0xC0 } },
    { 0xE64260, 3, { 0x31, 0xC0, 0x90 }, { 0x0F, 0x95, 0xC0 } },
    { 0xE64267, 3, { 0xFF, 0xC0, 0x90 }, { 0x0F, 0xB6, 0xC0 } },
    { 0xE69BC0, 7, { 0xE9, 0x63, 0x5A, 0x41, 0x00, 0x90, 0x90 }, { 0x49, 0x8B, 0x47, 0x48, 0x0F, 0xB6, 0xCB } },
    { 0xE6D19A, 1, { 0x00 }, { 0x01 } },
    { 0xE6D1B1, 1, { 0x00 }, { 0x01 } },
    { 0xE6D1D1, 3, { 0x31, 0xDB, 0x90 }, { 0x0F, 0xB6, 0xD8 } },
    { 0xE6D99C, 3, { 0x31, 0xC0, 0x90 }, { 0x0F, 0xB6, 0xC0 } },
    { 0xE6DE2A, 3, { 0x31, 0xC0, 0x90 }, { 0x0F, 0xB6, 0xC0 } },
    { 0xE7AD6E, 3, { 0x31, 0xC0, 0x90 }, { 0x0F, 0xB6, 0xC0 } },
    { 0x1159A99, 1, { 0x0A }, { 0x05 } },
    { 0x1159A9F, 3, { 0x90, 0x90, 0x90 }, { 0x45, 0x31, 0xE4 } },
    { 0x1159ABB, 1, { 0x0A }, { 0x05 } },
    { 0x1159AE0, 1, { 0x0A }, { 0x05 } },
    { 0x1159BF3, 4, { 0x90, 0x90, 0x90, 0x90 }, { 0x41, 0x83, 0xFD, 0x0B } },
    { 0x1159BFC, 4, { 0x90, 0x90, 0x90, 0x90 }, { 0x41, 0x0F, 0x4C, 0xC5 } },
    { 0x115AA5C, 2, { 0xB0, 0x01 }, { 0x88, 0xD8 } },
    { 0x115D644, 2, { 0x30, 0xC0 }, { 0x88, 0xD8 } },
    { 0xA977A1, 8, { 0x90, 0x90, 0x41, 0xBE, 0xFF, 0x00, 0x00, 0x00 }, { 0x75, 0x06, 0x44, 0x0F, 0xB6, 0x74, 0x03, 0x25 } },
    { 0xCED40E, 5, { 0xE9, 0xAD, 0x21, 0x59, 0x00 }, { 0xE8, 0xAD, 0xB8, 0x2C, 0x00 } },
    { 0xDDC38C, 4, { 0xEB, 0x38, 0x90, 0x90 }, { 0x49, 0x8B, 0x47, 0x48 } },
    { 0xDDC3D1, 5, { 0xE9, 0x3A, 0x32, 0x4A, 0x00 }, { 0xC5, 0xFA, 0x11, 0x40, 0x08 } },
    { 0xDECBE2, 5, { 0xE9, 0x53, 0x2A, 0x49, 0x00 }, { 0x0F, 0xB6, 0xC0, 0x89, 0x41 } },
    { 0xDECCC2, 5, { 0xE9, 0x83, 0x29, 0x49, 0x00 }, { 0x0F, 0xB6, 0xC0, 0x89, 0x41 } },
    { 0xDECDD3, 5, { 0x31, 0xDB, 0x90, 0x90, 0x90 }, { 0x0F, 0x95, 0xC3, 0x20, 0xC3 } },
    { 0xDECDDC, 5, { 0xFF, 0xC3, 0x90, 0x89, 0x58 }, { 0x0F, 0xB6, 0xCB, 0x89, 0x48 } },
    { 0xE136E5, 5, { 0xE9, 0x70, 0xBF, 0x46, 0x00 }, { 0x45, 0x31, 0xFF, 0x49, 0x8B } },
    { 0xED13EF, 5, { 0xE9, 0x6C, 0xE2, 0x3A, 0x00 }, { 0x4C, 0x8D, 0x3D, 0x7A, 0xDE } },
    { 0x115DCBD, 2, { 0x30, 0xC0 }, { 0x88, 0xD8 } },
    { 0xEFD2D3, 1, { 0x01 }, { 0x00 } }
};

static void restore_code()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (const code_fix_t& fix : CODE_FIXES)
    {
        const uintptr_t at = base + fix.offset;

        if (!readable(at, fix.size) || memcmp((const void*)at, fix.changed, fix.size) != 0)
            continue;

        patch_code(at, fix.stock, fix.size);
    }
}

static uint32_t option_count();
static uintptr_t option_entry(uint32_t option);
static const char* option_text(uintptr_t entry, size_t offset);

static constexpr uintptr_t TOKEN_LIMIT = 0xB8;
static constexpr uint8_t TOKEN_LIMIT_OFF[] = { 0x89, 0xC3, 0x90, 0x90, 0x90 };

static void lift_token_limit()
{
    const uintptr_t at = (uintptr_t)get_base_address() + t7_addr::unlock::ItemUnlockedByPrestigeToken + TOKEN_LIMIT;

    if (memcmp((const void*)at, TOKEN_LIMIT_OFF, sizeof(TOKEN_LIMIT_OFF)))
        patch_code(at, TOKEN_LIMIT_OFF, sizeof(TOKEN_LIMIT_OFF));
}

uint32_t t7_unlock_extras(const char** refs, uint32_t max)
{
    const uint32_t count = option_count();
    uint32_t found = 0;

    for (uint32_t i = 0; i < count && found < max; ++i)
    {
        const uintptr_t entry = option_entry(i);

        if (!entry || strncasecmp(option_text(entry, OPTION_FILTER), "extra", 5) != 0)
            continue;

        const char* const ref = option_text(entry, OPTION_REF);

        if (ref[0] && strncasecmp(ref, "reticle", RETICLE_PREFIX) != 0)
            refs[found++] = ref;
    }

    return found;
}

static uint32_t option_count()
{
    const uint32_t* const counts = (const uint32_t*)((uintptr_t)get_base_address() + t7_addr::unlock::WeaponOptionCounts);
    uint32_t total = 0;

    for (int i = 0; i < OPTION_GROUPS; ++i)
        total += counts[i];

    return total;
}

static uintptr_t option_entry(uint32_t option)
{
    if (option >= option_count())
        return 0;

    const uintptr_t entry = (uintptr_t)get_base_address() + t7_addr::unlock::WeaponOptionTable + (size_t)option * OPTION_STRIDE;

    return *(const uint8_t*)(entry + OPTION_VALID) ? entry : 0;
}

static const char* option_text(uintptr_t entry, size_t offset)
{
    const char* const text = *(const char* const*)(entry + offset);

    return text && readable((uintptr_t)text, OPTION_NAME_MAX) ? text : "";
}

using option_find_asset_t = uint64_t (*)(int type, const char* name, uint64_t allow, uint64_t wait);

static bool g_duplicates_ready = false;
static bool g_duplicate[OPTIONS_MAX] = {};
static int g_duplicate_attempts = 0;

static const char* option_display(uintptr_t entry)
{
    const char* const key = option_text(entry, OPTION_NAME_KEY);

    if (!key[0])
        return nullptr;

    const uint64_t header = ((option_find_asset_t)((uintptr_t)get_base_address() + t7_addr::assets::DB_FindXAssetHeader))(LOCALIZE_ASSET, key, 1, 0);

    if (!header || !readable(header, sizeof(uint64_t)))
        return nullptr;

    const char* const text = *(const char* const*)header;

    return text && readable((uintptr_t)text, 2) ? text : nullptr;
}

static void learn_duplicates()
{
    if (g_duplicates_ready)
        return;

    const uint32_t count = option_count();

    if (!count || count > (uint32_t)OPTIONS_MAX)
        return;

    const char* texts[OPTIONS_MAX] = {};
    uint32_t extras = 0;
    uint32_t resolved = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        const uintptr_t entry = option_entry(i);

        if (!entry || strncasecmp(option_text(entry, OPTION_FILTER), "extra", 5) != 0 || strncasecmp(option_text(entry, OPTION_REF), "camo_", 5) != 0)
            continue;

        ++extras;
        texts[i] = option_display(entry);

        if (texts[i])
            ++resolved;
    }

    if (!extras || (resolved < extras && ++g_duplicate_attempts < DUPLICATE_ATTEMPTS))
        return;

    for (uint32_t i = 0; i < count; ++i)
    {
        if (!texts[i])
            continue;

        for (uint32_t j = 0; j < i; ++j)
        {
            if (texts[j] && !strcmp(texts[i], texts[j]))
            {
                g_duplicate[i] = true;
                break;
            }
        }
    }

    g_duplicates_ready = true;
}

static bool option_held_back(uint32_t controller, uint32_t option)
{
    const uintptr_t entry = option_entry(option);

    if (!entry)
        return false;

    learn_duplicates();

    if (option < (uint32_t)OPTIONS_MAX && g_duplicate[option])
        return true;

    const bool underworld = !strcasecmp(option_text(entry, OPTION_NAME_KEY), HELD_BACK_KEY) || !strcasecmp(option_text(entry, OPTION_REF), HELD_BACK_REF);

    return underworld && !t7_unlock_loot_mp(controller);
}

static bool option_is_reticle(uint32_t option)
{
    const uintptr_t entry = option_entry(option);

    if (!entry)
        return false;

    return strncasecmp(option_text(entry, OPTION_REF), "reticle", RETICLE_PREFIX) == 0;
}

static bool option_is_free(uint32_t controller, uint32_t option)
{
    const uintptr_t entry = option_entry(option);

    if (!entry || option_held_back(controller, option) || option_is_reticle(option))
        return false;

    return strncasecmp(option_text(entry, OPTION_FILTER), "extra", 5) == 0 || strcmp(option_text(entry, OPTION_REF), FREE_CAMO_REF) == 0;
}

static bool option_unlocked(uint32_t controller, uint32_t option, uint32_t mode)
{
    return enabled_for_mode(controller, option_is_reticle(option) ? UNLOCK_RETICLES_CP : UNLOCK_CAMOS_CP, mode);
}

static uint64_t IsItemPurchased_d(HOOK_ARGS)
{
    const uint64_t result = enabled((uint32_t)a2, UNLOCK_PURCHASES) ? 1 : ((hook_passthrough_t)IsItemPurchased_s)(HOOK_FORWARD);

    g_purchased_answer = (result & 0xFF) ? 1 : 0;

    return (uint64_t)g_purchased_answer;
}

static uint64_t IsItemAttachmentLocked_d(HOOK_ARGS)
{
    const uint64_t result = enabled_for_mode((uint32_t)a2, UNLOCK_ATTACHMENTS_CP, (uint32_t)a1) ? 0 : ((hook_passthrough_t)IsItemAttachmentLocked_s)(HOOK_FORWARD);

    g_attachment_answer = (result & 0xFF) ? 1 : 0;

    return (uint64_t)g_attachment_answer;
}

static uint64_t IsAttachmentSlotLocked_d(uint64_t state, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    if (enabled_in_mode(lua_controller(state), UNLOCK_ATTACHMENTS_CP))
    {
        uint32_t* const top = *(uint32_t**)(state + LUA_STATE_TOP);

        top[2] = 0;
        top[0] = 1;
        *(uint64_t*)(state + LUA_STATE_TOP) = (uint64_t)(top + 4);

        return 1;
    }

    return ((hook_passthrough_t)IsAttachmentSlotLocked_s)(state, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

static uint64_t ItemOptionLocked_d(HOOK_ARGS)
{
    const uint64_t result = option_held_back((uint32_t)a2, (uint32_t)a4) ? 1 : option_unlocked((uint32_t)a2, (uint32_t)a4, (uint32_t)a1) || option_is_free((uint32_t)a2, (uint32_t)a4) ? 0 : ((hook_passthrough_t)ItemOptionLocked_s)(HOOK_FORWARD);

    g_option_last = (result & 0xFF) ? 1 : 0;

    if (g_option_last || g_option_any < 0)
        g_option_any = g_option_last;

    return (uint64_t)g_option_last;
}

static uint64_t EmblemBackgroundIsLocked_d(HOOK_ARGS)
{
    if (card_open((uint32_t)a1, (int16_t)a2) || t7_emblem_in_default((int16_t)a2))
        return 0;

    return ((hook_passthrough_t)EmblemBackgroundIsLocked_s)(HOOK_FORWARD);
}

static uint64_t IncentiveGranted_d(HOOK_ARGS)
{
    const uint64_t result = (incentive_open((uint32_t)a1, (int32_t)a2) || t7_emblem_incentive_in_default((int32_t)a2)) && (int32_t)a2 != INCENTIVE_UNAVAILABLE ? 1 : ((hook_passthrough_t)IncentiveGranted_s)(HOOK_FORWARD);

    g_incentive_answer = (result & 0xFF) ? 1 : 0;

    return (uint64_t)g_incentive_answer;
}

static uint64_t CharacterCustomizationItemLocked_d(HOOK_ARGS)
{
    const uint64_t result = enabled((uint32_t)a2, UNLOCK_OUTFITS) ? 0 : ((hook_passthrough_t)CharacterCustomizationItemLocked_s)(HOOK_FORWARD);

    g_customization_answer = (result & 0xFF) ? 1 : 0;

    return (uint64_t)g_customization_answer;
}

static uint64_t GetCustomClassCount_d(HOOK_ARGS)
{
    uint64_t result = enabled((uint32_t)a2, UNLOCK_CLASS_SLOTS) ? CLASS_COUNT_ALL : ((hook_passthrough_t)GetCustomClassCount_s)(HOOK_FORWARD);

    if (result < CLASS_COUNT_ALL)
    {
        const uintptr_t plevel_dvar = t7_dvar_find("codx_plevel");
        const char* const plevel_text = plevel_dvar ? t7_dvar_string(plevel_dvar) : nullptr;
        const int plevel = plevel_text ? atoi(plevel_text) : 0;
        const int slots = (int)CLASS_COUNT_BASE + (plevel > 0 ? plevel : 0);
        const uint64_t earned = (uint64_t)(slots < (int)CLASS_COUNT_ALL ? slots : (int)CLASS_COUNT_ALL);

        if (earned > result)
            result = earned;
    }

    g_class_answer = (int)(uint32_t)result;

    return result;
}

static uint64_t IsItemLocked_d(HOOK_ARGS)
{
    if ((uint32_t)a1 > 2)
    {
        const uint32_t current = *(const uint32_t*)((uintptr_t)get_base_address() + t7_addr::client::sessionModes) & 0xF;

        a1 = current <= 2 ? current : 1;
    }

    uint64_t result = ((hook_passthrough_t)IsItemLocked_s)(HOOK_FORWARD);
    const uint32_t mode = (uint32_t)a1;
    const uint32_t controller = (uint32_t)a2;
    const uint32_t item = (uint32_t)a3;

    if (!(result & 0xFF) && controller < (uint32_t)USERS && mode < 3 && item < ITEMS_TRACKED)
    {
        const uintptr_t base = (uintptr_t)get_base_address();
        const uintptr_t row = base + t7_addr::unlock::ItemTable + (size_t)mode * ITEM_MODE_STRIDE + (size_t)item * ITEM_STRIDE;

        if ((*(const uint8_t*)(row + ITEM_FLAGS) & 4) && (*(const uint8_t*)(row + ITEM_LEVEL) || *(const uint8_t*)(row + ITEM_PRESTIGE)))
        {
            const uintptr_t stats = ((uintptr_t (*)(uint32_t, uint32_t))(base + t7_addr::unlock::ItemStatsFor))(controller, mode);

            if (stats && *(const uintptr_t*)stats)
                result = ((uint8_t (*)(uint32_t, uintptr_t, uint32_t))(base + t7_addr::unlock::ItemLockedByStats))(mode, stats, item);
        }
    }

    if (controller < (uint32_t)USERS && enabled(controller, UNLOCK_PURCHASES))
        result = 0;

    g_answer = (result & 0xFF) ? 1 : 0;

    return (uint64_t)g_answer;
}

struct native_stat_t
{
    const char* label;
    int fixed;
};

enum native_index_t
{
    NATIVE_ITEM_LOCKED,
    NATIVE_ATTACHMENT_LOCKED,
    NATIVE_OPTION_LOCKED,
    NATIVE_OPTION_LOCKED_ONE,
    NATIVE_EMBLEM_LOCKED,
    NATIVE_CUSTOMIZATION_LOCKED,
    NATIVE_PURCHASED,
    NATIVE_CLASS_COUNT
};

static void native_readback(uint64_t state, int answer, native_index_t index)
{
    if (answer < 0)
        return;

    uint32_t* const top = *(uint32_t**)(state + LUA_STATE_TOP);
    const uint32_t tag = top[-4];

    if (tag == LUA_BOOL)
    {
        const uint32_t pushed = top[-2];

        if ((pushed & 0xFF) != (uint32_t)answer)
        {
            top[-2] = (uint32_t)answer;
        }
    }
    else if (tag == LUA_NUMBER)
    {
        float pushed;
        memcpy(&pushed, &top[-2], sizeof(pushed));

        const float wanted = (float)answer;

        if (pushed != wanted)
        {
            memcpy(&top[-2], &wanted, sizeof(wanted));
        }
    }
}

#define NATIVE_ARGS uint64_t state, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7
#define NATIVE_PASS state, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7

static uint64_t answer_true(uint64_t state, uint64_t result)
{
    uint32_t* const top = *(uint32_t**)(state + LUA_STATE_TOP);

    if (top[-4] == LUA_BOOL)
        top[-2] = 1;

    return result;
}

static uint64_t HasEntitlementNative_d(NATIVE_ARGS)
{
    return answer_true(state, ((hook_passthrough_t)HasEntitlementNative_s)(NATIVE_PASS));
}

static uint64_t HasEntitlementByOwnershipNative_d(NATIVE_ARGS)
{
    return answer_true(state, ((hook_passthrough_t)HasEntitlementByOwnershipNative_s)(NATIVE_PASS));
}

static uint64_t EntitlementExistsNative_d(NATIVE_ARGS)
{
    return answer_true(state, ((hook_passthrough_t)EntitlementExistsNative_s)(NATIVE_PASS));
}

static uint64_t IsWeaponOptionLockedEntitlementNative_d(NATIVE_ARGS)
{
    const int option = lua_number_argument(state, 2);
    const uint64_t result = ((hook_passthrough_t)IsWeaponOptionLockedEntitlementNative_s)(NATIVE_PASS);
    uint32_t* const top = *(uint32_t**)(state + LUA_STATE_TOP);

    if (top[-4] == LUA_BOOL && option >= 0)
    {
        const uint32_t controller = lua_controller(state);

        if (option_held_back(controller, (uint32_t)option))
            top[-2] = 1;
        else if (option_is_free(controller, (uint32_t)option))
            top[-2] = 0;
    }

    return result;
}

static uint64_t IsItemLockedNative_d(NATIVE_ARGS)
{
    g_answer = -1;

    const uint64_t result = ((hook_passthrough_t)IsItemLockedNative_s)(NATIVE_PASS);

    native_readback(state, g_answer, NATIVE_ITEM_LOCKED);

    return result;
}

static uint64_t IsItemAttachmentLockedNative_d(NATIVE_ARGS)
{
    g_attachment_answer = -1;

    const uint64_t result = ((hook_passthrough_t)IsItemAttachmentLockedNative_s)(NATIVE_PASS);

    native_readback(state, g_attachment_answer, NATIVE_ATTACHMENT_LOCKED);

    return result;
}

static uint64_t IsItemOptionLockedNative_d(NATIVE_ARGS)
{
    g_option_any = -1;

    const uint64_t result = ((hook_passthrough_t)IsItemOptionLockedNative_s)(NATIVE_PASS);

    native_readback(state, g_option_any, NATIVE_OPTION_LOCKED);

    return result;
}

static uint64_t GetItemOptionLockedNative_d(NATIVE_ARGS)
{
    g_option_last = -1;

    const uint64_t result = ((hook_passthrough_t)GetItemOptionLockedNative_s)(NATIVE_PASS);

    native_readback(state, g_option_last, NATIVE_OPTION_LOCKED_ONE);

    return result;
}

static uint64_t IsEmblemBackgroundLockedNative_d(NATIVE_ARGS)
{
    g_incentive_answer = -1;

    const uint64_t result = ((hook_passthrough_t)IsEmblemBackgroundLockedNative_s)(NATIVE_PASS);
    const int granted = g_incentive_answer;

    native_readback(state, granted < 0 ? -1 : (granted ? 0 : 1), NATIVE_EMBLEM_LOCKED);

    return result;
}

static uint64_t IsCharacterCustomizationItemLockedNative_d(NATIVE_ARGS)
{
    g_customization_answer = -1;

    const uint64_t result = ((hook_passthrough_t)IsCharacterCustomizationItemLockedNative_s)(NATIVE_PASS);

    native_readback(state, g_customization_answer, NATIVE_CUSTOMIZATION_LOCKED);

    return result;
}

static uint64_t IsItemPurchasedNative_d(NATIVE_ARGS)
{
    g_purchased_answer = -1;

    const uint64_t result = ((hook_passthrough_t)IsItemPurchasedNative_s)(NATIVE_PASS);

    native_readback(state, g_purchased_answer, NATIVE_PURCHASED);

    return result;
}

static uint64_t GetCustomClassCountNative_d(NATIVE_ARGS)
{
    g_class_answer = -1;

    const uint64_t result = ((hook_passthrough_t)GetCustomClassCountNative_s)(NATIVE_PASS);

    native_readback(state, g_class_answer, NATIVE_CLASS_COUNT);

    return result;
}

static int count_on(int controller)
{
    int on = 0;

    for (int i = 0; i < UNLOCK_COUNT; ++i)
        if (g_on[controller][i])
            ++on;

    return on;
}

static void toggle_dvar(int controller, int toggle, char* out, size_t size)
{
    t7_dvar_player_name(out, size, TOGGLES[toggle].saved, (uint32_t)controller);
}

static void request_dvar(int controller, int toggle, char* out, size_t size)
{
    char name[64];

    snprintf(name, sizeof(name), "%s%s", REQUEST_PREFIX, TOGGLES[toggle].saved + TOGGLE_PREFIX);
    t7_dvar_player_name(out, size, name, (uint32_t)controller);
}

static bool config_file(int controller, char* path, size_t size)
{
    return t7_user_file(controller, T7_SETTINGS_FILE, path, size);
}

static void restore_toggle(const console_args_t& args, void* user)
{
    const int controller = *(const int*)user;

    if (args.argc < 2)
        return;

    for (int i = 0; i < UNLOCK_COUNT; ++i)
        if (!strcmp(args.argv[0], TOGGLES[i].saved))
            g_on[controller][i] = parse_bool_or(args.argv[1], false);
}

static void load_settings(int controller)
{
    char path[CONFIG_PATH];

    if (config_file(controller, path, sizeof(path)))
        console_config_each(path, restore_toggle, &controller);
}

static int dvar_number(uintptr_t dvar)
{
    const char* text = t7_dvar_string(dvar);

    return text ? atoi(text) : 0;
}

static int request_value(uintptr_t dvar)
{
    const char* text = t7_dvar_string(dvar);

    if (!text || !text[0] || text[1])
        return -1;

    return text[0] == '0' ? 0 : text[0] == '1' ? 1 : -1;
}

static void sync_card_sets()
{
    bool changed = false;

    for (int tag = 0; tag < MODES_COUNT; ++tag)
    {
        const uintptr_t dvar = t7_dvar_find(CARD_DVARS[tag]);

        if (!dvar)
            continue;

        const char* const text = t7_dvar_string(dvar);

        if (!text || strlen(text) != (size_t)CARD_NIBBLES || !strcmp(text, g_card_text[tag]))
            continue;

        memcpy(g_card_text[tag], text, (size_t)CARD_NIBBLES + 1);

        int total = 0;

        for (int nibble = 0; nibble < CARD_NIBBLES; ++nibble)
        {
            const char c = text[nibble];
            const int value = c >= '0' && c <= '9' ? c - '0' : (c >= 'A' && c <= 'F' ? c - 'A' + 10 : (c >= 'a' && c <= 'f' ? c - 'a' + 10 : 0));

            for (int bit = 0; bit < 4; ++bit)
            {
                const bool on = ((value >> bit) & 1) != 0;

                g_card_ids[tag][nibble * 4 + bit] = on;
                total += on ? 1 : 0;
            }
        }

        g_card_known[tag] = total > 0;
        changed = true;
    }

    if (changed)
        t7_emblem_apply_card_sets(&g_card_ids[0][0], CARD_IDS);
}

static void save_settings(int controller);

static void sync_controller(int controller)
{
    bool changed = false;

    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        char name[NAME_MAX_LENGTH];
        char request[NAME_MAX_LENGTH];

        toggle_dvar(controller, i, name, sizeof(name));
        request_dvar(controller, i, request, sizeof(request));

        const uintptr_t asked = t7_dvar_find(request);

        if (!asked)
            t7_dvar_set(request, "-1");
        else
        {
            const int wanted = request_value(asked);

            if (wanted >= 0)
            {
                t7_dvar_set(request, "-1");

                if ((wanted != 0) != g_on[controller][i])
                {
                    g_on[controller][i] = wanted != 0;
                    changed = true;
                    log_info("unlock", "%s turned %s for player %d.", TOGGLES[i].saved, wanted ? "on" : "off", controller + 1);
                }
            }
        }

        const uintptr_t dvar = t7_dvar_find(name);
        const bool shown = g_on[controller][i];
        const bool stale = dvar && (dvar_number(dvar) != 0) != shown;

        if (!dvar || stale)
            t7_dvar_set(name, shown ? "1" : "0");
    }

    if (changed)
        save_settings(controller);
}

static int top_gun_rank(uint32_t mode, uint32_t item)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uintptr_t row = base + t7_addr::unlock::ItemTable + (size_t)mode * ITEM_MODE_STRIDE + (size_t)item * ITEM_STRIDE;

    if (!(*(const uint8_t*)(row + ITEM_FLAGS) & 4))
        return -1;

    uintptr_t rank = *(const uintptr_t*)(row + ITEM_RANKS);

    if (!rank || !readable(rank, RANK_ROW) || *(const uint8_t*)(rank + RANK_ITEM) != item)
        return -1;

    int top = *(const uint8_t*)(rank + RANK_VALUE);

    for (int i = 0; i < RANK_ROWS_MAX && readable(rank + RANK_ROW, RANK_ROW) && *(const uint8_t*)(rank + RANK_ROW + RANK_ITEM) == item; ++i)
    {
        rank += RANK_ROW;
        top = *(const uint8_t*)(rank + RANK_VALUE);
    }

    return top;
}

static uint64_t GetGunCurrentRank_d(HOOK_ARGS)
{
    const uint32_t mode = (uint32_t)a1;
    const uint32_t controller = (uint32_t)a2;
    const uint32_t item = (uint32_t)a3;

    if (controller < (uint32_t)USERS && mode < (uint32_t)MODES_COUNT && item < ITEMS_TRACKED && enabled_for_mode(controller, UNLOCK_ATTACHMENTS_CP, mode))
    {
        const int top = top_gun_rank(mode, item);

        if (top >= 0)
            return (uint64_t)top;
    }

    return ((hook_passthrough_t)GetGunCurrentRank_s)(HOOK_FORWARD);
}

void t7_unlock_frame()
{
    static int code_frames = 0;
    ++code_frames;

    if (code_frames % CODE_FIX_EVERY == 1)
    {
        restore_code();
        lift_token_limit();
    }

    for (int controller = 0; controller < USERS; ++controller)
        align_slot_owner((uint32_t)controller);

    if (++g_frames % FRAMES_PER_SYNC)
        return;

    for (int controller = 0; controller < USERS; ++controller)
    {
        if (!g_loaded[controller])
        {
            if (!t7_user_id(controller))
                continue;

            g_loaded[controller] = true;
            load_settings(controller);

            char path[CONFIG_PATH];

            if (config_file(controller, path, sizeof(path)) && !file_exists(path))
                save_settings(controller);

            log_info("unlock", "Player %d has %d of %d unlocks on.", controller + 1, count_on(controller), (int)UNLOCK_COUNT);
        }

        sync_controller(controller);
    }

    sync_card_sets();

    if (!t7_dvar_find(EASTER_EGG_DVAR))
        t7_dvar_set(EASTER_EGG_DVAR, "0");
}

static void save_settings(int controller)
{
    char path[CONFIG_PATH];

    if (!config_file(controller, path, sizeof(path)))
    {
        log_warning("unlock", "The unlocks of player %d could not be saved.", controller + 1);
        return;
    }

    char text[UNLOCK_COUNT][LINE_MAX_LENGTH];
    const char* keys[UNLOCK_COUNT];
    const char* lines[UNLOCK_COUNT];

    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        snprintf(text[i], sizeof(text[i]), "%s %d", TOGGLES[i].saved, g_on[controller][i] ? 1 : 0);
        keys[i] = TOGGLES[i].saved;
        lines[i] = text[i];
    }

    if (!console_config_set_many_in(path, keys, lines, UNLOCK_COUNT))
        log_warning("unlock", "Couldn't write %s.", path);
}

static bool active(int controller)
{
    return controller == 0 || g_loaded[controller];
}

static void report()
{
    for (int controller = 0; controller < USERS; ++controller)
    {
        if (!active(controller))
            continue;

        char text[640];
        int length = controller == 0 ? snprintf(text, sizeof(text), "unlock:") : snprintf(text, sizeof(text), "unlock p%d:", controller + 1);

        for (int i = 0; i < UNLOCK_COUNT && length > 0 && (size_t)length < sizeof(text); ++i)
            length += snprintf(text + length, sizeof(text) - (size_t)length, " %s %s%s", TOGGLES[i].name, g_on[controller][i] ? "on" : "off", i + 1 < UNLOCK_COUNT ? "," : "");

        log_info("unlock", "%s", text);
    }
}

bool t7_unlock_set_all(int controller, bool on)
{
    if (!active(controller))
        return false;

    for (int i = 0; i < UNLOCK_COUNT; ++i)
        g_on[controller][i] = on;

    save_settings(controller);
    report();
    return true;
}

int t7_unlock_set(int controller, const char* name, const char* value)
{
    for (int i = 0; i < UNLOCK_COUNT; ++i)
    {
        if (strcasecmp(name, TOGGLES[i].name))
            continue;

        if (!active(controller))
            return T7_UNLOCK_NO_USER;

        g_on[controller][i] = value && value[0] ? parse_bool_or(value, g_on[controller][i]) : !g_on[controller][i];
        save_settings(controller);
        report();
        return T7_UNLOCK_DONE;
    }

    return T7_UNLOCK_UNKNOWN;
}

void t7_unlock_report()
{
    report();
}

bool t7_unlock_loot_mp(uint32_t controller)
{
    return enabled(controller, UNLOCK_LOOT_MP);
}

bool t7_unlock_loot_zm(uint32_t controller)
{
    return enabled(controller, UNLOCK_LOOT_ZM);
}

bool t7_unlock_slots(uint32_t controller)
{
    return enabled(controller, UNLOCK_CLASS_SLOTS);
}

bool t7_unlock_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int hooked = 0;

    restore_code();

    hooked += HOOK(IsItemPurchased, base + t7_addr::unlock::IsItemPurchased) ? 1 : 0;
    hooked += HOOK(IsItemAttachmentLocked, base + t7_addr::unlock::IsItemAttachmentLocked) ? 1 : 0;
    hooked += HOOK(IsAttachmentSlotLocked, base + t7_addr::unlock::IsAttachmentSlotLocked) ? 1 : 0;
    hooked += HOOK(ItemOptionLocked, base + t7_addr::unlock::ItemOptionLocked) ? 1 : 0;
    hooked += HOOK(EmblemBackgroundIsLocked, base + t7_addr::unlock::EmblemBackgroundIsLocked) ? 1 : 0;
    hooked += HOOK(IncentiveGranted, base + t7_addr::unlock::IncentiveGranted) ? 1 : 0;
    hooked += HOOK(CharacterCustomizationItemLocked, base + t7_addr::unlock::CharacterCustomizationItemLocked) ? 1 : 0;
    hooked += HOOK(GetCustomClassCount, base + t7_addr::unlock::GetCustomClassCount) ? 1 : 0;

    if (!HOOK(IsItemLocked, base + t7_addr::unlock::IsItemLocked))
        log_warning("unlock", "Some items may stay locked, a hook failed.");

    HOOK(IsItemLockedNative, base + t7_addr::unlock::IsItemLockedNative);
    HOOK(IsItemAttachmentLockedNative, base + t7_addr::unlock::IsItemAttachmentLockedNative);
    HOOK(IsItemOptionLockedNative, base + t7_addr::unlock::IsItemOptionLockedNative);
    HOOK(GetItemOptionLockedNative, base + t7_addr::unlock::GetItemOptionLockedNative);
    HOOK(IsEmblemBackgroundLockedNative, base + t7_addr::unlock::IsEmblemBackgroundLockedNative);
    HOOK(IsCharacterCustomizationItemLockedNative, base + t7_addr::unlock::IsCharacterCustomizationItemLockedNative);
    HOOK(IsItemPurchasedNative, base + t7_addr::unlock::IsItemPurchasedNative);

    if (!HOOK(GetGunCurrentRank, base + t7_addr::unlock::GetGunCurrentRank))
        log_warning("unlock", "Max All Weapons shows the real levels, a hook failed.");

    HOOK(GetCustomClassCountNative, base + t7_addr::unlock::GetCustomClassCountNative);

    HOOK(IsWeaponOptionLockedEntitlementNative, base + t7_addr::unlock::IsWeaponOptionLockedEntitlementNative);
    HOOK(HasEntitlementNative, base + t7_addr::unlock::HasEntitlementNative);
    HOOK(HasEntitlementByOwnershipNative, base + t7_addr::unlock::HasEntitlementByOwnershipNative);
    HOOK(EntitlementExistsNative, base + t7_addr::unlock::EntitlementExistsNative);

    if (hooked != HOOKS_TOTAL)
        log_warning("unlock", "Some unlocks may not work, a hook failed.");

    return hooked == HOOKS_TOTAL;
}
