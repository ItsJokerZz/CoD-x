#include "TITLES/T7/includes.hpp"

#include "SHARED/console/output.hpp"

static constexpr size_t LIST_NAME = 0;
static constexpr size_t NAME_PEEK = 64;
static constexpr int LISTS_MAX = 96;
static constexpr uint32_t INSTANCES = 2;
static constexpr uint32_t BG_CACHE_LIST_TYPE = 85;
static constexpr uint32_t PC_BUCKETS = 0x26400;
static constexpr uint32_t HASH_MULTIPLIER = 65599;
static constexpr int COMMON_GROUP = 0;
static constexpr char LEVELCOMMON_SUFFIX[] = "_levelcommon";
static constexpr const char* MOD_LISTS[] = { "core_mod", "mp_mod", "zm_mod", "cp_mod" };

struct collected_t
{
    int      group;
    uint64_t list;
    uint32_t flags;
    uint32_t bucket;
    bool     named;
};

struct functor_t
{
    uint64_t  vtable;
    uint32_t* instance;
};

static void* BG_Cache_Init_s = nullptr;
static void* BG_Cache_RegisterList_s = nullptr;
static void* BG_Cache_RegisterListB_s = nullptr;
static void* BG_Cache_RegisterListC_s = nullptr;
static void* BG_Cache_RegisterListD_s = nullptr;

static uintptr_t g_base = 0;
static bool g_collect = false;
static int g_count = 0;
static collected_t g_lists[LISTS_MAX];
static uint32_t g_instance = 0;

static bool common_on_pc(const char* name)
{
    size_t length = 0;

    while (length < NAME_PEEK && name[length])
        ++length;

    const char* at = name;

    if (length < NAME_PEEK && path_fold(name[0]) == 'm' && name[1] >= '1' && name[1] <= '9')
    {
        const size_t digits = strspn(name + 1, "0123456789");

        if (name[1 + digits] == '_')
            at = name + digits + 2;
    }

    for (const char* const mod : MOD_LISTS)
        if (length < NAME_PEEK && str_equals_nocase(at, mod))
            return true;

    return length >= sizeof(LEVELCOMMON_SUFFIX) - 1 && length < NAME_PEEK &&
           str_equals_nocase(name + length - (sizeof(LEVELCOMMON_SUFFIX) - 1), LEVELCOMMON_SUFFIX);
}

static uint32_t bucket_of(uint32_t type, const char* name)
{
    uint32_t hash = type;

    for (; *name; ++name)
        hash = (uint32_t)(unsigned char)path_fold(*name) + HASH_MULTIPLIER * hash;

    return hash % PC_BUCKETS;
}

static void* group_stub(int group)
{
    switch (group)
    {
    case 0:
        return BG_Cache_RegisterList_s;
    case 1:
        return BG_Cache_RegisterListB_s;
    case 2:
        return BG_Cache_RegisterListC_s;
    default:
        return BG_Cache_RegisterListD_s;
    }
}

static bool collect_list(int group, uint64_t a2, uint64_t a3)
{
    if (!g_collect)
        return false;

    uint64_t list = 0;
    uint32_t flags = 0;

    if (a2 && readable(a2, sizeof(uint64_t)))
        list = *(const uint64_t*)a2;

    if (a3 && readable(a3, sizeof(uint32_t)))
        flags = *(const uint32_t*)a3;

    if (!list || g_count >= LISTS_MAX)
        return false;

    collected_t& entry = g_lists[g_count++];

    entry.group = group;
    entry.list = list;
    entry.flags = flags;
    entry.bucket = 0;
    entry.named = false;

    if (readable(list + LIST_NAME, sizeof(uint64_t)))
    {
        const uint64_t pointer = *(const uint64_t*)(list + LIST_NAME);

        if (pointer && readable(pointer, NAME_PEEK))
        {
            const char* const name = (const char*)pointer;

            entry.bucket = bucket_of(BG_CACHE_LIST_TYPE, name);
            entry.named = true;

            if (common_on_pc(name))
                entry.group = COMMON_GROUP;
        }
    }

    return true;
}

static void flush_lists()
{
    bool all_named = g_count > 0;

    for (int i = 0; i < g_count; ++i)
        all_named = all_named && g_lists[i].named;

    if (all_named)
    {
        for (int i = 1; i < g_count; ++i)
        {
            const collected_t moving = g_lists[i];
            int at = i - 1;

            while (at >= 0 && (g_lists[at].group > moving.group || (g_lists[at].group == moving.group && g_lists[at].bucket > moving.bucket)))
            {
                g_lists[at + 1] = g_lists[at];
                --at;
            }

            g_lists[at + 1] = moving;
        }
    }

    functor_t functor = { 0, &g_instance };

    for (int i = 0; i < g_count; ++i)
    {
        uint64_t list = g_lists[i].list;
        uint32_t flags = g_lists[i].flags;

        ((hook_passthrough_t)group_stub(g_lists[i].group))((uint64_t)&functor, (uint64_t)&list, (uint64_t)&flags, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
    }

    g_count = 0;
}

static uint64_t BG_Cache_RegisterList_d(HOOK_ARGS)
{
    if (collect_list(0, a2, a3))
        return 0;

    return ((hook_passthrough_t)BG_Cache_RegisterList_s)(HOOK_FORWARD);
}

static uint64_t BG_Cache_RegisterListB_d(HOOK_ARGS)
{
    if (collect_list(1, a2, a3))
        return 0;

    return ((hook_passthrough_t)BG_Cache_RegisterListB_s)(HOOK_FORWARD);
}

static uint64_t BG_Cache_RegisterListC_d(HOOK_ARGS)
{
    if (collect_list(2, a2, a3))
        return 0;

    return ((hook_passthrough_t)BG_Cache_RegisterListC_s)(HOOK_FORWARD);
}

static uint64_t BG_Cache_RegisterListD_d(HOOK_ARGS)
{
    if (collect_list(3, a2, a3))
        return 0;

    return ((hook_passthrough_t)BG_Cache_RegisterListD_s)(HOOK_FORWARD);
}

static uint64_t BG_Cache_Init_d(HOOK_ARGS)
{
    const bool ours = (uint32_t)a1 < INSTANCES && !g_collect;

    if (ours)
    {
        g_instance = (uint32_t)a1;
        g_collect = true;
        g_count = 0;
    }

    const uint64_t result = ((hook_passthrough_t)BG_Cache_Init_s)(HOOK_FORWARD);

    if (ours)
    {
        g_collect = false;
        flush_lists();
    }

    return result;
}

static constexpr uint32_t ASSETS_FIRST_CAPACITY = 1024;
static constexpr uint32_t ASSET_TYPES = 0x80;

using asset_callback_t = void (*)(uint64_t header, uint64_t data);
using asset_name_t = const char* (*)(const uint64_t* header);

struct asset_order_t
{
    uint64_t header;
    uint32_t bucket;
    uint32_t position;
};

struct asset_list_t
{
    asset_order_t* items;
    uint32_t used;
    uint32_t capacity;
    bool failed;
};

static void* DB_EnumXAssets_s = nullptr;

static void collect_asset(uint64_t header, uint64_t data)
{
    asset_list_t* const list = (asset_list_t*)data;

    if (list->failed)
        return;

    if (list->used == list->capacity)
    {
        const uint32_t capacity = list->capacity ? list->capacity * 2 : ASSETS_FIRST_CAPACITY;
        asset_order_t* const grown = (asset_order_t*)codx_realloc(list->items, sizeof(asset_order_t) * capacity);

        if (!grown)
        {
            list->failed = true;
            return;
        }

        list->items = grown;
        list->capacity = capacity;
    }

    list->items[list->used] = { header, 0, list->used };
    ++list->used;
}

static int compare_assets(const void* left, const void* right)
{
    const asset_order_t* const a = (const asset_order_t*)left;
    const asset_order_t* const b = (const asset_order_t*)right;

    if (a->bucket != b->bucket)
        return a->bucket < b->bucket ? -1 : 1;

    return a->position < b->position ? -1 : (a->position > b->position ? 1 : 0);
}

static bool builds_animations(uintptr_t from)
{
    const uintptr_t at = from - g_base;

    return (at >= t7_addr::bgcache::Scr_PrecacheAnimationTree && at < t7_addr::bgcache::Scr_PrecacheAnimationTree_end) || (at >= t7_addr::bgcache::BG_AnimParseAnimScript && at < t7_addr::bgcache::BG_AnimParseAnimScript_end) ||
        (at >= t7_addr::bgcache::BG_AnimScriptBundles && at < t7_addr::bgcache::BG_AnimScriptBundles_end);
}

static uint64_t DB_EnumXAssets_d(HOOK_ARGS)
{
    const uint32_t type = (uint32_t)a1;

    if (!a2 || type >= ASSET_TYPES || !builds_animations((uintptr_t)__builtin_return_address(0)))
        return ((hook_passthrough_t)DB_EnumXAssets_s)(HOOK_FORWARD);

    asset_list_t list = { nullptr, 0, 0, false };

    ((hook_passthrough_t)DB_EnumXAssets_s)(a1, (uint64_t)collect_asset, (uint64_t)&list, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    const asset_name_t name_of = *(const asset_name_t*)(g_base + t7_addr::assets::DB_XAssetGetNameHandler + sizeof(uint64_t) * type);

    if (list.failed || !name_of)
    {
        codx_free(list.items);
        return ((hook_passthrough_t)DB_EnumXAssets_s)(HOOK_FORWARD);
    }

    for (uint32_t i = 0; i < list.used; ++i)
    {
        const char* const name = name_of(&list.items[i].header);

        list.items[i].bucket = name && valid_address((uint64_t)name) ? bucket_of(type, name) : PC_BUCKETS;
    }

    if (list.used > 1)
        qsort(list.items, list.used, sizeof(asset_order_t), compare_assets);

    for (uint32_t i = 0; i < list.used; ++i)
        ((asset_callback_t)a2)(list.items[i].header, a3);

    codx_free(list.items);

    return 0;
}

static constexpr size_t CS_ENTRY = 1032;
static constexpr size_t CS_ENTRY_TEXT = 1024;
static constexpr int32_t CS_STRING_BASE = 681;
static constexpr uint32_t CS_STRING_COUNT = 2048;
static constexpr size_t CS_STRING_TABLE = 928560;
static constexpr int32_t CS_TRIGGER_BASE = 431;
static constexpr uint32_t CS_TRIGGER_COUNT = 250;
static constexpr size_t CS_TRIGGER_TABLE = 3834672;
static constexpr uint32_t CS_CLIENT = 1;

static void* BG_Cache_Configstring_s = nullptr;

static void follow_server(uint32_t instance, int32_t index, const char* text)
{
    if (instance != CS_CLIENT || !text || !*text)
        return;

    size_t table = 0;
    int32_t slot = 0;

    if ((uint32_t)(index - CS_STRING_BASE) < CS_STRING_COUNT)
    {
        table = CS_STRING_TABLE;
        slot = index - CS_STRING_BASE;
    }
    else if ((uint32_t)(index - CS_TRIGGER_BASE) < CS_TRIGGER_COUNT)
    {
        table = CS_TRIGGER_TABLE;
        slot = index - CS_TRIGGER_BASE;
    }
    else
    {
        return;
    }

    uint8_t* const entry = (uint8_t*)(g_base + t7_addr::bgcache::bgCache + 4587008ull * instance + table + (size_t)slot * CS_ENTRY);

    if (*(const uint32_t*)(entry + CS_ENTRY_TEXT) == 0 || strncmp((const char*)entry, text, CS_ENTRY_TEXT) == 0)
        return;

    memset(entry, 0, CS_ENTRY);
}

static uint64_t BG_Cache_Configstring_d(HOOK_ARGS)
{
    if (a4)
        output_configstring((int)a3, (const char*)a4);

    follow_server((uint32_t)a2, (int32_t)a3, (const char*)a4);

    return ((hook_passthrough_t)BG_Cache_Configstring_s)(HOOK_FORWARD);
}

bool t7_bgorder_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!HOOK(BG_Cache_RegisterList, g_base + t7_addr::bgcache::BG_Cache_RegisterList) || !HOOK(BG_Cache_RegisterListB, g_base + t7_addr::bgcache::BG_Cache_RegisterListB) ||
        !HOOK(BG_Cache_RegisterListC, g_base + t7_addr::bgcache::BG_Cache_RegisterListC) || !HOOK(BG_Cache_RegisterListD, g_base + t7_addr::bgcache::BG_Cache_RegisterListD))
    {
        log_warning("bgcache", "PC servers may show wrong menus and animations, a cache hook failed.");
        return false;
    }

    if (!HOOK(BG_Cache_Init, g_base + t7_addr::bgcache::BG_Cache_Init))
    {
        log_warning("bgcache", "PC servers may show wrong menus and animations, a cache hook failed.");
        return false;
    }

    if (!HOOK(BG_Cache_Configstring, g_base + t7_addr::bgcache::BG_Cache_Configstring))
        log_warning("bgcache", "PC servers may show wrong texts, a hook failed.");

    if (!HOOK(DB_EnumXAssets, g_base + t7_addr::assets::DB_EnumXAssets))
        log_warning("bgcache", "PC servers may show wrong animations, a hook failed.");

    return true;
}
