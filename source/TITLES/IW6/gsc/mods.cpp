#include "TITLES/IW6/includes.hpp"

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr int MODS_MAX = 32;
static constexpr int FRAMES_BETWEEN_SCANS = 300;
static constexpr size_t FOLDER_SIZE = 64;
static constexpr size_t LINE_SIZE = 160;
static constexpr char MODS_LEAF[] = "mods";
static constexpr char RAW_FOLDER[] = "raw";
static constexpr char COMPILED_FOLDER[] = "compiled";
static constexpr char COUNT_DVAR[] = "codx_mods_count";
static constexpr char RECORD_DVAR[] = "codx_mod_";
static constexpr char LOADED_DVAR[] = "codx_mod_loaded";
static constexpr char REQUEST_DVAR[] = "codx_mod_request";
static constexpr char INGAME_DVAR[] = "cl_ingame";
static constexpr char LOAD_WORD[] = "load ";
static constexpr char UNLOAD_WORD[] = "unload";

struct mod_t
{
    char folder[FOLDER_SIZE];
    char path[SANDBOX_PATH_SIZE];
};

struct mod_scan_t
{
    const char* root;
};

static uintptr_t g_base = 0;
static mod_t* g_mods = nullptr;
static int g_count = 0;
static int g_published = -1;
static char g_loaded[FOLDER_SIZE] = {};
static int g_frames = 0;
static bool g_scan_now = true;

static void cbuf(const char* text)
{
    ((cbuf_add_text_t)(g_base + iw6_addr::console::Cbuf_AddText))(0, text);
}

static bool has_entries_each(const char*, bool, void* user)
{
    *(bool*)user = true;
    return false;
}

static bool add_mod(const char* entry, bool is_dir, void* user)
{
    const mod_scan_t& scan = *(const mod_scan_t*)user;

    if (!is_dir || entry[0] == '.' || g_count >= MODS_MAX || strlen(entry) >= FOLDER_SIZE || strpbrk(entry, "\";|"))
        return true;

    if (!strcasecmp(entry, RAW_FOLDER) || !strcasecmp(entry, COMPILED_FOLDER))
        return true;

    for (int i = 0; i < g_count; ++i)
    {
        if (!strcasecmp(g_mods[i].folder, entry))
            return true;
    }

    mod_t& mod = g_mods[g_count];
    memset(&mod, 0, sizeof(mod));

    if (snprintf(mod.path, sizeof(mod.path), "%s/%s", scan.root, entry) >= (int)sizeof(mod.path))
        return true;

    bool filled = false;
    dir_each(mod.path, has_entries_each, &filled);

    if (!filled)
        return true;

    str_copy(mod.folder, sizeof(mod.folder), entry);
    ++g_count;
    return true;
}

static void publish()
{
    char line[LINE_SIZE];

    for (int i = 0; i < g_count; ++i)
    {
        snprintf(line, sizeof(line), "set %s%d \"%s\"\n", RECORD_DVAR, i, g_mods[i].folder);
        cbuf(line);
    }

    snprintf(line, sizeof(line), "set %s \"%s\"\nset %s \"%d\"\n", LOADED_DVAR, g_loaded, COUNT_DVAR, g_count);
    cbuf(line);
}

static void scan()
{
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int root_count = sandbox_title_folders(MODS_LEAF, roots, SANDBOX_ROOT_COUNT);
    char loaded_path[SANDBOX_PATH_SIZE] = {};

    g_count = 0;

    for (int i = 0; i < root_count; ++i)
    {
        mod_scan_t mod_scan = { roots[i].path };
        dir_each(roots[i].path, add_mod, &mod_scan);
    }

    for (int i = 0; i < g_count && g_loaded[0]; ++i)
    {
        if (!strcasecmp(g_mods[i].folder, g_loaded))
            str_copy(loaded_path, sizeof(loaded_path), g_mods[i].path);
    }

    if (g_loaded[0] && !loaded_path[0])
    {
        printf("[mods] %s is gone, unloaded\n", g_loaded);
        g_loaded[0] = 0;
    }

    if (g_count != g_published)
        printf("[mods] %d mod(s) found in CoD-x/IW6/%s\n", g_count, MODS_LEAF);

    g_published = g_count;
    publish();
}

static bool in_game()
{
    return iw6_dvar_on(INGAME_DVAR, false);
}

static bool load_mod(const char* folder, const char* from)
{
    if (in_game())
    {
        console_error(from, "cannot load a mod while in a match");
        return false;
    }

    if (!strncasecmp(folder, "mods/", 5) || !strncasecmp(folder, "mods\\", 5))
        folder += 5;

    if (strstr(folder, "..") || strstr(folder, "::") || strchr(folder, '/') || strchr(folder, '\\'))
    {
        console_error(from, "invalid mod name %s", folder);
        return false;
    }

    for (int i = 0; i < g_count; ++i)
    {
        if (strcasecmp(g_mods[i].folder, folder))
            continue;

        str_copy(g_loaded, sizeof(g_loaded), g_mods[i].folder);
        printf("[mods] loaded %s (%s)\n", g_mods[i].folder, g_mods[i].path);
        publish();
        return true;
    }

    console_error(from, "mod %s not found", folder);
    return false;
}

static bool unload_mod(const char* from)
{
    if (in_game())
    {
        console_error(from, "cannot unload a mod while in a match");
        return false;
    }

    if (g_loaded[0])
        printf("[mods] unloaded %s\n", g_loaded);

    g_loaded[0] = 0;
    publish();
    return true;
}

static void loadmod_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        console_error("loadmod", "usage: loadmod mods/<folder>");
        return;
    }

    load_mod(console_arg(args, 1), "loadmod");
}

static void unloadmod_command(const console_args_t&)
{
    unload_mod("unloadmod");
}

static void poll_request()
{
    char request[FOLDER_SIZE + 16];

    if (!iw6_dvar_text(iw6_dvar_find(REQUEST_DVAR), IW6_DVAR_CURRENT, request, sizeof(request)) || !request[0])
        return;

    char line[96];
    snprintf(line, sizeof(line), "set %s \"\"\n", REQUEST_DVAR);
    cbuf(line);

    if (!strncmp(request, LOAD_WORD, sizeof(LOAD_WORD) - 1))
        load_mod(request + sizeof(LOAD_WORD) - 1, "mods");
    else if (!strcmp(request, UNLOAD_WORD))
        unload_mod("mods");
}

void iw6_mods_frame()
{
    if (!g_mods)
        return;

    if (g_scan_now && g_published < 0)
    {
        char line[96];
        snprintf(line, sizeof(line), "set %s \"\"\n", REQUEST_DVAR);
        cbuf(line);
    }
    else
    {
        poll_request();
    }

    if (!g_scan_now && (++g_frames < FRAMES_BETWEEN_SCANS || in_game()))
        return;

    g_frames = 0;
    g_scan_now = false;
    scan();
}

bool iw6_mods_install()
{
    g_base = (uintptr_t)get_base_address();
    g_mods = (mod_t*)codx_malloc(sizeof(mod_t) * MODS_MAX);

    if (!g_mods)
    {
        printf("[mods] no memory for the mod list\n");
        return false;
    }

    const bool load = console_command("loadmod", loadmod_command);
    const bool unload = console_command("unloadmod", unloadmod_command);

    return load && unload;
}
