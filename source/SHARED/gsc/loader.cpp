#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/gsc/mods.hpp"
#include "SHARED/gsc/loader.hpp"

static constexpr uint32_t PMEM_ALIGN = 4;
static constexpr uint32_t PMEM_TYPE = 1;
static constexpr int32_t PMEM_SOURCE_SCRIPT = 5;
static constexpr int SCRIPTS_MAX = 128;
static constexpr size_t FILE_MAX = 4 * 1024 * 1024;
static constexpr size_t ERROR_SIZE = 512;
static constexpr size_t DVAR_VALUE_SIZE = 64;
static constexpr char SCRIPTS_LEAF[] = "scripts";
static constexpr char MODS_LEAF[] = "mods";
static constexpr char RAW_LEAF[] = "raw";
static constexpr char COMPILED_LEAF[] = "compiled";
static constexpr char MP_LEAF[] = "mp";
static constexpr char SOURCE_EXTENSION[] = ".gsc";
static constexpr char PACKED_EXTENSION[] = ".gscbin";

struct script_file_t
{
    const char* name;
    int32_t compressed_len;
    int32_t len;
    int32_t bytecode_len;
    int32_t reserved;
    const char* buffer;
    uint8_t* bytecode;
};

static_assert(offsetof(script_file_t, compressed_len) == 8, "ScriptFile compressedLen");
static_assert(offsetof(script_file_t, bytecode_len) == 16, "ScriptFile bytecodeLen");
static_assert(offsetof(script_file_t, buffer) == 24, "ScriptFile buffer");
static_assert(offsetof(script_file_t, bytecode) == 32, "ScriptFile bytecode");

struct script_t
{
    char name[SANDBOX_PATH_SIZE];
    char path[SANDBOX_PATH_SIZE];
    bool source;
    bool ready;
    const unsigned char* text;
    size_t text_size;
    int32_t main;
    int32_t init;
    uint8_t* buffer;
    script_file_t asset;
};

struct scan_t
{
    int root;
    char dir[SANDBOX_PATH_SIZE];
    char rel[SANDBOX_PATH_SIZE];
};

using find_asset_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);
using load_script_t = int32_t (*)(const char* name);
using function_handle_t = int32_t (*)(const char* name, uint32_t token);
using exec_thread_t = uint16_t (*)(int32_t handle, uint32_t params);
using free_thread_t = void (*)(uint32_t thread);
using pmem_alloc_t = void* (*)(uint32_t size, uint32_t align, uint32_t type, int32_t source);
using void_fn_t = void (*)();
using is_default_t = int32_t (*)(uint32_t type, const char* name);

static uintptr_t g_base = 0;
static script_t* g_scripts = nullptr;
static int g_count = 0;
static sandbox_path_t g_roots[2 * SANDBOX_ROOT_COUNT + 2];
static bool g_root_source[2 * SANDBOX_ROOT_COUNT + 2];
static int g_root_count = 0;
static const iw_gsc_builtin_t* g_builtins = nullptr;
static int g_builtin_count = 0;
static constexpr char BUILTIN_PATH[] = "CoD-x.sprx";

static void* GScr_LoadGameTypeScript_s = nullptr;
static void* G_LoadStructs_s = nullptr;
static void* Scr_LoadLevel_s = nullptr;
static void* DB_IsXAssetDefault_s = nullptr;

static bool ends_with_nocase(const char* text, const char* suffix)
{
    const size_t length = strlen(text);
    const size_t tail = strlen(suffix);
    return length >= tail && str_equals_nocase(text + length - tail, suffix);
}

static script_t* find_script(const char* name)
{
    if (!name || !g_scripts)
        return nullptr;

    for (int i = 0; i < g_count; ++i)
    {
        if (path_equals_nocase(g_scripts[i].name, name))
            return &g_scripts[i];
    }

    return nullptr;
}

static script_t* find_ready(const char* name)
{
    script_t* const script = find_script(name);
    return script && script->ready ? script : nullptr;
}

static void clear_scripts()
{
    for (int i = 0; i < g_count; ++i)
        codx_free(g_scripts[i].buffer);

    g_count = 0;
}

static void add_script(const char* name, const char* path, bool source)
{
    script_t* const known = find_script(name);

    if (known)
    {
        log_info("gsc", "%s skipped, %s is loaded first", path, known->path);
        return;
    }

    if (g_count >= SCRIPTS_MAX)
    {
        log_warning("gsc", "%s skipped, only %d scripts can load", path, SCRIPTS_MAX);
        return;
    }

    script_t& script = g_scripts[g_count++];
    memset(&script, 0, sizeof(script));
    str_copy(script.name, sizeof(script.name), name);
    str_copy(script.path, sizeof(script.path), path);
    script.source = source;
}

static bool scan_entry(const char* entry, bool is_dir, void* user)
{
    const scan_t& scan = *(const scan_t*)user;
    char path[SANDBOX_PATH_SIZE];

    if (snprintf(path, sizeof(path), "%s/%s", scan.dir, entry) >= (int)sizeof(path))
        return true;

    if (is_dir)
        return true;

    const bool source = g_root_source[scan.root];

    if (!ends_with_nocase(entry, source ? SOURCE_EXTENSION : PACKED_EXTENSION))
        return true;

    char name[SANDBOX_PATH_SIZE];
    const int length = snprintf(name, sizeof(name), "%s/%s", scan.rel, entry);

    if (length <= 0 || length >= (int)sizeof(name))
        return true;

    name[length - (source ? sizeof(SOURCE_EXTENSION) : sizeof(PACKED_EXTENSION)) + 1] = 0;
    add_script(name, path, source);
    return true;
}

static void add_root(const char* base, const char* leaf, bool source)
{
    sandbox_path_t& root = g_roots[g_root_count];

    if (snprintf(root.path, sizeof(root.path), "%s%s", base, leaf) < (int)sizeof(root.path))
        g_root_source[g_root_count++] = source;
}

static void scan_folder(int root, const char* sub)
{
    scan_t scan = {};
    scan.root = root;

    if (sub[0])
    {
        if (snprintf(scan.dir, sizeof(scan.dir), "%s/%s", g_roots[root].path, sub) >= (int)sizeof(scan.dir) ||
            snprintf(scan.rel, sizeof(scan.rel), "%s/%s", SCRIPTS_LEAF, sub) >= (int)sizeof(scan.rel))
            return;
    }
    else
    {
        str_copy(scan.dir, sizeof(scan.dir), g_roots[root].path);
        str_copy(scan.rel, sizeof(scan.rel), SCRIPTS_LEAF);
    }

    if (dir_exists(scan.dir))
        dir_each(scan.dir, scan_entry, &scan);
}

static void dvar_value(const char* name, char* out, size_t size)
{
    out[0] = 0;

    if (!iw_dvar_text(iw_dvar_find(name), IW_DVAR_CURRENT, out, size) || strchr(out, '/') || strstr(out, ".."))
        out[0] = 0;
}

static void scan_roots()
{
    sandbox_path_t mods[SANDBOX_ROOT_COUNT];
    const int mods_count = sandbox_title_folders(MODS_LEAF, mods, SANDBOX_ROOT_COUNT);
    char raw_leaf[SANDBOX_PATH_SIZE];
    char compiled_leaf[SANDBOX_PATH_SIZE];
    char map[DVAR_VALUE_SIZE];
    char gametype[DVAR_VALUE_SIZE];
    char sub[SANDBOX_PATH_SIZE];

    g_root_count = 0;

    snprintf(raw_leaf, sizeof(raw_leaf), "/%s/%s", RAW_LEAF, SCRIPTS_LEAF);
    snprintf(compiled_leaf, sizeof(compiled_leaf), "/%s", COMPILED_LEAF);

    const char* const chosen = iw_mods_loaded_path();

    if (chosen)
    {
        char chosen_leaf[SANDBOX_PATH_SIZE];
        snprintf(chosen_leaf, sizeof(chosen_leaf), "/%s", SCRIPTS_LEAF);
        add_root(chosen, chosen_leaf, true);
        add_root(chosen, chosen_leaf, false);
    }

    for (int i = 0; i < mods_count; ++i)
        add_root(mods[i].path, raw_leaf, true);

    for (int i = 0; i < mods_count; ++i)
        add_root(mods[i].path, compiled_leaf, false);

    dvar_value("mapname", map, sizeof(map));
    dvar_value("g_gametype", gametype, sizeof(gametype));

    for (int i = 0; i < g_root_count; ++i)
    {
        scan_folder(i, "");
        scan_folder(i, MP_LEAF);

        if (map[0] && snprintf(sub, sizeof(sub), "%s/%s", MP_LEAF, map) < (int)sizeof(sub))
            scan_folder(i, sub);

        if (gametype[0] && strcasecmp(gametype, map) && snprintf(sub, sizeof(sub), "%s/%s", MP_LEAF, gametype) < (int)sizeof(sub))
            scan_folder(i, sub);
    }
}

static bool read_text(const char* path, char** text, size_t* size)
{
    if (!path || !path[0])
        return false;

    for (int i = 0; i < g_root_count; ++i)
    {
        if (!g_root_source[i])
            continue;

        char full[SANDBOX_PATH_SIZE];
        const size_t root = strlen(g_roots[i].path);
        const size_t leaf = sizeof(SCRIPTS_LEAF);

        if (root < leaf)
            continue;

        if (snprintf(full, sizeof(full), "%.*s/%s", (int)(root - leaf), g_roots[i].path, path) >= (int)sizeof(full) || !file_exists(full))
            continue;

        *text = (char*)file_read_all(full, FILE_MAX, size);
        return *text != nullptr;
    }

    return false;
}

static uint8_t* copy_bytes(const void* data, size_t size)
{
    uint8_t* const copy = (uint8_t*)codx_malloc(size + 1);

    if (copy)
    {
        memcpy(copy, data, size);
        copy[size] = 0;
    }

    return copy;
}

static bool read_asset(const script_file_t* file, gsc_output_t* out)
{
    if (!file || !file->buffer || !file->bytecode || file->len < 0 || file->bytecode_len <= 0)
        return false;

    if (file->compressed_len > 0)
    {
        if (!gsc_zlib_unpack((const uint8_t*)file->buffer, (size_t)file->compressed_len, (size_t)file->len, &out->stack))
            return false;
    }
    else
    {
        out->stack = copy_bytes(file->buffer, (size_t)file->len);
    }

    out->bytecode = copy_bytes(file->bytecode, (size_t)file->bytecode_len);
    out->stack_size = (size_t)file->len;
    out->bytecode_size = (size_t)file->bytecode_len;
    return out->stack && out->bytecode;
}

static bool read_binary(const char* name, gsc_output_t* out)
{
    const script_t* const script = find_ready(name);

    if (script)
        return read_asset(&script->asset, out);

    const uint64_t header = ((find_asset_t)(g_base + g_iw->DB_FindXAssetHeader))(g_iw->asset_scriptfile, name, 0);

    if (!header || ((is_default_t)DB_IsXAssetDefault_s)(g_iw->asset_scriptfile, name))
        return false;

    return read_asset((const script_file_t*)header, out);
}

static bool build(script_t& script, gsc_output_t* out)
{
    size_t size = 0;
    uint8_t* const data = script.text ? copy_bytes(script.text, size = script.text_size) : file_read_all(script.path, FILE_MAX, &size);

    if (!data)
    {
        output_script_error(script.name, "the file could not be read");
        return false;
    }

    bool built = false;

    if (script.source)
    {
        char* const error = (char*)codx_malloc(ERROR_SIZE);
        built = gsc_compile(script.name, (const char*)data, size, out, error, error ? ERROR_SIZE : 0);

        if (!built)
            output_script_error(script.name, error ? error : "out of memory");

        codx_free(error);
    }
    else
    {
        built = gsc_unpack(data, size, out);

        if (!built)
            output_script_error(script.name, "not a compiled script of this game");
    }

    codx_free(data);
    return built;
}

static bool link(script_t& script, const gsc_output_t& out)
{
    size_t packed_size = 0;

    if (!gsc_zlib_pack(out.stack, out.stack_size, &script.buffer, &packed_size))
    {
        output_script_error(script.name, "out of memory");
        return false;
    }

    uint8_t* const code = (uint8_t*)((pmem_alloc_t)(g_base + g_iw->PMem_AllocFromSource_NoDebug))(
        (uint32_t)out.bytecode_size, PMEM_ALIGN, PMEM_TYPE, PMEM_SOURCE_SCRIPT);

    if (!code)
    {
        output_script_error(script.name, "the game's script memory is full");
        return false;
    }

    memcpy(code, out.bytecode, out.bytecode_size);

    script.asset.name = script.name;
    script.asset.compressed_len = (int32_t)packed_size;
    script.asset.len = (int32_t)out.stack_size;
    script.asset.bytecode_len = (int32_t)out.bytecode_size;
    script.asset.buffer = (const char*)script.buffer;
    script.asset.bytecode = code;
    script.ready = true;
    return true;
}

static void prepare(bool source)
{
    for (int i = 0; i < g_count; ++i)
    {
        script_t& script = g_scripts[i];

        if (script.source != source)
            continue;

        gsc_output_t out = {};

        if (build(script, &out))
            link(script, out);

        gsc_output_free(&out);
    }
}

static void load_all()
{
    uint32_t* const checksum = (uint32_t*)(g_base + g_iw->scrVarPub + g_iw->scr_checksum_at);
    const load_script_t load = g_iw->load_script ? g_iw->load_script : (load_script_t)(g_base + g_iw->Scr_LoadScript);
    const function_handle_t handle = (function_handle_t)(g_base + g_iw->Scr_GetFunctionHandle);

    for (int i = 0; i < g_count; ++i)
    {
        script_t& script = g_scripts[i];

        if (!script.ready)
            continue;

        output_script_loading(script.name);

        const uint32_t before = *checksum;
        const int32_t loaded = load(script.name);
        *checksum = before;

        if (!loaded)
        {
            output_script_error(script.name, "the game could not load it");
            continue;
        }

        script.main = handle(script.name, g_iw->token_main);
        script.init = handle(script.name, g_iw->token_init);

        if (script.main)
            output_script_loaded(script.name, "main");

        if (script.init)
            output_script_loaded(script.name, "init");
    }
}

static void run(bool main)
{
    const exec_thread_t exec = g_iw->exec_thread ? g_iw->exec_thread : (exec_thread_t)(g_base + g_iw->Scr_ExecThread);
    const free_thread_t release = (free_thread_t)(g_base + g_iw->Scr_FreeThread);

    for (int i = 0; i < g_count; ++i)
    {
        const script_t& script = g_scripts[i];
        const int32_t entry = main ? script.main : script.init;

        if (!script.ready || !entry)
            continue;

        output_script_running(script.name, main ? "main" : "init");
        release(exec(entry, 0));
    }
}

void iw_gsc_load_scripts()
{
    clear_scripts();

    if (!g_iw->scripts_blocked || !g_iw->scripts_blocked())
        scan_roots();

    for (int i = 0; i < g_builtin_count; ++i)
    {
        const iw_gsc_builtin_t& builtin = g_builtins[i];

        if (!builtin.text || (builtin.wanted && !builtin.wanted()))
            continue;

        add_script(builtin.name, BUILTIN_PATH, true);
        script_t* const script = find_script(builtin.name);

        if (script && !script->text && !strcmp(script->path, BUILTIN_PATH))
        {
            script->text = builtin.text;
            script->text_size = (size_t)(builtin.end - builtin.text);
        }
    }

    if (!g_count)
        return;

    prepare(false);
    prepare(true);
    load_all();
}

void iw_gsc_set_builtins(const iw_gsc_builtin_t* list, int count)
{
    g_builtins = list;
    g_builtin_count = list ? count : 0;
}

void iw_gsc_run_main()
{
    run(true);
}

void iw_gsc_run_init()
{
    run(false);
}

static void GScr_LoadGameTypeScript_d()
{
    ((void_fn_t)GScr_LoadGameTypeScript_s)();
    iw_gsc_load_scripts();
}

static void G_LoadStructs_d()
{
    iw_gsc_run_main();
    ((void_fn_t)G_LoadStructs_s)();
}

static void Scr_LoadLevel_d()
{
    ((void_fn_t)Scr_LoadLevel_s)();
    iw_gsc_run_init();
}

static int32_t DB_IsXAssetDefault_d(uint32_t type, const char* name)
{
    if (type == g_iw->asset_scriptfile && find_ready(name))
        return 0;

    return ((is_default_t)DB_IsXAssetDefault_s)(type, name);
}

uint64_t iw_gsc_find(uint32_t type, const char* name)
{
    if (type != g_iw->asset_scriptfile || !g_count)
        return 0;

    script_t* const script = find_ready(name);
    return script ? (uint64_t)&script->asset : 0;
}

bool iw_gsc_loader_install()
{
    g_base = (uintptr_t)get_base_address();
    g_scripts = (script_t*)codx_malloc(sizeof(script_t) * SCRIPTS_MAX);

    if (!g_scripts)
    {
        log_warning("gsc", "no memory for the script list, custom scripts stay off");
        return false;
    }

    gsc_set_readers(read_text, read_binary);

    const bool is_default = HOOK(DB_IsXAssetDefault, g_base + g_iw->DB_IsXAssetDefault);

    if (is_default && !g_iw->GScr_LoadGameTypeScript)
        return true;

    const bool gametype = is_default && HOOK(GScr_LoadGameTypeScript, g_base + g_iw->GScr_LoadGameTypeScript);
    const bool structs = gametype && HOOK(G_LoadStructs, g_base + g_iw->G_LoadStructs);
    const bool level = structs && HOOK(Scr_LoadLevel, g_base + g_iw->Scr_LoadLevel);

    if (!level)
        log_warning("gsc", "the script loader could not be hooked, custom scripts stay off");

    return level;
}
