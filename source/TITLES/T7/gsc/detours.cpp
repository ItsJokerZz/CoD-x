#include "TITLES/T7/includes.hpp"

static constexpr char DETOUR_MAGIC[] = "GSIC";
static constexpr uint32_t DETOUR_COUNT = 12;
static constexpr uint32_t DETOUR_HEADER = 16;
static constexpr uint64_t TAIL_MAGIC = 0x52554F5445444354ull;
static constexpr int SCRIPT_TYPE = 54;
static constexpr uint64_t GSC_MAGIC = 0x1C000A0D43534780ull;
static constexpr size_t GSC_INCLUDE_TABLE = 12;
static constexpr size_t GSC_INCLUDE_COUNT = 68;
static constexpr size_t GSC_EXPORT_TABLE = 32;
static constexpr size_t GSC_EXPORT_COUNT = 58;
static constexpr size_t GSC_HEADER = 72;
static constexpr size_t PATH_SIZE = 192;
static constexpr int NOTED_MAX = 256;
static constexpr int ACTIVE_MAX = 1024;
static constexpr int CHAIN_MAX = 1024;
static constexpr int INSTANCES = 2;
static constexpr size_t REFERENCE_ADDRESS = 9;
static constexpr size_t CALL_ADDRESS = 10;
static constexpr uint64_t ADDRESS_ALIGN = 7;
static constexpr const char* MODE_FOLDERS[] = { "zm", "mp", "cp" };
static constexpr uint32_t MODES = sizeof(MODE_FOLDERS) / sizeof(MODE_FOLDERS[0]);
static constexpr size_t MODE_FOLDER_LENGTH = 2;
static constexpr char MAIN_SCRIPT[] = "main";
static constexpr char MENU_MAP[] = "core_frontend";

struct detour_t
{
    uint32_t replacement;
    uint32_t space;
    uint32_t function;
    uint32_t offset;
    uint32_t size;
    char     script[236];
};

static_assert(sizeof(detour_t) == 256, "script detour");

struct tail_t
{
    uint32_t count;
    uint32_t pad;
    uint64_t magic;
};

struct tree_t
{
    const char* name;
    int32_t     length;
    int32_t     pad;
    uint8_t*    buffer;
};

static_assert(sizeof(tree_t) == 24, "ScriptParseTree");

struct gsc_export_entry_t
{
    uint32_t checksum;
    uint32_t offset;
    uint32_t name;
    uint32_t space;
    uint32_t flags;
};

static_assert(sizeof(gsc_export_entry_t) == 20, "script export");

struct gsc_import_entry_t
{
    uint32_t name;
    uint32_t space;
    uint16_t references;
    uint8_t  parameters;
    uint8_t  flags;
    uint32_t offsets[];
};

struct active_t
{
    uintptr_t original;
    uintptr_t replacement;
    uintptr_t script;
    uint32_t  from;
    uint32_t  to;
};

using find_header_t = uint64_t (*)(uint64_t type, const char* name, uint64_t error_if_missing, uint64_t wait);

static char g_noted[NOTED_MAX][PATH_SIZE];
static volatile int g_noted_count = 0;
static int g_running[INSTANCES][NOTED_MAX];
static int g_running_count[INSTANCES] = {};
static active_t g_active[INSTANCES][ACTIVE_MAX];
static int g_active_count[INSTANCES] = {};
static const tree_t* g_chain[CHAIN_MAX];
static void* Scr_ResolveImport_s = nullptr;

uint32_t t7_detours_start(const uint8_t* data, uint32_t length, uint32_t* count)
{
    *count = 0;

    if (length < DETOUR_HEADER || memcmp(data, DETOUR_MAGIC, sizeof(DETOUR_MAGIC) - 1))
        return 0;

    uint32_t records;

    memcpy(&records, data + DETOUR_COUNT, sizeof(records));

    const uint64_t start = DETOUR_HEADER + (uint64_t)records * sizeof(detour_t);

    if (start >= length)
        return 0;

    *count = records;

    return (uint32_t)start;
}

uint32_t t7_detours_tail_size(uint32_t count)
{
    return count ? count * (uint32_t)sizeof(detour_t) + (uint32_t)sizeof(tail_t) + 1 : 0;
}

void t7_detours_write_tail(uint8_t* tail, const uint8_t* data, uint32_t count)
{
    if (!count)
        return;

    const tail_t end = { count, 0, TAIL_MAGIC };
    const size_t records = (size_t)count * sizeof(detour_t);

    memcpy(tail, data + DETOUR_HEADER, records);
    memcpy(tail + records, &end, sizeof(end));
}

static const uint8_t* records_of(const tree_t* tree, uint32_t* count)
{
    if (!readable((uintptr_t)tree, sizeof(tree_t)) || !tree->buffer || tree->length < (int32_t)(GSC_HEADER + sizeof(tail_t)))
        return nullptr;

    const uint8_t* const at = tree->buffer + tree->length - sizeof(tail_t);
    tail_t end;

    if (!readable((uintptr_t)at, sizeof(end)))
        return nullptr;

    memcpy(&end, at, sizeof(end));

    if (end.magic != TAIL_MAGIC || !end.count || (uint64_t)end.count * sizeof(detour_t) + sizeof(tail_t) + GSC_HEADER > (uint64_t)tree->length)
        return nullptr;

    *count = end.count;

    return at - (size_t)end.count * sizeof(detour_t);
}

void t7_detours_note(const char* name, uintptr_t tree)
{
    uint32_t count = 0;

    if (!name || !name[0] || !records_of((const tree_t*)tree, &count))
        return;

    const int noted = g_noted_count;

    for (int i = 0; i < noted; ++i)
        if (!strcasecmp(g_noted[i], name))
            return;

    if (noted >= NOTED_MAX)
        return;

    str_copy(g_noted[noted], PATH_SIZE, name);
    __sync_synchronize();
    g_noted_count = noted + 1;
}

static const tree_t* find_tree(const char* name)
{
    const find_header_t find = (find_header_t)((uintptr_t)get_base_address() + t7_addr::assets::DB_FindXAssetHeader);
    const tree_t* const tree = (const tree_t*)(uintptr_t)find(SCRIPT_TYPE, name, 0, 0);

    if (!tree || !readable((uintptr_t)tree, sizeof(tree_t)) || !readable((uintptr_t)tree->buffer, GSC_HEADER) || *(const uint64_t*)tree->buffer != GSC_MAGIC)
        return nullptr;

    return tree;
}

static uint32_t export_offset(const tree_t* tree, uint32_t name, uint32_t space)
{
    const uint8_t* const script = tree->buffer;
    const uint32_t count = *(const uint16_t*)(script + GSC_EXPORT_COUNT);
    const uint32_t table = *(const uint32_t*)(script + GSC_EXPORT_TABLE);

    if ((uint64_t)table + (uint64_t)count * sizeof(gsc_export_entry_t) > (uint64_t)tree->length)
        return 0;

    const gsc_export_entry_t* const entries = (const gsc_export_entry_t*)(script + table);

    for (uint32_t i = 0; i < count; ++i)
        if (entries[i].name == name && entries[i].space == space)
            return entries[i].offset;

    return 0;
}

static bool map_folder(const char* part, size_t length)
{
    if (length <= MODE_FOLDER_LENGTH || part[MODE_FOLDER_LENGTH] != '_')
        return false;

    for (const char* const mode : MODE_FOLDERS)
        if (!strncasecmp(part, mode, MODE_FOLDER_LENGTH))
            return true;

    return false;
}

static bool mode_folder(const char* part, size_t length)
{
    if (length != MODE_FOLDER_LENGTH)
        return false;

    for (const char* const mode : MODE_FOLDERS)
        if (!strncasecmp(part, mode, MODE_FOLDER_LENGTH))
            return true;

    return false;
}

static bool wanted_here(const char* name, const char* mode, const char* map, bool* map_only)
{
    *map_only = false;

    for (const char* part = name; const char* const end = strchr(part, '/'); part = end + 1)
    {
        const size_t length = (size_t)(end - part);

        if (mode_folder(part, length) && strncasecmp(part, mode, length))
            return false;

        if (!map_folder(part, length))
            continue;

        if (strlen(map) != length || strncasecmp(part, map, length))
            return false;

        *map_only = true;
    }

    return true;
}

static bool includes_ready(const tree_t* tree, const char* name, const char* extension)
{
    int checked = 0;
    int found = 1;

    g_chain[0] = tree;

    while (checked < found)
    {
        const tree_t* const at = g_chain[checked++];
        const uint8_t* const script = at->buffer;
        const uint32_t count = script[GSC_INCLUDE_COUNT];
        const uint32_t table = *(const uint32_t*)(script + GSC_INCLUDE_TABLE);

        if ((uint64_t)table + 4ull * count > (uint64_t)at->length)
            return false;

        for (uint32_t i = 0; i < count; ++i)
        {
            const uint32_t text = *(const uint32_t*)(script + table + 4ull * i);
            char path[PATH_SIZE];

            if (text >= (uint32_t)at->length)
                return false;

            snprintf(path, sizeof(path), "%s%s", (const char*)(script + text), extension);

            const tree_t* const next = find_tree(path);

            if (!next)
            {
                log_warning("gsc", "%s is not used in this match: %s is missing (included by %s)", name, path, at->name ? at->name : name);
                return false;
            }

            int known = 0;

            while (known < found && g_chain[known] != next)
                ++known;

            if (known == found && found < CHAIN_MAX)
                g_chain[found++] = next;
        }
    }

    return true;
}

static void activate(int instance, const char* name)
{
    const tree_t* const tree = find_tree(name);
    uint32_t count = 0;
    const uint8_t* const records = tree ? records_of(tree, &count) : nullptr;

    if (!records)
        return;

    active_t* const active = g_active[instance];
    int missing = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        detour_t detour;

        memcpy(&detour, records + (size_t)i * sizeof(detour_t), sizeof(detour));
        detour.script[sizeof(detour.script) - 1] = 0;

        const tree_t* const target = detour.script[0] ? find_tree(detour.script) : nullptr;
        const uint32_t offset = target ? export_offset(target, detour.function, detour.space) : 0;

        if (!offset || detour.offset >= (uint32_t)tree->length)
        {
            ++missing;
            continue;
        }

        const uintptr_t original = (uintptr_t)target->buffer + offset;
        int at = 0;

        while (at < g_active_count[instance] && active[at].original != original)
            ++at;

        if (at >= ACTIVE_MAX)
            break;

        active[at] = { original, (uintptr_t)tree->buffer + detour.offset, (uintptr_t)tree->buffer, detour.offset, detour.offset + detour.size };

        if (at == g_active_count[instance])
            ++g_active_count[instance];
    }

    log_info("gsc", "%s replaces %u of the game's functions", name, count - (uint32_t)missing);

    if (missing)
        log_strict("gsc", "%s: %d functions it replaces are not in this match", name, missing);
}

void t7_detours_collect(int instance)
{
    if (instance < 0 || instance >= INSTANCES)
        return;

    g_active_count[instance] = 0;
    g_running_count[instance] = 0;

    if (!g_noted_count || !Scr_ResolveImport_s)
        return;

    char map[PATH_SIZE];

    if (!t7_dvar_read("mapname", map, sizeof(map)))
        map[0] = 0;

    if (!strcasecmp(map, MENU_MAP))
        return;

    const uint32_t mode = *(const uint32_t*)((uintptr_t)get_base_address() + t7_addr::client::sessionModes) & 0xF;

    if (mode >= MODES)
        return;

    const char* const extension = instance ? ".csc" : ".gsc";

    for (int pass = 0; pass < 2; ++pass)
        for (int i = 0; i < g_noted_count; ++i)
        {
            const size_t length = strlen(g_noted[i]);
            bool map_only = false;

            if (length <= 4 || strcasecmp(g_noted[i] + length - 4, extension))
                continue;

            if (!wanted_here(g_noted[i], MODE_FOLDERS[mode], map, &map_only) || map_only != (pass == 1))
                continue;

            const tree_t* const tree = find_tree(g_noted[i]);

            if (!tree || !includes_ready(tree, g_noted[i], extension))
                continue;

            g_running[instance][g_running_count[instance]++] = i;
            activate(instance, g_noted[i]);
        }
}

static bool main_script_of(const char* name, const char* extension, char* out, size_t size)
{
    for (const char* part = name; const char* const end = strchr(part, '/'); part = end + 1)
    {
        if (!mode_folder(part, (size_t)(end - part)))
            continue;

        char path[PATH_SIZE];

        snprintf(path, sizeof(path), "%.*s%s%s", (int)(part - name), name, MAIN_SCRIPT, extension);

        if (!find_tree(path))
            return false;

        str_copy(out, size, path);
        out[strlen(out) - strlen(extension)] = 0;

        return true;
    }

    return false;
}

void t7_detours_load(int instance, t7_script_loader_t load)
{
    if (instance < 0 || instance >= INSTANCES)
        return;

    const char* const extension = instance ? ".csc" : ".gsc";
    char last_main[PATH_SIZE] = "";

    for (int i = 0; i < g_running_count[instance]; ++i)
    {
        const char* const name = g_noted[g_running[instance][i]];
        char base[PATH_SIZE];

        if (main_script_of(name, extension, base, sizeof(base)) && strcasecmp(base, last_main))
        {
            str_copy(last_main, sizeof(last_main), base);
            load(instance, base);
        }

        str_copy(base, sizeof(base), name);
        base[strlen(base) - strlen(extension)] = 0;
        load(instance, base);
    }
}

static uint64_t Scr_ResolveImport_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)Scr_ResolveImport_s)(HOOK_FORWARD);
    const uint32_t instance = (uint32_t)a1;

    if (!(uint8_t)result || instance >= INSTANCES || !g_active_count[instance])
        return result;

    const uintptr_t script = (uintptr_t)a2;
    const gsc_import_entry_t* const import = (const gsc_import_entry_t*)a3;
    const uint64_t address_at = (uint8_t)a5 ? REFERENCE_ADDRESS : CALL_ADDRESS;
    const active_t* const active = g_active[instance];
    const active_t* found = nullptr;

    for (uint32_t i = 0; i < import->references; ++i)
    {
        const uint32_t offset = import->offsets[i];
        uintptr_t* const address = (uintptr_t*)(script + ((offset + address_at) & ~ADDRESS_ALIGN));

        if (!i)
        {
            for (int k = 0; k < g_active_count[instance] && !found; ++k)
                if (active[k].original == *address)
                    found = &active[k];

            if (!found)
                break;
        }

        if (script == found->script && offset >= found->from && offset < found->to)
            continue;

        *address = found->replacement;
    }

    return result;
}

bool t7_detours_install()
{
    if (!HOOK(Scr_ResolveImport, (uintptr_t)get_base_address() + t7_addr::maps::Scr_ResolveImport))
    {
        log_error("gsc", "Mods can't replace single functions, a hook failed.");
        return false;
    }

    return true;
}
