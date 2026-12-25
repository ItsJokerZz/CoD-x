#include "TITLES/T7/includes.hpp"

EMBED_RODATA(t7_codx_emblem_ps5, "source/data/T7/emblems/codx_ps5.emblem");
EMBED_RODATA(t7_codx_emblem_ps4, "source/data/T7/emblems/codx_ps4.emblem");

using write_layers_t = uint64_t (*)(uintptr_t context, uintptr_t ddl, const void* emblem);
using storage_ddl_t = uintptr_t (*)(int32_t controller, int32_t type, int32_t block);

using cache_entry_t = uint8_t* (*)(uint32_t controller, uint64_t xuid, int type);
using default_card_t = int64_t (*)(const char* category, uint64_t seed);

static constexpr int NATIVES_TOTAL = 7;
static constexpr size_t PROFILE_BYTES = 7236;
static constexpr size_t ENTRY_CREATED = 16;
static constexpr size_t ENTRY_TOUCHED = 20;
static constexpr size_t ENTRY_FLAGS = 24;
static constexpr size_t ENTRY_DATA = 32;
static constexpr size_t ENTRY_BACKGROUND = 7280;
static constexpr uint8_t ENTRY_LOADED = 1;
static constexpr int CACHE_EMBLEM = 1;
static constexpr int CONTROLLERS = LOCAL_PLAYERS;
static constexpr size_t USER_XUID = 0;
static constexpr size_t USER_SIGNIN = 48;
static constexpr uint32_t FILE_MAGIC = 0x50455843;
static constexpr int FRAMES_BEFORE_START = 600;
static constexpr int FRAMES_BETWEEN_CHECKS = 120;
static constexpr size_t BLOCK_STRIDE = 8288;
static constexpr size_t BLOCK_DATA = 28;
static constexpr size_t BLOCK_READY = 8282;
static constexpr int32_t CATEGORIES_MAX = 32;
static constexpr size_t CATEGORY_STRIDE = 16;
static constexpr size_t CATEGORY_NAMES = 1312;
static constexpr size_t BACKGROUND_STRIDE = 64;
static constexpr size_t BACKGROUND_CATEGORIES = 51044;
static constexpr size_t BACKGROUND_INCENTIVE = 51052;
static constexpr int32_t INCENTIVE_BITS = 4096;
static constexpr int64_t CARD_ID_MAX = 0x7FFF;
static constexpr char DEFAULT_CATEGORY[] = "default";
static const char* const CARD_DVARS[2] = { "codx_default_card", "codx_default_card_p1" };
static const char* const OWN_CARD_DVARS[2] = { "codx_card", "codx_card_p1" };

struct saved_t
{
    uint32_t magic;
    uint32_t background;
    uint8_t  data[PROFILE_BYTES];
};

static void* IsAnyEmblemIconNew_s = nullptr;
static void* IsAnyEmblemBackgroundNew_s = nullptr;
static void* IsEmblemBackgroundNew_s = nullptr;
static void* IsEmblemIconNew_s = nullptr;
static void* SetEmblemIconAsOld_s = nullptr;
static void* SetEmblemBackgroundAsOld_s = nullptr;
static void* SetEmblemIconOld_s = nullptr;
static void* Profile_Set_s = nullptr;
static void* SetRandomDefaultBackground_s = nullptr;

static uintptr_t g_base = 0;
static saved_t g_saved[CONTROLLERS] = {};
static bool g_have[CONTROLLERS] = {};
static bool g_checked[CONTROLLERS] = {};
static int32_t g_list_slot = -1;
static int32_t g_list_stock = -1;

static constexpr int32_t STORAGE_DEFAULT_EMBLEMS = 27;
static constexpr int32_t LIST_SLOTS = 32;
static constexpr size_t SLOT_CONTEXT_STRIDE = 32;
static constexpr int FRAMES_BETWEEN_LIST_WRITES = 600;
static constexpr char LIST_SLOT_DVAR[] = "codx_default_emblem_slot";
static constexpr char LIST_COUNT_DVAR[] = "codx_default_emblem_stock";
static constexpr char CLAN_DEFAULT[] = "xCoD";
static constexpr uint32_t HEXED_CARD = 0;
static bool g_card_published[CONTROLLERS] = {};
static int32_t g_card_sent[CONTROLLERS] = {};
static bool g_card_noted[CONTROLLERS] = {};
static uint8_t g_default_incentives[INCENTIVE_BITS / 8] = {};
static uint8_t g_card_incentives[INCENTIVE_BITS / 8] = {};
static uint8_t g_incentive_modes[INCENTIVE_BITS] = {};
static bool g_incentives_built = false;
static int g_frames = 0;

static uint64_t answer_no(uint64_t state)
{
    uint32_t* const top = *(uint32_t**)(state + LUA_STATE_TOP);

    top[2] = 0;
    top[0] = 1;
    *(uint64_t*)(state + LUA_STATE_TOP) = (uint64_t)(top + 4);

    return 1;
}

static uint64_t IsAnyEmblemIconNew_d(uint64_t state, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return answer_no(state);
}

static uint64_t IsAnyEmblemBackgroundNew_d(uint64_t state, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return answer_no(state);
}

static uint64_t IsEmblemBackgroundNew_d(uint64_t state, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return answer_no(state);
}

static uint64_t IsEmblemIconNew_d(uint64_t state, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return answer_no(state);
}

static uint64_t SetEmblemIconAsOld_d(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return 0;
}

static uint64_t SetEmblemBackgroundAsOld_d(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return 0;
}

static uint64_t SetEmblemIconOld_d(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    return 0;
}

static bool save_path(uint32_t controller, char* out, size_t size)
{
    return t7_user_file((int)controller, "emblem_profile", out, size);
}

static bool profile_xuid(uint32_t controller, uint64_t* xuid)
{
    const uintptr_t user = *(const uintptr_t*)(g_base + t7_addr::account::platformUsers + (uintptr_t)controller * sizeof(uintptr_t));

    if (!user || !readable(user, USER_SIGNIN + sizeof(int32_t)))
        return false;

    *xuid = *(const int32_t*)(user + USER_SIGNIN) > 0 ? *(const uint64_t*)(user + USER_XUID) : 0;

    return true;
}

static uint8_t* emblem_entry(uint32_t controller, uint64_t xuid)
{
    uint8_t* const entry = ((cache_entry_t)(g_base + t7_addr::account::PCache_GetEntry))(controller, xuid, CACHE_EMBLEM);

    if (!entry || !readable((uintptr_t)entry, ENTRY_BACKGROUND + sizeof(uint16_t)))
        return nullptr;

    return entry;
}

static uint8_t* profile_entry(uint32_t controller)
{
    uint64_t xuid = 0;

    if (!profile_xuid(controller, &xuid))
        return nullptr;

    return emblem_entry(controller, xuid);
}

static bool fill_entry(uint8_t* entry, const void* data, uint32_t background)
{
    if (!entry)
        return false;

    const uint32_t now = (uint32_t)time(nullptr);

    memcpy(entry + ENTRY_DATA, data, PROFILE_BYTES);
    *(uint16_t*)(entry + ENTRY_BACKGROUND) = (uint16_t)background;
    *(uint32_t*)(entry + ENTRY_CREATED) = now;
    *(uint32_t*)(entry + ENTRY_TOUCHED) = now;
    entry[ENTRY_FLAGS] = (uint8_t)(entry[ENTRY_FLAGS] | ENTRY_LOADED);

    return true;
}

static bool write_entry(uint32_t controller, const void* data, uint32_t background)
{
    return fill_entry(profile_entry(controller), data, background);
}

bool t7_emblem_write(uint32_t controller, uint64_t xuid, const void* data, uint32_t background)
{
    return g_base && data && xuid && controller < (uint32_t)CONTROLLERS && fill_entry(emblem_entry(controller, xuid), data, background);
}

bool t7_emblem_shown(uint32_t controller, uint64_t xuid)
{
    const uint8_t* const entry = g_base && xuid && controller < (uint32_t)CONTROLLERS ? emblem_entry(controller, xuid) : nullptr;

    return entry && (entry[ENTRY_FLAGS] & ENTRY_LOADED);
}

static void load_saved(uint32_t controller)
{
    char path[300];
    size_t got = 0;

    g_have[controller] = false;

    if (save_path(controller, path, sizeof(path)) && file_read(path, &g_saved[controller], sizeof(saved_t), &got) && got == sizeof(saved_t) && g_saved[controller].magic == FILE_MAGIC)
        g_have[controller] = true;
}

static void check_saved(uint32_t controller)
{
    if (g_checked[controller] || !t7_user_id((int)controller))
        return;

    g_checked[controller] = true;
    load_saved(controller);
}

bool t7_emblem_saved(uint32_t controller, const uint8_t** data, uint32_t* background)
{
    if (!g_base || !data || !background || controller >= (uint32_t)CONTROLLERS)
        return false;

    check_saved(controller);

    if (!g_have[controller])
        return false;

    *data = g_saved[controller].data;
    *background = g_saved[controller].background;

    return true;
}

static bool publish(uint32_t controller)
{
    return write_entry(controller, g_saved[controller].data, (uint32_t)g_saved[controller].background);
}

static const uint8_t* codx_emblem()
{
    return is_ps5() ? t7_codx_emblem_ps5 : t7_codx_emblem_ps4;
}

static bool codx_emblem_ready()
{
    return (size_t)(t7_codx_emblem_ps5_end - t7_codx_emblem_ps5) == PROFILE_BYTES && (size_t)(t7_codx_emblem_ps4_end - t7_codx_emblem_ps4) == PROFILE_BYTES;
}

static bool publish_default(uint32_t controller, uint32_t background)
{
    const uintptr_t block = g_base + t7_addr::account::PublicProfile_blocks + BLOCK_STRIDE * (uintptr_t)controller;

    if (!readable(block, BLOCK_STRIDE) || !*(const uint8_t*)(block + BLOCK_READY))
        return false;

    return write_entry(controller, (const void*)(block + BLOCK_DATA), background);
}

int32_t t7_emblem_default_card(uint64_t xuid)
{
    const int64_t id = ((default_card_t)(game_base() + t7_addr::emblem::Background_DefaultFor))(DEFAULT_CATEGORY, xuid);

    return id >= 0 && id < CARD_ID_MAX ? (int32_t)id : -1;
}

static int32_t default_card(uint32_t controller)
{
    uint64_t xuid = 0;

    if (!profile_xuid(controller, &xuid) || *(const int32_t*)(g_base + t7_addr::emblem::Background_Count) <= 0)
        return -1;

    return t7_emblem_default_card(xuid);
}

static const char* category_name(uintptr_t table, int32_t index)
{
    const char* const name = index == 0 ? *(const char* const*)(g_base + t7_addr::emblem::Background_CategoryZero) : *(const char* const*)(table + CATEGORY_NAMES + CATEGORY_STRIDE * (size_t)index);

    return name && readable((uintptr_t)name, sizeof(DEFAULT_CATEGORY)) ? name : nullptr;
}

static int default_category()
{
    static int found = -1;

    if (found >= 0)
        return found;

    const int32_t count = *(const int32_t*)(g_base + t7_addr::emblem::Background_CategoryCount);
    const uintptr_t table = *(const uintptr_t*)(g_base + t7_addr::emblem::Background_Table);

    if (count <= 0 || count > CATEGORIES_MAX || !table || !readable(table + CATEGORY_NAMES, CATEGORY_STRIDE * (size_t)count))
        return -1;

    for (int32_t i = 0; i < count; ++i)
    {
        const char* const name = category_name(table, i);

        if (name && !strcasecmp(name, DEFAULT_CATEGORY))
        {
            found = i;

            return found;
        }
    }

    return -1;
}

bool t7_emblem_in_default(int32_t id)
{
    if (!g_base)
        return false;

    const int32_t limit = *(const int32_t*)(g_base + t7_addr::emblem::Background_Limit);
    const uintptr_t table = *(const uintptr_t*)(g_base + t7_addr::emblem::Background_Table);
    const int category = default_category();

    if (id < 0 || id >= limit || !table || category < 0)
        return false;

    const uintptr_t at = table + BACKGROUND_CATEGORIES + BACKGROUND_STRIDE * (size_t)id;

    return readable(at, sizeof(uint16_t)) && ((*(const uint16_t*)at >> category) & 1);
}

static void build_default_incentives()
{
    const int32_t limit = *(const int32_t*)(g_base + t7_addr::emblem::Background_Limit);
    const uintptr_t table = *(const uintptr_t*)(g_base + t7_addr::emblem::Background_Table);
    const int category = default_category();

    if (limit <= 0 || !table || category < 0)
        return;

    for (int32_t id = 0; id < limit; ++id)
    {
        const uintptr_t row = table + BACKGROUND_STRIDE * (size_t)id;

        if (!readable(row + BACKGROUND_CATEGORIES, BACKGROUND_INCENTIVE + sizeof(int32_t) - BACKGROUND_CATEGORIES))
            continue;

        const uint16_t mask = *(const uint16_t*)(row + BACKGROUND_CATEGORIES);
        const int32_t incentive = *(const int32_t*)(row + BACKGROUND_INCENTIVE);

        if (incentive < 0 || incentive >= INCENTIVE_BITS)
            continue;

        g_card_incentives[incentive >> 3] = (uint8_t)(g_card_incentives[incentive >> 3] | (1u << (incentive & 7)));

        if (!((mask >> category) & 1))
            continue;

        g_default_incentives[incentive >> 3] = (uint8_t)(g_default_incentives[incentive >> 3] | (1u << (incentive & 7)));
    }

    g_incentives_built = true;
}

void t7_emblem_apply_card_sets(const bool* sets, int ids)
{
    if (!g_base || !sets || ids <= 0)
        return;

    const int32_t limit = *(const int32_t*)(g_base + t7_addr::emblem::Background_Limit);
    const uintptr_t table = *(const uintptr_t*)(g_base + t7_addr::emblem::Background_Table);

    if (limit <= 0 || !table)
        return;

    memset(g_incentive_modes, 0, sizeof(g_incentive_modes));

    for (int32_t id = 0; id < limit && id < ids; ++id)
    {
        const uintptr_t row = table + BACKGROUND_STRIDE * (size_t)id;

        if (!readable(row + BACKGROUND_INCENTIVE, sizeof(int32_t)))
            continue;

        const int32_t incentive = *(const int32_t*)(row + BACKGROUND_INCENTIVE);

        if (incentive < 0 || incentive >= INCENTIVE_BITS)
            continue;

        for (int tag = 0; tag < 3; ++tag)
            if (sets[tag * ids + id])
                g_incentive_modes[incentive] = (uint8_t)(g_incentive_modes[incentive] | (1u << tag));
    }
}

uint32_t t7_emblem_incentive_modes(int32_t incentive)
{
    if (incentive < 0 || incentive >= INCENTIVE_BITS)
        return 0;

    return g_incentive_modes[incentive];
}

bool t7_emblem_incentive_is_card(int32_t incentive)
{
    if (!g_base || incentive < 0 || incentive >= INCENTIVE_BITS)
        return false;

    if (!g_incentives_built)
        build_default_incentives();

    return g_incentives_built && (g_card_incentives[incentive >> 3] >> (incentive & 7)) & 1;
}

bool t7_emblem_incentive_in_default(int32_t incentive)
{
    if (!g_base || incentive < 0 || incentive >= INCENTIVE_BITS)
        return false;

    if (!g_incentives_built)
        build_default_incentives();

    return g_incentives_built && (g_default_incentives[incentive >> 3] >> (incentive & 7)) & 1;
}

static void send_own_card(uint32_t controller);

static void adopt_codx_emblem(uint32_t controller, uint32_t background)
{
    if (controller >= (uint32_t)CONTROLLERS || !codx_emblem_ready())
        return;

    memcpy(g_saved[controller].data, codx_emblem(), PROFILE_BYTES);
    g_saved[controller].magic = FILE_MAGIC;
    g_saved[controller].background = background;
    g_have[controller] = true;
    g_checked[controller] = true;

    publish(controller);

    char path[300];

    if (!save_path(controller, path, sizeof(path)) || !file_write_atomic(path, &g_saved[controller], sizeof(saved_t)))
        log_warning("emblems", "The emblem and calling card could not be saved.");

    char tag[8] = "";

    t7_clanname_get((int)controller, tag, sizeof(tag));

    if (!tag[0])
        t7_clanname_set((int)controller, CLAN_DEFAULT);

    send_own_card(controller);
}

static void fill_default_list(uint32_t controller)
{
    if (!codx_emblem_ready())
        return;

    const uintptr_t dvar = t7_dvar_find("default_emblems_max_count");

    if (g_list_stock < 0)
    {
        if (!dvar)
            return;

        const int32_t stock = *(const int32_t*)(dvar + 32);

        if (stock <= 0 || stock >= LIST_SLOTS)
            return;

        g_list_stock = stock;
        g_list_slot = stock;
    }

    const uintptr_t ddl = ((storage_ddl_t)(g_base + t7_addr::emblem::Storage_GetDDL))((int32_t)controller, STORAGE_DEFAULT_EMBLEMS, g_list_slot / LIST_SLOTS);

    if (!ddl || !readable(ddl, 24) || !*(const uint64_t*)ddl || !*(const uint64_t*)(ddl + 16))
        return;

    const uintptr_t context = g_base + t7_addr::emblem::EmblemSlots_Default + SLOT_CONTEXT_STRIDE * (uintptr_t)(g_list_slot % LIST_SLOTS);

    ((write_layers_t)(g_base + t7_addr::emblem::Emblem_WriteLayers))(context, ddl, codx_emblem());

    char text[16];

    snprintf(text, sizeof(text), "%d", g_list_stock);
    t7_dvar_set(LIST_COUNT_DVAR, text);
    snprintf(text, sizeof(text), "%d", g_list_slot);
    t7_dvar_set(LIST_SLOT_DVAR, text);
}

static void remember(uint32_t controller, uint32_t background)
{
    if (controller >= (uint32_t)CONTROLLERS)
        return;

    memcpy(g_saved[controller].data, (const void*)(g_base + t7_addr::emblem::EditBuffer), PROFILE_BYTES);
    g_saved[controller].magic = FILE_MAGIC;
    g_saved[controller].background = background;
    g_have[controller] = true;
    g_checked[controller] = true;

    publish(controller);

    char path[300];

    if (!save_path(controller, path, sizeof(path)) || !file_write_atomic(path, &g_saved[controller], sizeof(saved_t)))
        log_warning("emblems", "The emblem and calling card could not be saved.");

    send_own_card(controller);
}

static bool own_profile(uint32_t controller, uint64_t* xuid, const void** data, uint32_t* background)
{
    if (!profile_xuid(controller, xuid) || !*xuid)
        return false;

    if (g_have[controller])
    {
        *data = g_saved[controller].data;
        *background = g_saved[controller].background;
        return true;
    }

    const uintptr_t block = g_base + t7_addr::account::PublicProfile_blocks + BLOCK_STRIDE * (uintptr_t)controller;

    if (!readable(block, BLOCK_STRIDE) || !*(const uint8_t*)(block + BLOCK_READY))
        return false;

    const int32_t card = default_card(controller);

    *data = (const void*)(block + BLOCK_DATA);
    *background = card >= 0 ? (uint32_t)card : 0u;
    return true;
}

static void send_own_card(uint32_t controller)
{
    uint64_t xuid = 0;
    const void* data = nullptr;
    uint32_t background = 0;

    if (controller >= 2 || !own_profile(controller, &xuid, &data, &background))
        return;

    if (g_card_noted[controller] && (int32_t)background == g_card_sent[controller])
        return;

    char text[16];

    snprintf(text, sizeof(text), "%u", background);

    if (!t7_lua_dvar(OWN_CARD_DVARS[controller], text))
        return;

    g_card_sent[controller] = (int32_t)background;
    g_card_noted[controller] = true;
}

static void share_local_profiles()
{
    for (uint32_t owner = 0; owner < (uint32_t)CONTROLLERS; ++owner)
    {
        uint64_t xuid = 0;
        const void* data = nullptr;
        uint32_t background = 0;

        if (!g_checked[owner] || !own_profile(owner, &xuid, &data, &background))
            continue;

        for (uint32_t viewer = 0; viewer < (uint32_t)CONTROLLERS; ++viewer)
        {
            uint64_t viewer_xuid = 0;

            if (viewer == owner || !profile_xuid(viewer, &viewer_xuid) || !viewer_xuid)
                continue;

            uint8_t* const entry = emblem_entry(viewer, xuid);

            if (!entry || ((entry[ENTRY_FLAGS] & ENTRY_LOADED) && *(const uint16_t*)(entry + ENTRY_BACKGROUND) == (uint16_t)background))
                continue;

            fill_entry(entry, data, background);
        }
    }
}

static uint64_t Profile_Set_d(uint64_t controller, uint64_t background, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const uint64_t result = ((hook_passthrough_t)Profile_Set_s)(controller, background, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    remember((uint32_t)controller, (uint32_t)(background & 0xFFFF));

    return result;
}

static uint64_t SetRandomDefaultBackground_d(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    bool saved = false;

    for (uint32_t controller = 0; controller < (uint32_t)CONTROLLERS; ++controller)
    {
        check_saved(controller);
        saved = saved || g_have[controller];
    }

    if (saved)
        return 0;

    return ((hook_passthrough_t)SetRandomDefaultBackground_s)(a1, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

static bool entry_matches(const uint8_t* entry, uint32_t controller)
{
    return (entry[ENTRY_FLAGS] & ENTRY_LOADED) && *(const uint16_t*)(entry + ENTRY_BACKGROUND) == (uint16_t)g_saved[controller].background && !memcmp(entry + ENTRY_DATA, g_saved[controller].data, PROFILE_BYTES);
}

void t7_emblems_frame()
{
    if (++g_frames < FRAMES_BEFORE_START || g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    const bool list_turn = (g_frames / FRAMES_BETWEEN_CHECKS) % (FRAMES_BETWEEN_LIST_WRITES / FRAMES_BETWEEN_CHECKS) == 0;

    for (uint32_t controller = 0; controller < (uint32_t)CONTROLLERS; ++controller)
    {
        check_saved(controller);

        if (list_turn && (controller == 0 || t7_user_id((int)controller)))
            fill_default_list(controller);

        if (!g_checked[controller])
            continue;

        if (!g_card_published[controller] && controller < 2)
        {
            const int32_t card = default_card(controller);
            char text[16];

            snprintf(text, sizeof(text), "%d", card);

            if (card >= 0 && t7_lua_dvar(CARD_DVARS[controller], text))
                g_card_published[controller] = true;
        }

        if (!g_have[controller])
        {
            const uint8_t* const fresh = profile_entry(controller);

            if (fresh && !(fresh[ENTRY_FLAGS] & ENTRY_LOADED))
            {
                const int32_t card = default_card(controller);

                if (codx_emblem_ready())
                    adopt_codx_emblem(controller, HEXED_CARD);
                else
                    publish_default(controller, card >= 0 ? (uint32_t)card : 0u);
            }

            continue;
        }

        const uint8_t* const entry = profile_entry(controller);

        if (entry && !entry_matches(entry, controller))
            publish(controller);
    }

    share_local_profiles();

    for (uint32_t controller = 0; controller < (uint32_t)CONTROLLERS; ++controller)
        if (g_checked[controller])
            send_own_card(controller);
}

bool t7_emblems_install()
{
    g_base = (uintptr_t)get_base_address();

    const uintptr_t base = g_base;
    int hooked = 0;

    hooked += HOOK(IsAnyEmblemIconNew, base + t7_addr::lua::IsAnyEmblemIconNew) ? 1 : 0;
    hooked += HOOK(IsAnyEmblemBackgroundNew, base + t7_addr::lua::IsAnyEmblemBackgroundNew) ? 1 : 0;
    hooked += HOOK(IsEmblemBackgroundNew, base + t7_addr::lua::IsEmblemBackgroundNew) ? 1 : 0;
    hooked += HOOK(IsEmblemIconNew, base + t7_addr::lua::IsEmblemIconNew) ? 1 : 0;
    hooked += HOOK(SetEmblemIconAsOld, base + t7_addr::lua::SetEmblemIconAsOld) ? 1 : 0;
    hooked += HOOK(SetEmblemBackgroundAsOld, base + t7_addr::lua::SetEmblemBackgroundAsOld) ? 1 : 0;
    hooked += HOOK(SetEmblemIconOld, base + t7_addr::lua::SetEmblemIconOld) ? 1 : 0;

    const bool kept = HOOK(Profile_Set, base + t7_addr::emblem::Profile_Set);

    if (!HOOK(SetRandomDefaultBackground, base + t7_addr::emblem::Cmd_SetRandomDefaultBackground))
        log_warning("emblems", "The game may swap your calling card for a random one, a hook failed.");

    if (!kept)
        log_warning("emblems", "Emblems and calling cards are not saved, a hook failed.");

    return hooked == NATIVES_TOTAL && kept;
}
