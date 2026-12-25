#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using namespace t7_usermap;

static constexpr size_t MENU_FILES_SIZE = 48 * 1024;
static constexpr size_t MENU_FILE_NAME = 192;
static constexpr size_t MENU_INFO_EXTRA = 4096;
static constexpr size_t MENU_FILE_EXTRA = 12;
static constexpr char LUA_EXTENSION[] = ".lua";
static constexpr char PC_LIBRARY[] = "T7Overcharged";

static char g_menu_files[MENU_FILES_SIZE] = {};
static volatile size_t g_menu_files_used = 0;
static volatile int g_menu_file_count = 0;
static volatile bool g_menu_files_full = false;
static volatile bool g_pc_library = false;
static volatile int g_files_by[T7_MODS_MAX] = {};

static bool names_pc_library(const char* text, size_t length)
{
    static constexpr size_t NAME_LENGTH = sizeof(PC_LIBRARY) - 1;

    for (const char* at = text; length >= NAME_LENGTH;)
    {
        const char* const found = (const char*)memchr(at, PC_LIBRARY[0], length - NAME_LENGTH + 1);

        if (!found)
            return false;

        if (!memcmp(found, PC_LIBRARY, NAME_LENGTH))
            return true;

        length -= (size_t)(found + 1 - at);
        at = found + 1;
    }

    return false;
}

static bool menu_file_known(const char* name)
{
    for (size_t at = 0; at < g_menu_files_used; at += strlen(g_menu_files + at) + 1)
        if (!strcmp(g_menu_files + at, name))
            return true;

    return false;
}

bool t7_usermaps_mod_ships(const char* file)
{
    return menu_mods_loaded() && g_menu_file_count > 0 && menu_file_known(file);
}

void t7_usermap::note_menu_file(const char* zone, const lua_file_t* file)
{
    if (!mod_zone_name(zone) || !file || !readable((uintptr_t)file, sizeof(*file)) || !file->name || !readable((uintptr_t)file->name, 1))
        return;

    const int index = mod_of_zone(zone, nullptr, 0);
    char name[MENU_FILE_NAME];
    size_t length = 0;

    for (; file->name[length] && length + 1 < sizeof(name); ++length)
        name[length] = file->name[length] == '\\' ? '/' : (char)tolower((uint8_t)file->name[length]);

    name[length] = 0;

    if (file->name[length] || !ends_nocase(name, LUA_EXTENSION))
        return;

    if (!g_pc_library && file->buffer && file->length > 0 && readable((uintptr_t)file->buffer, (size_t)file->length) &&
        names_pc_library(file->buffer, (size_t)file->length))
        g_pc_library = true;

    if (index >= 0)
        g_files_by[index] = g_files_by[index] + 1;

    if (menu_file_known(name))
        return;

    if (g_menu_files_used + length + 1 > sizeof(g_menu_files))
    {
        if (!g_menu_files_full)
            log_warning("maps", "The mod has more menu files than CoD-x can note, some may load as console files");

        g_menu_files_full = true;
        return;
    }

    memcpy(g_menu_files + g_menu_files_used, name, length + 1);
    __sync_synchronize();
    g_menu_files_used = g_menu_files_used + length + 1;
    g_menu_file_count = g_menu_file_count + 1;
}

void t7_usermap::forget_menu_files()
{
    g_menu_files_used = 0;
    g_menu_file_count = 0;
    g_menu_files_full = false;
    g_pc_library = false;

    for (volatile int& files : g_files_by)
        files = 0;
}

void t7_usermap::menu_file_mods(t7_mod_list_t* out)
{
    out->count = 0;

    for (int i = 0; i < active_mods(); ++i)
        if (menu_files_of(i))
            t7_mods_add(out, active_mod_name(i));
}

int t7_usermap::menu_files_of(int index)
{
    return index >= 0 && index < T7_MODS_MAX ? g_files_by[index] : 0;
}

static const usermap_t* active_mod()
{
    const char* const folder = t7_usermaps_active_mod();

    for (int i = 0; folder[0] && i < g_map_count; ++i)
        if (g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].folder, folder))
            return &g_maps[i];

    return nullptr;
}

static bool in_menus(const char* level)
{
    return !level || !level[0] || !strcasecmp(level, t7_cmd::FRONTEND_MAP);
}

bool t7_usermaps_menus_need_pc(const char* level)
{
    if (in_menus(level))
        return g_menu_file_count != 0;

    return t7_usermaps_mod_loaded() || (t7_usermaps_known(level) && !t7_usermaps_stock(level));
}

char* t7_usermaps_menu_info(const char* level)
{
    const usermap_t* const mod = active_mod();
    const usermap_t* const map = t7_usermaps_known(level) && !t7_usermaps_stock(level) ? map_named(level) : nullptr;
    const char* const id = map ? t7_usermaps_workshop_id(map->name) : nullptr;
    const size_t size = g_menu_files_used + (size_t)g_menu_file_count * MENU_FILE_EXTRA + MENU_INFO_EXTRA;
    char* const text = (char*)codx_malloc(size);
    size_t used = 0;

    if (!text)
        return nullptr;

    text[0] = 0;
    lua_text(text, size, &used, "rawset(_G, \"CoDxCompatInfo\", { map = ");
    lua_quote(text, size, &used, map ? map->name : "");
    lua_text(text, size, &used, ", mapTitle = ");
    lua_quote(text, size, &used, map ? map->title[0] ? map->title : map->name : "");

    if (id)
    {
        lua_text(text, size, &used, ", ugc = ");
        lua_quote(text, size, &used, id);
    }

    lua_text(text, size, &used, ", mod = ");
    lua_quote(text, size, &used, mod ? mod->folder : "");
    lua_text(text, size, &used, ", internal = ");
    lua_quote(text, size, &used, mod ? mod->folder : "");
    lua_text(text, size, &used, ", modUgc = ");
    lua_quote(text, size, &used, mod ? mod->ugc[0] ? mod->ugc : mod->folder : "");
    lua_text(text, size, &used, ", title = ");
    lua_quote(text, size, &used, mod ? mod->title[0] ? mod->title : mod->folder : "");
    lua_text(text, size, &used, ", dll = %s, menus = %s, files = {\n", g_pc_library ? "true" : "false", in_menus(level) ? "true" : "false");

    if (mod)
        for (size_t at = 0; at < g_menu_files_used; at += strlen(g_menu_files + at) + 1)
        {
            lua_text(text, size, &used, "[");
            lua_quote(text, size, &used, g_menu_files + at);
            lua_text(text, size, &used, "]=true,\n");
        }

    lua_text(text, size, &used, "} })\n");

    return text;
}
