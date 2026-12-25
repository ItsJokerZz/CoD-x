#include "TITLES/T7/includes.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/gsc/compile.hpp"
#include "SHARED/net/json.hpp"
#include "TITLES/T7/gsc/compile.hpp"
#include "TITLES/T7/gsc/scripts.hpp"

#include <strings.h>

static constexpr int SCRIPTS_MAX = 128;
static constexpr int ROOTS_MAX = 2 * SANDBOX_ROOT_COUNT + T7_MODS_MAX;
static constexpr size_t FILE_MAX = 4 * 1024 * 1024;
static constexpr size_t NAME_SIZE = 192;
static constexpr size_t VALUE_SIZE = 64;
static constexpr int INSTANCE_SERVER = 0;
static constexpr int INSTANCE_CLIENT = 1;
static constexpr char FIRST_SCRIPT[] = "scripts/codescripts/delete";
static constexpr char MODS_LEAF[] = "mods";
static constexpr char RAW_LEAF[] = "/raw/scripts";
static constexpr char COMPILED_LEAF[] = "/compiled";
static constexpr char SCRIPTS_LEAF[] = "scripts";
static constexpr char RAW_FOLDER[] = "raw";
static constexpr char COMPILED_FOLDER[] = "compiled";
static constexpr const char* MOD_INFO_FILES[] = { "workshop.json", "info.json" };
static constexpr int MODS_MAX = 32;
static constexpr size_t MOD_INFO_MAX = 64 * 1024;
static constexpr size_t MOD_TITLE_SIZE = 128;
static constexpr size_t MOD_TEXT_SIZE = 512;
static constexpr uint8_t MAGIC[] = { 0x80, 'G', 'S', 'C', 0x0D, 0x0A, 0x00 };

enum kind_t : uint8_t
{
    KIND_SOURCE,
    KIND_PC,
    KIND_CONSOLE,
};

struct parse_tree_t
{
    const char* name;
    int32_t len;
    int32_t pad;
    uint8_t* buffer;
};

static_assert(sizeof(parse_tree_t) == 24, "ScriptParseTree");

struct script_t
{
    char name[NAME_SIZE];
    char path[SANDBOX_PATH_SIZE];
    bool client;
    bool run;
    bool ready;
    bool failed;
    kind_t kind;
    parse_tree_t tree;
};

struct root_t
{
    char path[SANDBOX_PATH_SIZE];
    bool raw;
};

struct scan_t
{
    const root_t* root;
    char dir[SANDBOX_PATH_SIZE];
    char rel[SANDBOX_PATH_SIZE];
    bool run;
    bool recurse;
};

struct script_mod_t
{
    char folder[64];
    char path[SANDBOX_PATH_SIZE];
    char title[MOD_TITLE_SIZE];
    char description[MOD_TEXT_SIZE];
    bool raw;
};

struct source_scan_t
{
    char dir[SANDBOX_PATH_SIZE];
    int depth;
    bool found;
};

struct mod_scan_t
{
    const char* root;
};

using load_script_t = uint64_t (*)(HOOK_ARGS);

static script_t* g_scripts = nullptr;
static int g_count = 0;
static root_t g_roots[ROOTS_MAX];
static int g_root_count = 0;
static volatile bool g_serving = false;
static bool g_client_pending = false;
static void* Scr_LoadScript_s = nullptr;
static script_mod_t* g_mods = nullptr;
static int g_mod_count = 0;

static bool ends_with_nocase(const char* text, const char* suffix)
{
    const size_t length = strlen(text);
    const size_t tail = strlen(suffix);

    return length >= tail && !strcasecmp(text + length - tail, suffix);
}

static script_t* find_script(const char* name)
{
    for (int i = 0; i < g_count; ++i)
        if (!strcasecmp(g_scripts[i].name, name))
            return &g_scripts[i];

    return nullptr;
}

static void clear_scripts()
{
    g_serving = false;

    for (int i = 0; i < g_count; ++i)
        codx_free(g_scripts[i].tree.buffer);

    g_count = 0;
}

static bool script_kind(const char* entry, bool raw, kind_t* kind, bool* client, size_t* trim)
{
    static constexpr struct
    {
        const char* suffix;
        kind_t kind;
        bool client;
        bool raw_only;
    } KINDS[] = {
        { ".gscbin", KIND_CONSOLE, false, false },
        { ".cscbin", KIND_CONSOLE, true, false },
        { ".gscc", KIND_PC, false, false },
        { ".cscc", KIND_PC, true, false },
        { ".gsc", KIND_SOURCE, false, false },
        { ".csc", KIND_SOURCE, true, false },
    };

    for (const auto& known : KINDS)
    {
        if (!ends_with_nocase(entry, known.suffix))
            continue;

        *kind = known.kind == KIND_SOURCE && !raw ? KIND_PC : known.kind;
        *client = known.client;
        *trim = strlen(known.suffix);
        return true;
    }

    return false;
}

static void add_script(const scan_t& scan, const char* entry)
{
    kind_t kind;
    bool client;
    size_t trim;

    if (!script_kind(entry, scan.root->raw, &kind, &client, &trim))
        return;

    char name[NAME_SIZE];
    const int length = snprintf(name, sizeof(name), "%s/%.*s.%s", scan.rel, (int)(strlen(entry) - trim), entry, client ? "csc" : "gsc");

    if (length <= 0 || length >= (int)sizeof(name))
        return;

    char path[SANDBOX_PATH_SIZE];

    if (snprintf(path, sizeof(path), "%s/%s", scan.dir, entry) >= (int)sizeof(path))
        return;

    script_t* const known = find_script(name);

    if (known)
    {
        known->run = known->run || scan.run;
        return;
    }

    if (g_count >= SCRIPTS_MAX)
    {
        log_warning("gsc", "Script '%s' skipped, only %d scripts can load.", path, SCRIPTS_MAX);
        return;
    }

    script_t& script = g_scripts[g_count++];
    memset(&script, 0, sizeof(script));
    str_copy(script.name, sizeof(script.name), name);
    str_copy(script.path, sizeof(script.path), path);
    script.client = client;
    script.run = scan.run;
    script.kind = kind;
}

static void scan_folder(const root_t& root, const char* sub, bool run, bool recurse);

static bool scan_entry(const char* entry, bool is_dir, void* user)
{
    const scan_t& scan = *(const scan_t*)user;

    if (entry[0] == '.')
        return true;

    if (!is_dir)
    {
        add_script(scan, entry);
        return true;
    }

    if (!scan.recurse)
        return true;

    char sub[SANDBOX_PATH_SIZE];
    const char* const rel = scan.rel + sizeof(SCRIPTS_LEAF) - 1;

    if (snprintf(sub, sizeof(sub), "%s%s%s", rel[0] == '/' ? rel + 1 : rel, rel[0] ? "/" : "", entry) < (int)sizeof(sub))
        scan_folder(*scan.root, sub, scan.run, true);

    return true;
}

static void scan_folder(const root_t& root, const char* sub, bool run, bool recurse)
{
    scan_t scan = {};
    scan.root = &root;
    scan.run = run;
    scan.recurse = recurse;

    if (sub[0])
    {
        if (snprintf(scan.dir, sizeof(scan.dir), "%s/%s", root.path, sub) >= (int)sizeof(scan.dir) ||
            snprintf(scan.rel, sizeof(scan.rel), "%s/%s", SCRIPTS_LEAF, sub) >= (int)sizeof(scan.rel))
            return;
    }
    else
    {
        str_copy(scan.dir, sizeof(scan.dir), root.path);
        str_copy(scan.rel, sizeof(scan.rel), SCRIPTS_LEAF);
    }

    if (dir_exists(scan.dir))
        dir_each(scan.dir, scan_entry, &scan);
}

static void add_root(const char* base, const char* leaf, bool raw)
{
    if (g_root_count >= ROOTS_MAX)
        return;

    root_t& root = g_roots[g_root_count];

    if (snprintf(root.path, sizeof(root.path), "%s%s", base, leaf) < (int)sizeof(root.path))
    {
        root.raw = raw;
        ++g_root_count;
    }
}

static void read_mod_info(script_mod_t& mod)
{
    for (const char* file : MOD_INFO_FILES)
    {
        char path[SANDBOX_PATH_SIZE];
        size_t size = 0;

        if (snprintf(path, sizeof(path), "%s/%s", mod.path, file) >= (int)sizeof(path))
            continue;

        uint8_t* const data = file_exists(path) ? file_read_all(path, MOD_INFO_MAX, &size) : nullptr;

        if (!data)
            continue;

        json_t json;
        char key[32];

        json_init(&json, (const char*)data, size);

        if (json_object(&json))
        {
            while (json_member(&json, key, sizeof(key)))
            {
                bool read = false;

                if (!strcasecmp(key, "Title") || !strcasecmp(key, "name"))
                    read = json_string(&json, mod.title, sizeof(mod.title));
                else if (!strcasecmp(key, "Description"))
                    read = json_string(&json, mod.description, sizeof(mod.description));

                if (!read && !json_skip(&json))
                    break;
            }
        }

        codx_free(data);
        return;
    }
}

static bool each_source(const char* entry, bool is_dir, void* user)
{
    source_scan_t& scan = *(source_scan_t*)user;

    if (entry[0] == '.')
        return true;

    if (!is_dir)
    {
        scan.found = ends_with_nocase(entry, ".gsc") || ends_with_nocase(entry, ".csc");
        return !scan.found;
    }

    if (scan.depth >= 8)
        return true;

    source_scan_t inner = {};
    inner.depth = scan.depth + 1;

    if (snprintf(inner.dir, sizeof(inner.dir), "%s/%s", scan.dir, entry) >= (int)sizeof(inner.dir))
        return true;

    dir_each(inner.dir, each_source, &inner);
    scan.found = inner.found;
    return !scan.found;
}

static bool has_source(const char* path)
{
    source_scan_t scan = {};
    str_copy(scan.dir, sizeof(scan.dir), path);
    dir_each(scan.dir, each_source, &scan);
    return scan.found;
}

static bool each_mod(const char* entry, bool is_dir, void* user)
{
    const mod_scan_t& scan = *(const mod_scan_t*)user;

    if (!is_dir || entry[0] == '.' || !strcasecmp(entry, RAW_FOLDER) || !strcasecmp(entry, COMPILED_FOLDER) || g_mod_count >= MODS_MAX)
        return true;

    for (int i = 0; i < g_mod_count; ++i)
        if (!strcasecmp(g_mods[i].folder, entry))
            return true;

    char scripts[SANDBOX_PATH_SIZE];

    if (snprintf(scripts, sizeof(scripts), "%s/%s/%s", scan.root, entry, SCRIPTS_LEAF) >= (int)sizeof(scripts) || !dir_exists(scripts))
        return true;

    script_mod_t& mod = g_mods[g_mod_count];
    memset(&mod, 0, sizeof(mod));
    str_copy(mod.folder, sizeof(mod.folder), entry);
    snprintf(mod.path, sizeof(mod.path), "%s/%s", scan.root, entry);
    read_mod_info(mod);
    mod.raw = has_source(scripts);

    if (!mod.title[0])
        str_copy(mod.title, sizeof(mod.title), entry);

    ++g_mod_count;
    return true;
}

int t7_gsc_scan_mods()
{
    if (!g_mods)
        g_mods = (script_mod_t*)codx_malloc(sizeof(script_mod_t) * MODS_MAX);

    g_mod_count = 0;

    if (!g_mods)
        return 0;

    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int count = sandbox_title_folders(MODS_LEAF, roots, SANDBOX_ROOT_COUNT);

    for (int i = 0; i < count; ++i)
    {
        mod_scan_t scan = { roots[i].path };

        if (dir_exists(roots[i].path))
            dir_each(roots[i].path, each_mod, &scan);
    }

    return g_mod_count;
}

const char* t7_gsc_mod(int index, const char** title, const char** description, bool* raw)
{
    if (!g_mods || index < 0 || index >= g_mod_count)
        return nullptr;

    *title = g_mods[index].title;
    *description = g_mods[index].description;
    *raw = g_mods[index].raw;
    return g_mods[index].folder;
}

const char* t7_gsc_mod_place(int index)
{
    return g_mods && index >= 0 && index < g_mod_count ? g_mods[index].path : nullptr;
}

const char* t7_gsc_mod_path(const char* folder)
{
    t7_gsc_scan_mods();

    for (int i = 0; folder && i < g_mod_count; ++i)
        if (!strcasecmp(g_mods[i].folder, folder))
            return g_mods[i].path;

    return t7_usermaps_mod_path(folder);
}

static void dvar_value(const char* name, char* out, size_t size)
{
    if (!t7_dvar_read(name, out, size) || strchr(out, '/') || strstr(out, ".."))
        out[0] = 0;
}

static const char* mode_folder(const char* map)
{
    if (!strncasecmp(map, "zm_", 3))
        return "zm";

    if (!strncasecmp(map, "cp_", 3))
        return "cp";

    return "mp";
}

static void scan_roots()
{
    sandbox_path_t mods[SANDBOX_ROOT_COUNT];
    const int mods_count = sandbox_title_folders(MODS_LEAF, mods, SANDBOX_ROOT_COUNT);
    char map[VALUE_SIZE];
    char gametype[VALUE_SIZE];
    char sub[SANDBOX_PATH_SIZE];

    g_root_count = 0;

    t7_mod_list_t chosen;
    t7_mods_chosen(&chosen);

    if (chosen.count)
        t7_gsc_scan_mods();

    for (int wanted = 0; wanted < chosen.count; ++wanted)
    {
        const char* const folder = chosen.names[wanted];
        bool found = false;

        for (int i = 0; i < g_mod_count && !found; ++i)
        {
            if (strcasecmp(g_mods[i].folder, folder))
                continue;

            char leaf[SANDBOX_PATH_SIZE];
            snprintf(leaf, sizeof(leaf), "/%s", SCRIPTS_LEAF);
            add_root(g_mods[i].path, leaf, true);
            found = true;
            log_info("gsc", "Loading mod %s", g_mods[i].path);
        }

        if (!found)
            log_info("gsc", "Mod '%s' has no scripts folder.", folder);
    }

    for (int i = 0; i < mods_count; ++i)
        add_root(mods[i].path, RAW_LEAF, true);

    for (int i = 0; i < mods_count; ++i)
        add_root(mods[i].path, COMPILED_LEAF, false);

    dvar_value("mapname", map, sizeof(map));
    dvar_value("g_gametype", gametype, sizeof(gametype));

    const char* const mode = mode_folder(map);

    for (int i = 0; i < g_root_count; ++i)
    {
        scan_folder(g_roots[i], "", true, false);
        scan_folder(g_roots[i], mode, true, false);

        if (map[0] && snprintf(sub, sizeof(sub), "%s/%s", mode, map) < (int)sizeof(sub))
            scan_folder(g_roots[i], sub, true, true);

        if (gametype[0] && strcasecmp(gametype, map) && snprintf(sub, sizeof(sub), "%s/%s", mode, gametype) < (int)sizeof(sub))
            scan_folder(g_roots[i], sub, true, true);

        if (map[0])
            scan_folder(g_roots[i], map, true, true);
    }

    for (int i = 0; i < g_root_count; ++i)
        scan_folder(g_roots[i], "", false, true);
}

static bool read_text(const char* path, char** text, size_t* size)
{
    if (!path || !path[0] || strstr(path, ".."))
        return false;

    char clean[SANDBOX_PATH_SIZE];
    str_copy(clean, sizeof(clean), path);

    for (char* c = clean; *c; ++c)
        if (*c == '\\')
            *c = '/';

    for (int i = 0; i < g_root_count; ++i)
    {
        if (!g_roots[i].raw)
            continue;

        char full[SANDBOX_PATH_SIZE];
        const size_t root = strlen(g_roots[i].path);
        const size_t leaf = sizeof(SCRIPTS_LEAF);

        if (root < leaf)
            continue;

        if (snprintf(full, sizeof(full), "%.*s/%s", (int)(root - leaf), g_roots[i].path, clean) >= (int)sizeof(full) || !file_exists(full))
            continue;

        *text = (char*)file_read_all(full, FILE_MAX, size);
        return *text != nullptr;
    }

    return false;
}

static bool is_compiled(const uint8_t* data, size_t size)
{
    return size > sizeof(MAGIC) && !memcmp(data, MAGIC, sizeof(MAGIC));
}

static bool build(script_t& script)
{
    size_t size = 0;
    uint8_t* const data = file_read_all(script.path, FILE_MAX, &size);
    char error[GSC_ERROR_SIZE];

    if (!data || !size)
    {
        codx_free(data);
        output_script_error(script.path, "the file could not be read");
        return false;
    }

    kind_t kind = script.kind;

    if (kind == KIND_SOURCE && is_compiled(data, size))
        kind = KIND_PC;

    if (kind == KIND_SOURCE)
    {
        uint8_t* compiled = nullptr;
        size_t compiled_size = 0;
        const bool built = t7_gsc_compile(script.name, (const char*)data, size, &compiled, &compiled_size, error, sizeof(error));

        codx_free(data);

        if (!built)
        {
            output_script_error(script.path, error);
            return false;
        }

        script.tree.buffer = compiled;
        script.tree.len = (int32_t)compiled_size;
        return true;
    }

    if (!is_compiled(data, size))
    {
        codx_free(data);
        output_script_error(script.path, "not a compiled script of this game");
        return false;
    }

    if (kind == KIND_PC && !t7_gsc_from_pc(data, size, error, sizeof(error)))
    {
        codx_free(data);
        output_script_error(script.path, error);
        return false;
    }

    script.tree.buffer = data;
    script.tree.len = (int32_t)size;
    return true;
}

static void prepare()
{
    clear_scripts();

    if (!g_scripts)
        g_scripts = (script_t*)codx_malloc(sizeof(script_t) * SCRIPTS_MAX);

    if (!g_scripts)
    {
        log_error("gsc", "Out of memory for the custom scripts.");
        return;
    }

    gsc_set_readers(read_text, nullptr);
    scan_roots();

    int ready = 0;

    for (int i = 0; i < g_count; ++i)
    {
        script_t& script = g_scripts[i];

        script.tree.name = script.name;
        script.ready = build(script);
        script.failed = !script.ready;

        if (script.ready)
            ++ready;
    }

    gsc_set_readers(nullptr, nullptr);
    g_serving = ready > 0;
}

static void load_one(int instance, const char* base)
{
    output_script_loading(base);
    ((load_script_t)Scr_LoadScript_s)((uint64_t)instance, (uint64_t)base, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0);
}

static void load_all(int instance)
{
    for (int i = 0; i < g_count; ++i)
    {
        script_t& script = g_scripts[i];

        if (!script.ready || !script.run || script.client != (instance == INSTANCE_CLIENT))
            continue;

        char base[NAME_SIZE];
        str_copy(base, sizeof(base), script.name);
        base[strlen(base) - 4] = 0;

        load_one(instance, base);
    }
}

static uint64_t Scr_LoadScript_d(HOOK_ARGS)
{
    const int instance = (int)a1;
    const char* const name = (const char*)a2;
    const bool first = name && !strcmp(name, FIRST_SCRIPT);

    if (first && instance == INSTANCE_SERVER)
    {
        prepare();
        g_client_pending = true;
    }
    else if (first && instance == INSTANCE_CLIENT)
    {
        if (!g_client_pending)
            prepare();

        g_client_pending = false;
    }

    if (first)
        t7_detours_collect(instance);

    const uint64_t result = ((load_script_t)Scr_LoadScript_s)(HOOK_FORWARD);

    if (first && g_serving && (instance == INSTANCE_SERVER || instance == INSTANCE_CLIENT))
        load_all(instance);

    if (first)
        t7_detours_load(instance, load_one);

    return result;
}

uint64_t t7_gsc_find(const char* name)
{
    if (!g_serving || !name)
        return 0;

    const script_t* const script = find_script(name);

    return script && script->ready ? (uint64_t)&script->tree : 0;
}

bool t7_gsc_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (!HOOK(Scr_LoadScript, base + t7_addr::maps::Scr_LoadScript))
    {
        log_error("gsc", "Custom scripts do not load, a hook failed.");
        return false;
    }

    return t7_detours_install();
}
