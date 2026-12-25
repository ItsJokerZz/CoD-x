#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr char LAST_MAP_DVAR[] = "codx_last_zm_map";
static constexpr size_t LAST_MAP_SIZE = 64;
static constexpr int LAST_MAP_CHECK_FRAMES = 10;
static constexpr char LAST_MAP_PICK_DVAR[] = "codx_last_zm_pick";
static constexpr int32_t LAST_MAP_MODE_BITS = 0xF;
static constexpr int32_t LAST_MAP_ZOMBIES = 0;
static constexpr size_t MAP_TABLE_SIZE = 40;
static constexpr size_t MAP_ROW_SIZE = 248;

uint64_t t7_usermap::g_roots_checked = 0;
int t7_usermap::g_roots_seen = -1;

struct map_row_t
{
    uint8_t table[MAP_TABLE_SIZE];
    uint8_t row[MAP_ROW_SIZE];
    int     map;
};

struct maps_lua_context_t
{
    uint64_t lua;
    int32_t  count;
};

using enum_assets_t = void (*)(int32_t type, void (*callback)(void* header, void* context), void* context, int32_t overrides);
using add_table_t = void (*)(void* header, void* context);

static constexpr uint64_t DRIVE_WATCH_US = 3000000;
static constexpr char EMPTY_TEXT[] = "";
static constexpr char MAP_TABLE_NAME[] = "codx_usermaps";
static constexpr int32_t MAPTABLE_ASSET = 90;
static constexpr size_t ROW_NAME = 0x00;
static constexpr size_t ROW_MAP_NAME = 0x10;
static constexpr size_t ROW_MAP_NAME_CAPS = 0x18;
static constexpr size_t ROW_ROOT_MAP_NAME = 0x20;
static constexpr size_t ROW_DESCRIPTION = 0x28;
static constexpr size_t ROW_DESCRIPTION_SHORT = 0x30;
static constexpr size_t ROW_PRESENCE = 0x50;
static constexpr size_t ROW_PREVIEW_IMAGE = 0x58;
static constexpr size_t ROW_ACCOLADES = 0xA8;
static constexpr size_t ROW_EMPTY_TEXT_FIELDS[] = { 0x38, 0x40, 0x48, 0x60, 0x80, 0x88, 0xA0 };
static constexpr size_t TABLE_NAME = 0x00;
static constexpr size_t TABLE_ROW_COUNT = 0x08;
static constexpr size_t TABLE_ROWS = 0x10;
static constexpr size_t TABLE_SESSION_MODE = 0x18;
static constexpr size_t TABLE_CAMPAIGN_MODE = 0x1C;
static constexpr size_t TABLE_DLC_PACK = 0x20;
static constexpr size_t ZERO_ASSET_WORDS = 40;
static const uint64_t ZERO_ASSET[ZERO_ASSET_WORDS] = {};
static constexpr char REFRESH_DVAR[] = "codx_usermaps_refresh";
static constexpr char DELETE_DVAR[] = "codx_usermaps_delete";
static constexpr char MOD_DELETE_DVAR[] = "codx_mods_delete";
static constexpr char WANT_DVAR[] = "codx_usermaps_want";
static constexpr char REMASTER_SUFFIX[] = "2";
static constexpr size_t PUBLISH_BASE = 1024;
static constexpr size_t PUBLISH_FIELD_ROOM = 512;
static constexpr size_t DELETE_STACK = 64 * 1024;
static constexpr float BASE_CONTENT_BIT = 2.0f;
static constexpr char PREVIEW_FILE[] = "previewimage.png";
static constexpr char LOADING_FILE[] = "loadingimage.png";

static map_row_t* g_rows = nullptr;
int t7_usermap::g_row_count = 0;
static char* g_publish = nullptr;
static int g_publish_failed = 0;
static int g_publish_generation = 0;
void* t7_usermap::Lua_IsMapValid_s = nullptr;
void* t7_usermap::Lua_GetDLCBitForMap_s = nullptr;
static volatile int g_delete_state = 0;
static char g_delete_map[64] = {};
static char g_delete_root[320] = {};
static int g_delete_failures = 0;
static volatile bool g_delete_removed = false;
static bool g_delete_mod = false;

void t7_usermap::lua_quote(char* out, size_t size, size_t* used, const char* text)
{
    if (*used + 3 > size)
        return;

    out[(*used)++] = '"';

    for (const unsigned char* at = (const unsigned char*)text; *at && *used + 4 < size; ++at)
    {
        if (*at == '\\' || *at == '"')
        {
            out[(*used)++] = '\\';
            out[(*used)++] = (char)*at;
        }
        else if (*at == '\n')
        {
            out[(*used)++] = '\\';
            out[(*used)++] = 'n';
        }
        else if (*at >= 0x20 || *at == '\t')
        {
            out[(*used)++] = (char)*at;
        }
    }

    out[(*used)++] = '"';
    out[*used] = 0;
}

void t7_usermap::lua_text(char* out, size_t size, size_t* used, const char* format, ...)
{
    if (*used >= size)
        return;

    va_list args;
    va_start(args, format);
    const int wrote = vsnprintf(out + *used, size - *used, format, args);
    va_end(args);

    if (wrote > 0)
        *used = *used + (size_t)wrote < size ? *used + (size_t)wrote : size - 1;
}

static void collect_stock_map(void* header, void*)
{
    const uintptr_t asset = (uintptr_t)header;

    if (!asset || !readable(asset, TABLE_DLC_PACK + sizeof(int32_t)))
        return;

    const int32_t count = *(const int32_t*)(asset + TABLE_ROW_COUNT);
    const uintptr_t rows = *(const uintptr_t*)(asset + TABLE_ROWS);

    if (count <= 0 || count > MAP_CAPACITY || !rows || !readable(rows, (size_t)count * MAP_ROW_SIZE))
        return;

    for (int32_t i = 0; i < count; ++i)
    {
        const char* const name = *(const char* const*)(rows + (size_t)i * MAP_ROW_SIZE + ROW_NAME);

        if (!name || !readable((uintptr_t)name, 4))
            continue;

        usermap_t* const map = map_named(name);

        if (map && !map->stock && !map->mod)
            map->stock = true;
    }
}

static void refresh_stock_maps()
{
    static int s_checked_generation = -1;

    if (s_checked_generation == g_generation)
        return;

    s_checked_generation = g_generation;

    ((enum_assets_t)((uintptr_t)get_base_address() + t7_addr::assets::DB_EnumXAssets))(MAPTABLE_ASSET, collect_stock_map, nullptr, 1);

    for (int i = 0; i < g_map_count; ++i)
    {
        usermap_t& map = g_maps[i];

        if (map.stock || map.mod || map.deleted)
            continue;

        char official[sizeof(map.name) + 2];

        if (snprintf(official, sizeof(official), "%s%s", map.name, REMASTER_SUFFIX) < (int)sizeof(official) && t7_join_map_installed(official))
        {
            map.deleted = true;
            map.duplicate = true;
            log_strict("maps", "%s in %s/%s is not listed, the game's own %s is installed", map.name, map.root, map.folder, official);
        }
    }

    for (int i = 0; i < g_map_count; ++i)
    {
        usermap_t& map = g_maps[i];

        if (!map.stock || map.mod || map.deleted)
            continue;

        map.console_copy = standard_map(map.name) ? 1 : 2;
    }
}

static const char* map_problem(const usermap_t& map)
{
    const uint64_t capacity = t7_zoneload_capacity();

    if (map.scan.ok && !map.zone_path[0])
        return "CODX_MAPS_NO_ZONE";

    return map.scan.ok && capacity && t7_zoneload_needed(map.scan.zone_size) > capacity ? "CODX_MAPS_TOO_BIG" : "CODX_MAPS_BAD_ZONE";
}

static void build_publish()
{
    refresh_stock_maps();

    const int generation = g_generation;
    size_t size = PUBLISH_BASE;
    const int script_mods = t7_gsc_scan_mods();

    for (int i = 0; i < script_mods; ++i)
    {
        const char* title = "";
        const char* description = "";
        bool raw = false;
        const char* const folder = t7_gsc_mod(i, &title, &description, &raw);

        size += (strlen(folder) + strlen(title) + strlen(description)) * 2 + PUBLISH_FIELD_ROOM;
    }

    for (int i = 0; i < g_map_count; ++i)
        size += (strlen(description_of(g_maps[i])) + strlen(g_maps[i].title) + sizeof(g_maps[i].status)) * 2 + PUBLISH_FIELD_ROOM;

    char* const text = (char*)codx_malloc(size);
    size_t used = 0;

    if (!text)
    {
        if (g_publish_failed != generation)
        {
            g_publish_failed = generation;
            log_error("maps", "Couldn't build the map list: out of memory");
        }

        return;
    }

    text[0] = 0;
    lua_text(text, size, &used, "rawset(_G, \"CoDxUserMaps\", {\n");

    for (int i = 0; i < g_map_count; ++i)
    {
        const usermap_t& map = g_maps[i];
        const int32_t mode = map.mod || map.deleted ? -1 : map_mode(map.name);
        char picture[320];

        if (mode != 0 && mode != 1)
            continue;

        lua_text(text, size, &used, "  { id = ");
        lua_quote(text, size, &used, map.id);
        lua_text(text, size, &used, ", mode = \"%s\", name = ", mode == 0 ? "zm" : "mp");
        lua_quote(text, size, &used, map.title[0] ? map.title : map.name);
        lua_text(text, size, &used, ", desc = ");
        lua_quote(text, size, &used, description_of(map));

        if (map.ugc[0])
        {
            lua_text(text, size, &used, ", ugc = ");
            lua_quote(text, size, &used, map.ugc);
        }

        lua_text(text, size, &used, ", ported = %s, usb = %s", map.ported ? "true" : "false", map.usb ? "true" : "false");

        if (map.stock)
            lua_text(text, size, &used, ", stock = true%s", map.console_copy == 1 ? ", official = true" : "");

        if (mode == 0 && t7_rounds_best(map.name) > 0)
            lua_text(text, size, &used, ", round = %d", t7_rounds_best(map.name));

        if (t7_usermaps_picture(map.id, PREVIEW_FILE, picture, sizeof(picture)))
            lua_text(text, size, &used, ", preview = \"codx_map_preview_%s\"", map.id);

        if (t7_usermaps_picture(map.id, LOADING_FILE, picture, sizeof(picture)))
            lua_text(text, size, &used, ", loading = \"codx_map_loading_%s\"", map.id);

        if (map.check_state == CHECK_DONE)
        {
            lua_text(text, size, &used, ", checked = true, ready = %s, status = ", map.ready ? "true" : "false");
            lua_quote(text, size, &used, map.status);

            if (!map.ready)
                lua_text(text, size, &used, ", problem = \"%s\"", map_problem(map));
        }

        lua_text(text, size, &used, " },\n");
    }

    lua_text(text, size, &used, "})\nrawset(_G, \"CoDxMods\", {\n");

    for (int i = 0; i < g_map_count; ++i)
    {
        const usermap_t& mod = g_maps[i];
        bool listed = false;
        char picture[320];

        if (!mod.mod || mod.deleted)
            continue;

        for (int j = 0; j < i && !listed; ++j)
            listed = g_maps[j].mod && !g_maps[j].deleted && !strcmp(g_maps[j].root, mod.root) && !strcmp(g_maps[j].folder, mod.folder);

        if (listed)
            continue;

        lua_text(text, size, &used, "  { name = ");
        lua_quote(text, size, &used, mod.id);
        lua_text(text, size, &used, ", title = ");
        lua_quote(text, size, &used, mod.title[0] ? mod.title : mod.folder);
        lua_text(text, size, &used, ", description = ");
        lua_quote(text, size, &used, description_of(mod));
        lua_text(text, size, &used, ", ported = %s, usb = %s", mod.ported ? "true" : "false", mod.usb ? "true" : "false");

        if (t7_usermaps_picture(mod.id, PREVIEW_FILE, picture, sizeof(picture)))
            lua_text(text, size, &used, ", image = \"codx_map_preview_%s\"", mod.id);

        lua_text(text, size, &used, " },\n");
    }

    for (int i = 0; i < script_mods; ++i)
    {
        const char* title = "";
        const char* description = "";
        bool raw = false;
        const char* const folder = t7_gsc_mod(i, &title, &description, &raw);
        bool listed = false;

        for (int j = 0; j < g_map_count && !listed; ++j)
            listed = g_maps[j].mod && !g_maps[j].deleted && !strcasecmp(g_maps[j].folder, folder);

        if (listed)
            continue;

        lua_text(text, size, &used, "  { name = ");
        lua_quote(text, size, &used, folder);
        lua_text(text, size, &used, ", title = ");
        lua_quote(text, size, &used, title);
        lua_text(text, size, &used, ", description = ");
        lua_quote(text, size, &used, description);
        lua_text(text, size, &used, ", scripts = true, raw = %s },\n", raw ? "true" : "false");
    }

    lua_text(text, size, &used,
        "})\nrawset(_G, \"CoDxUserMapsGen\", %d)\nlocal tabs = rawget(_G, \"CoDxMapTabs\")\nif tabs ~= nil and tabs.Refreshed ~= nil then pcall(tabs.Refreshed) end\nlocal mods = rawget(_G, \"CoDxModsMenu\")\nif mods ~= nil and mods.Refreshed ~= nil then pcall(mods.Refreshed) end\n",
        generation);

    codx_free(g_publish);
    g_publish = text;
    g_publish_generation = generation;
}

static void* delete_thread(void*)
{
    const int failures = remove_folder(g_delete_root);
    const bool removed = !dir_exists(g_delete_root);

    g_delete_failures = removed ? 0 : failures ? failures : 1;
    g_delete_removed = removed;
    __sync_synchronize();
    g_delete_state = 2;

    return nullptr;
}

static constexpr char DELETE_NOT_INSTALLED[] = "CODX_DELETE_NOT_INSTALLED";
static constexpr char DELETE_BUSY[] = "CODX_DELETE_BUSY";
static constexpr char DELETE_FILES[] = "CODX_DELETE_FILES";

static void report_delete(const char* id, bool removed, const char* message, bool mod = false)
{
    char lua[768];
    size_t used = 0;

    lua[0] = 0;

    if (mod)
        lua_text(lua, sizeof(lua), &used, "local mods = rawget(_G, \"CoDxModsMenu\")\nif mods ~= nil and mods.Deleted ~= nil then mods.Deleted(");
    else
        lua_text(lua, sizeof(lua), &used, "local tabs = rawget(_G, \"CoDxMapTabs\")\nif tabs ~= nil and tabs.Uninstalled ~= nil then tabs.Uninstalled(");
    lua_quote(lua, sizeof(lua), &used, id);
    lua_text(lua, sizeof(lua), &used, ", %s, ", removed ? "true" : "false");
    lua_quote(lua, sizeof(lua), &used, message);
    lua_text(lua, sizeof(lua), &used, ") end\n");

    t7_lua_run(lua);
}

static usermap_t* mod_named(const char* id)
{
    for (int i = 0; i < g_map_count; ++i)
        if (g_maps[i].mod && !g_maps[i].deleted && (!strcasecmp(g_maps[i].id, id) || !strcasecmp(g_maps[i].folder, id)))
            return &g_maps[i];

    return nullptr;
}

static bool start_delete(const char* id, bool mod)
{
    g_delete_mod = mod;
    g_delete_state = 1;

    ScePthread thread;

    if (!thread_start(&thread, delete_thread, "codx_usermap_delete", DELETE_STACK, true))
    {
        g_delete_state = 0;
        report_delete(id, false, DELETE_BUSY, mod);
        return false;
    }

    return true;
}

static void take_mod_delete()
{
    char id[64];

    if (!t7_dvar_read(MOD_DELETE_DVAR, id, sizeof(id)) || !id[0] || !strcmp(id, "0"))
        return;

    t7_lua_dvar(MOD_DELETE_DVAR, "");

    if (g_delete_state)
    {
        report_delete(id, false, DELETE_BUSY, true);
        return;
    }

    const usermap_t* const map = mod_named(id);
    const char* const path = map ? nullptr : t7_gsc_mod_path(id);

    if (map && map->folder[0] && !strchr(map->folder, '/') && strcmp(map->folder, ".") && strcmp(map->folder, "..") && map->root[0])
        snprintf(g_delete_root, sizeof(g_delete_root), "%s/%s", map->root, map->folder);
    else if (path && path[0])
        str_copy(g_delete_root, sizeof(g_delete_root), path);
    else
    {
        report_delete(id, false, DELETE_NOT_INSTALLED, true);
        return;
    }

    str_copy(g_delete_map, sizeof(g_delete_map), id);
    start_delete(id, true);
}

static void take_delete()
{
    char id[64];
    char maps_root[256];

    take_mod_delete();

    if (!t7_dvar_read(DELETE_DVAR, id, sizeof(id)) || !id[0] || !strcmp(id, "0"))
        return;

    t7_lua_dvar(DELETE_DVAR, "");

    usermap_t* const map = map_named(id);

    if (!map)
    {
        report_delete(id, false, DELETE_NOT_INSTALLED);
        return;
    }

    if (g_delete_state)
    {
        report_delete(id, false, DELETE_BUSY);
        return;
    }

    if (!map->folder[0] || strchr(map->folder, '/') || !strcmp(map->folder, ".") || !strcmp(map->folder, "..") || !str_copy(maps_root, sizeof(maps_root), map->root) || !maps_root[0])
    {
        report_delete(id, false, DELETE_NOT_INSTALLED);
        return;
    }

    snprintf(g_delete_root, sizeof(g_delete_root), "%s/%s", maps_root, map->folder);
    str_copy(g_delete_map, sizeof(g_delete_map), map->name);
    start_delete(map->name, false);
}

static void finish_delete()
{
    if (g_delete_state != 2)
        return;

    for (int i = 0; g_delete_removed && i < g_map_count; ++i)
    {
        char place[sizeof(g_delete_root)];

        snprintf(place, sizeof(place), "%s/%s", g_maps[i].root, g_maps[i].folder);

        if (!g_maps[i].deleted && !strcmp(place, g_delete_root))
            forget_map(&g_maps[i]);
    }

    if (g_delete_removed)
        log_info("maps", "Deleted %s", g_delete_map);
    else
        log_warning("maps", "Couldn't delete %s: %d item(s) in %s could not be deleted", g_delete_map, g_delete_failures, g_delete_root);

    report_delete(g_delete_map, g_delete_removed, DELETE_FILES, g_delete_mod);
    ++g_generation;
    g_delete_state = 0;
}

static void watch_drives()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_roots_seen >= 0 && now - g_roots_checked < DRIVE_WATCH_US)
        return;

    g_roots_checked = now;

    sandbox_path_t roots[MAP_ROOTS_MAX];
    const int count = map_roots(roots, MAP_ROOTS_MAX);

    if (g_roots_seen >= 0 && count != g_roots_seen)
        refresh_maps();

    g_roots_seen = count;
}

void t7_usermap::serve_requests()
{
    char text[16];

    watch_drives();

    if (g_publish_generation != g_generation)
        build_publish();

    if (g_publish && t7_dvar_read(WANT_DVAR, text, sizeof(text)) && !strcmp(text, "1") && t7_lua_run(g_publish))
        t7_lua_dvar(WANT_DVAR, "0");

    char probe[160];

    snprintf(probe, sizeof(probe), "if rawget(_G, \"CoDxUserMapsGen\") ~= %d then Engine.SetDvar(\"%s\", \"1\") end", g_generation, WANT_DVAR);
    t7_lua_run_cached(probe, "@codx/usermaps_probe");

    if (t7_dvar_read(REFRESH_DVAR, text, sizeof(text)) && text[0] && strcmp(text, "0"))
    {
        t7_lua_dvar(REFRESH_DVAR, "0");
        refresh_maps();
    }

    take_delete();
    finish_delete();
    start_checks();
}

uint64_t t7_usermap::Lua_IsMapValid_d(HOOK_ARGS)
{
    char name[160] = "";

    bool answer = true;

    if (lua_arg_string((uintptr_t)a1, 0, name, sizeof(name)) && t7_truestats_command(name, &answer))
        return lua_push_bool((uintptr_t)a1, answer) ? 1 : 0;

    if (name[0] && map_named(name))
        return lua_push_bool((uintptr_t)a1, true) ? 1 : 0;

    return ((hook_passthrough_t)Lua_IsMapValid_s)(HOOK_FORWARD);
}

uint64_t t7_usermap::Lua_GetDLCBitForMap_d(HOOK_ARGS)
{
    char name[192];
    float answer = 0.0f;
    const bool named = lua_arg_string((uintptr_t)a1, 0, name, sizeof(name));

    if (named && t7_lobby_query(name, &answer))
        return lua_push_number((uintptr_t)a1, answer) ? 1 : 0;

    if (named)
        t7_lobby_lua_state((uintptr_t)a1);

    if (named && (map_named(name) || t7_lobby_wants(name)))
        return lua_push_number((uintptr_t)a1, BASE_CONTENT_BIT) ? 1 : 0;

    return ((hook_passthrough_t)Lua_GetDLCBitForMap_s)(HOOK_FORWARD);
}

static char g_last_map_saved[LAST_MAP_SIZE] = {};
static int g_last_map_frames = 0;
static bool g_last_map_read = false;

static bool write_last_map(const char* map)
{
    char path[260];
    char key[64];
    char line[LAST_MAP_SIZE + 64];

    if (!t7_user_file(0, T7_SETTINGS_FILE, path, sizeof(path)))
        return false;

    snprintf(key, sizeof(key), "set %s", LAST_MAP_DVAR);
    snprintf(line, sizeof(line), "set %s %s", LAST_MAP_DVAR, map);

    if (!console_config_set_in(path, key, line))
        return false;

    t7_dvar_set(LAST_MAP_DVAR, map);
    snprintf(g_last_map_saved, sizeof(g_last_map_saved), "%s", map);
    return true;
}

void t7_usermap::save_last_map()
{
    if (++g_last_map_frames < LAST_MAP_CHECK_FRAMES)
        return;

    g_last_map_frames = 0;

    if (!t7_console_config_applied())
        return;

    if (!g_last_map_read)
    {
        const char* const stored = t7_dvar_text(LAST_MAP_DVAR);

        g_last_map_read = true;
        snprintf(g_last_map_saved, sizeof(g_last_map_saved), "%s", stored ? stored : "");
        t7_dvar_set(LAST_MAP_PICK_DVAR, "");
        return;
    }

    const char* const pick = t7_dvar_text(LAST_MAP_PICK_DVAR);

    if (pick && !strncmp(pick, ZM_MAP_PREFIX, sizeof(ZM_MAP_PREFIX) - 1) && strlen(pick) < LAST_MAP_SIZE && strcmp(pick, g_last_map_saved))
    {
        char picked[LAST_MAP_SIZE];

        snprintf(picked, sizeof(picked), "%s", pick);
        write_last_map(picked);
        return;
    }

    const int32_t mode = *(const int32_t*)((uintptr_t)get_base_address() + t7_addr::console::sessionModeState) & LAST_MAP_MODE_BITS;
    const char* const map = t7_dvar_text("ui_mapname");

    if (mode != LAST_MAP_ZOMBIES || !map || strncmp(map, ZM_MAP_PREFIX, sizeof(ZM_MAP_PREFIX) - 1) || !strcmp(map, g_last_map_saved) || !g_last_map_saved[0])
        return;

    char lua[LAST_MAP_SIZE * 3 + 384];

    snprintf(lua, sizeof(lua),
        "local maps = type(CoD) == \"table\" and CoD.mapsTable or nil "
        "if Engine.IsInGame and not Engine.IsInGame() and type(SetMap) == \"function\" and (%s or (type(maps) == \"table\" and maps[\"%s\"] ~= nil)) then "
        "rawset(_G, \"CoDxRestoringMap\", true) pcall(SetMap, 0, \"%s\") rawset(_G, \"CoDxRestoringMap\", nil) end",
        t7_usermaps_known(g_last_map_saved) ? "true" : "false", g_last_map_saved, g_last_map_saved);

    t7_lua_run(lua);
}

void t7_usermaps_pick(const char* map)
{
    if (!map || strncmp(map, ZM_MAP_PREFIX, sizeof(ZM_MAP_PREFIX) - 1) || strlen(map) >= LAST_MAP_SIZE)
        return;

    t7_dvar_set(LAST_MAP_PICK_DVAR, map);

    if (strcmp(map, g_last_map_saved))
        write_last_map(map);
}

static void put_pointer(uint8_t* at, size_t offset, const void* value)
{
    const uint64_t pointer = (uint64_t)(uintptr_t)value;

    memcpy(at + offset, &pointer, sizeof(pointer));
}

static void put_int(uint8_t* at, size_t offset, int32_t value)
{
    memcpy(at + offset, &value, sizeof(value));
}

static void fill_row(const usermap_t& map, int32_t mode, map_row_t* out)
{
    uint8_t* const row = out->row;
    uint8_t* const table = out->table;

    for (const size_t field : ROW_EMPTY_TEXT_FIELDS)
        put_pointer(row, field, EMPTY_TEXT);

    put_pointer(row, ROW_NAME, map.name);
    put_pointer(row, ROW_MAP_NAME, map.title);
    put_pointer(row, ROW_MAP_NAME_CAPS, map.title_caps);
    put_pointer(row, ROW_ROOT_MAP_NAME, map.name);
    put_pointer(row, ROW_DESCRIPTION, description_of(map));
    put_pointer(row, ROW_DESCRIPTION_SHORT, description_of(map));
    put_pointer(row, ROW_PRESENCE, map.title);
    put_pointer(row, ROW_PREVIEW_IMAGE, ZERO_ASSET);
    put_pointer(row, ROW_ACCOLADES, ZERO_ASSET);

    put_pointer(table, TABLE_NAME, MAP_TABLE_NAME);
    put_int(table, TABLE_ROW_COUNT, 1);
    put_pointer(table, TABLE_ROWS, row);
    put_int(table, TABLE_SESSION_MODE, mode);
    put_int(table, TABLE_CAMPAIGN_MODE, 0);
    put_int(table, TABLE_DLC_PACK, 0);
}

void t7_usermap::add_row(int index)
{
    const int32_t mode = g_maps[index].mod ? -1 : map_mode(g_maps[index].name);

    if (mode < 0 || !g_rows || g_row_count >= MAP_CAPACITY)
        return;

    map_row_t* const row = &g_rows[g_row_count];

    fill_row(g_maps[index], mode, row);
    row->map = index;
    __sync_synchronize();
    ++g_row_count;
}

void t7_usermap::build_rows()
{
    g_rows = (map_row_t*)codx_calloc((size_t)MAP_CAPACITY, sizeof(map_row_t));

    for (int i = 0; i < g_map_count; ++i)
        add_row(i);
}

uint64_t t7_usermap::GetGDTMapsTable_d(HOOK_ARGS)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const add_table_t add_table = (add_table_t)(base + t7_addr::maps::GetGDTMapsTable_addTable);
    maps_lua_context_t context = { a1, 0 };

    refresh_stock_maps();
    ((enum_assets_t)(base + t7_addr::assets::DB_EnumXAssets))(MAPTABLE_ASSET, add_table, &context, 1);

    for (int i = 0; i < g_row_count; ++i)
        if (!g_maps[g_rows[i].map].deleted && !g_maps[g_rows[i].map].stock)
            add_table(g_rows[i].table, &context);

    return 1;
}
