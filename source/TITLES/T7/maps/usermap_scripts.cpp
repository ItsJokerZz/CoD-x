#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr uint32_t SCRIPT_OVERRIDES_MAX = 1024;

struct script_override_t
{
    char    name[SCRIPT_PATH_SIZE];
    uint8_t tree[SCRIPT_TREE_SIZE];
    bool    mod;
};

static constexpr uint32_t SCRIPT_SLOTS = SCRIPT_OVERRIDES_MAX * 4;
static constexpr uint32_t SCRIPT_HASH_BASIS = 0x811C9DC5;
static constexpr uint32_t SCRIPT_HASH_PRIME = 0x01000193;

static script_override_t g_script_table[SCRIPT_OVERRIDES_MAX];
static volatile uint16_t g_script_slots[SCRIPT_SLOTS] = {};
static volatile uint32_t g_script_table_count = 0;
char t7_usermap::g_script_table_map[SCRIPT_PATH_SIZE] = "";

static uint32_t script_slot(const char* name)
{
    uint32_t hash = SCRIPT_HASH_BASIS;

    for (; *name; ++name)
    {
        const char c = *name;

        hash = (hash ^ (uint8_t)(c >= 'A' && c <= 'Z' ? c + ('a' - 'A') : c)) * SCRIPT_HASH_PRIME;
    }

    return hash % SCRIPT_SLOTS;
}

static script_override_t* script_named(const char* name, uint32_t* free_slot)
{
    uint32_t slot = script_slot(name);

    while (const uint32_t held = g_script_slots[slot])
    {
        if (!strcasecmp(g_script_table[held - 1].name, name))
            return &g_script_table[held - 1];

        slot = (slot + 1) % SCRIPT_SLOTS;
    }

    if (free_slot)
        *free_slot = slot;

    return nullptr;
}

void t7_usermap::remember_script(const char* map, const char* name, const void* tree, bool mod)
{
    if (strcasecmp(g_script_table_map, map))
    {
        forget_scripts();
        str_copy(g_script_table_map, sizeof(g_script_table_map), map);
    }

    char key[SCRIPT_PATH_SIZE];
    uint32_t slot = 0;

    str_copy(key, sizeof(key), name);

    if (script_override_t* const known = script_named(key, &slot))
    {
        if (known->mod && !mod)
            return;

        memcpy(known->tree, tree, SCRIPT_TREE_SIZE);
        known->mod = mod;
        return;
    }

    if (g_script_table_count >= SCRIPT_OVERRIDES_MAX)
        return;

    script_override_t& entry = g_script_table[g_script_table_count];

    str_copy(entry.name, sizeof(entry.name), key);
    memcpy(entry.tree, tree, SCRIPT_TREE_SIZE);
    entry.mod = mod;
    __sync_synchronize();
    g_script_table_count = g_script_table_count + 1;
    g_script_slots[slot] = (uint16_t)g_script_table_count;
}

void t7_usermap::forget_scripts()
{
    g_script_table_map[0] = 0;
    g_script_table_count = 0;

    for (uint32_t i = 0; i < SCRIPT_SLOTS; ++i)
        g_script_slots[i] = 0;

    __sync_synchronize();
}

uint64_t t7_usermaps_script_override(const char* name)
{
    if (!g_script_table_count || !name)
        return 0;

    const script_override_t* const entry = script_named(name, nullptr);

    return entry ? (uint64_t)(uintptr_t)entry->tree : 0;
}

struct script_tree_t
{
    const char* name;
    int32_t     length;
    int32_t     pad;
    uint8_t*    buffer;
};

struct menu_script_t
{
    char           name[SCRIPT_PATH_SIZE];
    const uint8_t* source;
    uint32_t       load;
    script_tree_t  tree;
    menu_script_t* next;
};

static_assert(sizeof(script_tree_t) == SCRIPT_TREE_SIZE, "ScriptParseTree");

static volatile int g_menu_scripts_lock = 0;
static menu_script_t* g_menu_scripts = nullptr;
static volatile uint32_t g_menu_scripts_load = 0;

void t7_usermap::outdate_menu_scripts()
{
    __sync_add_and_fetch(&g_menu_scripts_load, 1);
}

void t7_usermap::free_menu_scripts()
{
    spin_lock(&g_menu_scripts_lock);

    menu_script_t* outdated = nullptr;

    for (menu_script_t** at = &g_menu_scripts; *at;)
    {
        menu_script_t* const script = *at;

        if (script->load == g_menu_scripts_load)
        {
            at = &script->next;
            continue;
        }

        *at = script->next;
        script->next = outdated;
        outdated = script;
    }

    spin_unlock(&g_menu_scripts_lock);

    while (outdated)
    {
        menu_script_t* const next = outdated->next;

        pool_free(outdated);
        outdated = next;
    }
}

uint64_t t7_usermaps_menu_script(const char* name, uint64_t found)
{
    if (!found || !name)
        return found;

    if (!menu_mods_loaded())
    {
        if (g_menu_scripts)
            free_menu_scripts();

        return found;
    }

    const script_tree_t* const tree = (const script_tree_t*)found;

    if (!tree->buffer || tree->length <= 0)
        return found;

    spin_lock(&g_menu_scripts_lock);

    menu_script_t* script = g_menu_scripts;

    while (script && (script->load != g_menu_scripts_load || script->source != tree->buffer || strcasecmp(script->name, name)))
        script = script->next;

    if (!script)
    {
        script = (menu_script_t*)pool_alloc(sizeof(menu_script_t) + (size_t)tree->length + 1);

        if (script)
        {
            uint8_t* const copy = (uint8_t*)(script + 1);

            str_copy(script->name, sizeof(script->name), name);
            script->source = tree->buffer;
            script->load = g_menu_scripts_load;
            script->tree = { script->name, tree->length, tree->pad, copy };
            memcpy(copy, tree->buffer, (size_t)tree->length);
            copy[tree->length] = 0;
            script->next = g_menu_scripts;
            g_menu_scripts = script;
        }
    }

    spin_unlock(&g_menu_scripts_lock);

    return script ? (uint64_t)(uintptr_t)&script->tree : found;
}

static constexpr uint64_t GSC_MAGIC = 0x1C000A0D43534780ull;
static constexpr size_t GSC_INCLUDE_TABLE = 12;
static constexpr size_t GSC_INCLUDE_COUNT = 68;
static constexpr uint32_t LINK_REPORTS_MAX = 8;

using find_header_t = uint64_t (*)(uint64_t type, const char* name, uint64_t error_if_missing, uint64_t wait);

static constexpr size_t GSC_NAME = 52;
static constexpr size_t GSC_EXPORT_TABLE = 32;
static constexpr size_t GSC_IMPORT_TABLE = 36;
static constexpr size_t GSC_EXPORT_COUNT = 58;
static constexpr size_t GSC_IMPORT_COUNT = 60;
static constexpr size_t EXPORT_SIZE = 20;
static constexpr size_t EXPORT_NAME = 8;
static constexpr size_t EXPORT_NAMESPACE = 12;
static constexpr size_t IMPORT_REFS = 8;
static constexpr size_t IMPORT_FLAGS = 11;
static constexpr size_t IMPORT_HEADER = 12;
static constexpr size_t HEADER_BUFFER = 16;
static constexpr uint32_t INCLUDES_MAX = 256;
static constexpr uint32_t UNRESOLVED_REPORTS_MAX = 8;
static constexpr uint32_t SYSTEM_NAMESPACE_A = 775726276u;
static constexpr uint32_t SYSTEM_NAMESPACE_B = 867341309u;
static constexpr uint8_t IMPORT_KIND_MASK = 0xF;
static constexpr uint8_t IMPORT_BUILTIN_FALLBACK = 0x20;

using builtin_lookup_t = uint64_t (*)(uint32_t hash, int* type, int* min_args, int* max_args);

void* t7_usermap::Scr_LinkScript_s = nullptr;
static uint32_t g_link_reports = 0;
bool t7_usermap::g_custom_level = false;
uint32_t t7_usermap::g_unresolved_reports = 0;

struct export_list_t
{
    uintptr_t table;
    uint32_t  count;
};

static bool export_list(uintptr_t script, export_list_t* out)
{
    out->table = 0;
    out->count = 0;

    if (!script || *(const uint64_t*)script != GSC_MAGIC)
        return false;

    const uint32_t count = *(const uint16_t*)(script + GSC_EXPORT_COUNT);
    const uintptr_t table = script + *(const uint32_t*)(script + GSC_EXPORT_TABLE);

    out->table = table;
    out->count = count;

    return true;
}

static bool exports_have(const export_list_t* list, uint32_t name, uint32_t space)
{
    for (uint32_t i = 0; i < list->count; ++i)
    {
        const uintptr_t entry = list->table + (size_t)i * EXPORT_SIZE;

        if (*(const uint32_t*)(entry + EXPORT_NAME) == name && *(const uint32_t*)(entry + EXPORT_NAMESPACE) == space)
            return true;
    }

    return false;
}

static constexpr uint32_t EXPORT_SET_MAX = 65536;
static constexpr uint64_t EXPORT_SET_MARK = 0x9E3779B97F4A7C15ull;

static uint64_t g_export_set[EXPORT_SET_MAX];
static uint32_t g_export_mask = 0;

static uint32_t export_slot(uint64_t key)
{
    return (uint32_t)((key * EXPORT_SET_MARK) >> 40);
}

static bool export_set_build(const export_list_t* own, const export_list_t* includes, uint32_t included)
{
    uint64_t total = own->count;

    for (uint32_t k = 0; k < included; ++k)
        total += includes[k].count;

    uint32_t size = 64;

    while (size < total * 2 && size < EXPORT_SET_MAX)
        size <<= 1;

    if (total * 2 > size)
    {
        g_export_mask = 0;
        return false;
    }

    g_export_mask = size - 1;
    memset(g_export_set, 0, sizeof(uint64_t) * size);

    for (uint32_t k = 0; k <= included; ++k)
    {
        const export_list_t* const list = k < included ? &includes[k] : own;

        for (uint32_t i = 0; i < list->count; ++i)
        {
            const uintptr_t entry = list->table + (size_t)i * EXPORT_SIZE;
            const uint64_t key = (((uint64_t)*(const uint32_t*)(entry + EXPORT_NAMESPACE) << 32) | *(const uint32_t*)(entry + EXPORT_NAME)) ^ EXPORT_SET_MARK;
            uint32_t slot = export_slot(key) & g_export_mask;

            while (g_export_set[slot] && g_export_set[slot] != key)
                slot = (slot + 1) & g_export_mask;

            g_export_set[slot] = key;
        }
    }

    return true;
}

static bool export_set_has(uint32_t name, uint32_t space)
{
    const uint64_t key = (((uint64_t)space << 32) | name) ^ EXPORT_SET_MARK;

    for (uint32_t slot = export_slot(key) & g_export_mask; g_export_set[slot]; slot = (slot + 1) & g_export_mask)
        if (g_export_set[slot] == key)
            return true;

    return false;
}

static bool builtin_has(uint32_t inst, uint8_t kind, uint32_t name)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int type = 0;
    int min_args = 0;
    int max_args = 0;
    const bool method = kind == 4;
    const uintptr_t function = inst ? base + t7_addr::maps::CScr_GetFunction : base + t7_addr::maps::Scr_GetFunction;
    const uintptr_t methods = inst ? base + t7_addr::maps::CScr_GetMethod : base + t7_addr::maps::Scr_GetMethod;

    if (!method && ((builtin_lookup_t)function)(name, &type, &min_args, &max_args))
        return true;

    return (method || kind == 1) && ((builtin_lookup_t)methods)(name, &type, &min_args, &max_args);
}

static constexpr uint32_t CHECKED_SCRIPTS = 8192;

static uint64_t g_checked_scripts[CHECKED_SCRIPTS];
static uint32_t g_checked_count = 0;

void t7_usermap::forget_checked_scripts()
{
    memset(g_checked_scripts, 0, sizeof(g_checked_scripts));
    g_checked_count = 0;
}

static bool script_checked(uint32_t inst, uintptr_t script)
{
    const uint64_t key = ((uint64_t)script << 1) | (inst & 1);
    uint32_t slot = export_slot(key) & (CHECKED_SCRIPTS - 1);

    while (g_checked_scripts[slot] && g_checked_scripts[slot] != key)
        slot = (slot + 1) & (CHECKED_SCRIPTS - 1);

    if (g_checked_scripts[slot])
        return true;

    if (g_checked_count < CHECKED_SCRIPTS / 2)
    {
        g_checked_scripts[slot] = key;
        ++g_checked_count;
    }

    return false;
}

static void report_unresolved(uint32_t inst, uintptr_t script)
{
    if (!readable(script, GSC_INCLUDE_COUNT + 1) || *(const uint64_t*)script != GSC_MAGIC)
        return;

    const char* const extension = inst == 1 ? "csc" : "gsc";
    const find_header_t find = (find_header_t)((uintptr_t)get_base_address() + t7_addr::assets::DB_FindXAssetHeader);
    const uint32_t include_count = *(const uint8_t*)(script + GSC_INCLUDE_COUNT);
    const uintptr_t include_table = script + *(const uint32_t*)(script + GSC_INCLUDE_TABLE);
    export_list_t includes[INCLUDES_MAX];
    uint32_t included = 0;

    const uintptr_t script_end = readable_end(script);

    for (uint32_t i = 0; i < include_count && included < INCLUDES_MAX && include_table + 4ull * (i + 1) <= script_end; ++i)
    {
        const char* const include = (const char*)(script + *(const uint32_t*)(include_table + 4ull * i));
        char path[SCRIPT_PATH_SIZE];

        if ((uintptr_t)include >= script_end)
            continue;

        snprintf(path, sizeof(path), "%s.%s", include, extension);

        const uint64_t header = find(SCRIPT_ASSET_TYPE, path, 0, 0);

        if (header && export_list(*(const uintptr_t*)(header + HEADER_BUFFER), &includes[included]))
            ++included;
    }

    export_list_t own;

    export_list(script, &own);

    const bool hashed = export_set_build(&own, includes, included);

    const uint32_t imports = *(const uint16_t*)(script + GSC_IMPORT_COUNT);
    uintptr_t entry = script + *(const uint32_t*)(script + GSC_IMPORT_TABLE);
    const char* const name = (const char*)(script + *(const uint32_t*)(script + GSC_NAME));
    uintptr_t limit = entry < script_end ? script_end : readable_end(entry);

    for (uint32_t i = 0; i < imports; ++i)
    {
        if (entry + IMPORT_HEADER > limit)
        {
            limit = readable_end(entry);

            if (entry + IMPORT_HEADER > limit)
                break;
        }

        const uint32_t function = *(const uint32_t*)entry;
        const uint32_t space = *(const uint32_t*)(entry + 4);
        const uint16_t refs = *(const uint16_t*)(entry + IMPORT_REFS);
        const uint8_t flags = *(const uint8_t*)(entry + IMPORT_FLAGS);
        const uint8_t kind = flags & IMPORT_KIND_MASK;
        bool found = hashed ? export_set_has(function, space) : exports_have(&own, function, space);

        for (uint32_t k = 0; !hashed && !found && k < included; ++k)
            found = exports_have(&includes[k], function, space);

        const bool builtin_allowed = (kind == 1 || kind == 2 || kind == 4) &&
                                     (space == SYSTEM_NAMESPACE_A || space == SYSTEM_NAMESPACE_B || (flags & IMPORT_BUILTIN_FALLBACK));

        if (!found && builtin_allowed)
            found = builtin_has(inst, kind, function);

        if (!found && (kind == 1 || kind == 2 || kind == 4) && builtin_has(inst, kind, function))
        {
            *(uint32_t*)(entry + 4) = SYSTEM_NAMESPACE_A;
            found = true;
        }

        if (!found && g_unresolved_reports < UNRESOLVED_REPORTS_MAX)
        {
            ++g_unresolved_reports;
            log_strict("maps", "%s.%s calls a missing function (%08x::%08x)", readable((uintptr_t)name, 1) ? name : "?", extension, space, function);
        }

        entry += IMPORT_HEADER + 4ull * refs;
    }
}

static char g_linking_script[SCRIPT_PATH_SIZE] = {};
static uintptr_t g_linking = 0;
static uint32_t g_linking_inst = 0;

const char* t7_usermaps_linking_script()
{
    const uintptr_t linking = g_linking;

    if (!linking || !readable(linking, GSC_NAME + sizeof(uint32_t)) || *(const uint64_t*)linking != GSC_MAGIC)
        return nullptr;

    const char* const name = (const char*)(linking + *(const uint32_t*)(linking + GSC_NAME));

    if (!readable((uintptr_t)name, 1))
        return nullptr;

    snprintf(g_linking_script, sizeof(g_linking_script), "%s (%s)", name, g_linking_inst == 1 ? "csc" : "gsc");
    return g_linking_script;
}

uint64_t t7_usermap::Scr_LinkScript_d(HOOK_ARGS)
{
    if (g_custom_level && a2 && !script_checked((uint32_t)a1, (uintptr_t)a2))
        report_unresolved((uint32_t)a1, (uintptr_t)a2);

    g_linking = (uintptr_t)a2;
    g_linking_inst = (uint32_t)a1;

    const uint64_t result = ((hook_passthrough_t)Scr_LinkScript_s)(HOOK_FORWARD);
    const uintptr_t script = (uintptr_t)a2;

    if ((int32_t)result >= 0 || !script || g_link_reports >= LINK_REPORTS_MAX || !readable(script, GSC_INCLUDE_COUNT + 1))
        return result;

    ++g_link_reports;

    if (*(const uint64_t*)script != GSC_MAGIC)
    {
        log_warning("maps", "A script of the map is not for this game version");
        return result;
    }

    const uint32_t count = *(const uint8_t*)(script + GSC_INCLUDE_COUNT);
    const uintptr_t table = script + *(const uint32_t*)(script + GSC_INCLUDE_TABLE);
    const char* const extension = (uint32_t)a1 == 1 ? "csc" : "gsc";
    const find_header_t find = (find_header_t)((uintptr_t)get_base_address() + t7_addr::assets::DB_FindXAssetHeader);
    uint32_t missing = 0;

    for (uint32_t i = 0; i < count && readable(table + 4ull * i, 4); ++i)
    {
        const char* const include = (const char*)(script + *(const uint32_t*)(table + 4ull * i));
        char path[SCRIPT_PATH_SIZE];

        if (!readable((uintptr_t)include, 1))
            continue;

        snprintf(path, sizeof(path), "%s.%s", include, extension);

        if (!find(SCRIPT_ASSET_TYPE, path, 0, 0))
        {
            ++missing;
            log_warning("maps", "A script failed to load: %s is missing", path);
        }
    }

    if (!missing)
        log_warning("maps", "A script failed to load: it calls a missing function");

    return result;
}
