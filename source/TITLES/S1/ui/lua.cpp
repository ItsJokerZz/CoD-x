#include "TITLES/S1/includes.hpp"

using report_error_t = uint64_t (*)(const char* text, uintptr_t state);
using to_string_t = const char* (*)(uintptr_t state, uintptr_t slot, size_t* length);
using find_asset_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);
using require_module_t = char (*)(const char* name, uintptr_t state);
using lua_reader_t = const char* (*)(uintptr_t state, void* data, uint64_t* size);

static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_BASE = 80;
static constexpr size_t LUA_SLOT = 16;
static constexpr uint32_t ASSET_TYPE_LUAFILE = 58;
static constexpr uint32_t ASSET_TYPE_LOCALIZE = 37;
static constexpr char LUA_FOLDER[] = "ui/LUI";
static constexpr char FFOTD_ASSET[] = "ui/LUI/ffotd.lua";
static constexpr char FFOTD_MODULE[] = "LUI.ffotd";
static constexpr char MAIN_MODULE[] = "LUI.mp_menus.main";

extern "C" const char iw_lua_browser_details[];
extern "C" const char iw_lua_browser_join[];
extern "C" const char iw_lua_browser_maps[];
extern "C" const char iw_lua_browser_menu[];
extern "C" const char iw_lua_browser_rows[];
extern "C" const char iw_lua_browser_servers[];
extern "C" const char iw_lua_browser_text[];
extern "C" const char iw_lua_common_errors[];
extern "C" const char iw_lua_common_lists[];
extern "C" const char iw_lua_common_text[];
extern "C" const char iw_lua_keyboard_binds[];
extern "C" const char iw_lua_keyboard_modules[];
extern "C" const char iw_lua_keyboard_prompts[];
extern "C" const char iw_lua_keyboard_screen[];
extern "C" const char iw_lua_menus_common[];
extern "C" const char iw_lua_menus_mods[];
extern "C" const char iw_lua_menus_motd[];
extern "C" const char iw_lua_menus_pause[];
extern "C" const char iw_lua_menus_requests[];
extern "C" const char iw_lua_options_choices[];
extern "C" const char iw_lua_options_engine[];
extern "C" const char iw_lua_options_settings[];
extern "C" const char iw_lua_stats_challenges[];
extern "C" const char iw_lua_stats_members[];
extern "C" const char iw_lua_stats_menu[];

EMBED_TEXT(s1_lua_menus_title, "source/data/S1/lua/menus/title.lua");
EMBED_TEXT(s1_lua_menus_loot, "source/data/S1/lua/menus/loot.lua");
EMBED_TEXT(s1_lua_menus_daily, "source/data/S1/lua/menus/daily.lua");
EMBED_TEXT(s1_lua_menus_stats_menu, "source/data/S1/lua/menus/stats_menu.lua");
EMBED_TEXT(s1_lua_menus_unlocks, "source/data/S1/lua/menus/unlocks.lua");
EMBED_TEXT(s1_lua_menus_pc_options, "source/data/S1/lua/menus/pc_options.lua");
EMBED_TEXT(s1_lua_menus_kbm, "source/data/S1/lua/menus/kbm.lua");
EMBED_TEXT(s1_lua_menus_buttons, "source/data/S1/lua/menus/buttons.lua");
EMBED_TEXT(s1_lua_menus_emblems, "source/data/S1/lua/menus/emblems.lua");
EMBED_TEXT(s1_lua_menus_scoreboard, "source/data/S1/lua/menus/scoreboard.lua");
EMBED_TEXT(s1_lua_menus_hooks, "source/data/S1/lua/menus/hooks.lua");
EMBED_TEXT(s1_lua_menus_fresh_start, "source/data/S1/lua/menus/fresh_start.lua");
EMBED_TEXT(s1_lua_menus_killstreaks, "source/data/S1/lua/menus/killstreaks.lua");

static const lua_part_t MENUS_PARTS[] = {
    { "common/text", iw_lua_common_text },
    { "common/errors", iw_lua_common_errors },
    { "common/lists", iw_lua_common_lists },
    { "menus/title", s1_lua_menus_title },
    { "browser/servers", iw_lua_browser_servers },
    { "browser/text", iw_lua_browser_text },
    { "browser/rows", iw_lua_browser_rows },
    { "browser/join", iw_lua_browser_join },
    { "browser/details", iw_lua_browser_details },
    { "browser/menu", iw_lua_browser_menu },
    { "browser/maps", iw_lua_browser_maps },
    { "menus/loot", s1_lua_menus_loot },
    { "menus/daily", s1_lua_menus_daily },
    { "stats/menu", iw_lua_stats_menu },
    { "menus/stats_menu", s1_lua_menus_stats_menu },
    { "menus/unlocks", s1_lua_menus_unlocks },
    { "stats/challenges", iw_lua_stats_challenges },
    { "stats/members", iw_lua_stats_members },
    { "options/settings", iw_lua_options_settings },
    { "options/engine", iw_lua_options_engine },
    { "options/choices", iw_lua_options_choices },
    { "menus/pc_options", s1_lua_menus_pc_options },
    { "keyboard/binds", iw_lua_keyboard_binds },
    { "keyboard/modules", iw_lua_keyboard_modules },
    { "keyboard/screen", iw_lua_keyboard_screen },
    { "keyboard/prompts", iw_lua_keyboard_prompts },
    { "menus/kbm", s1_lua_menus_kbm },
    { "menus/common", iw_lua_menus_common },
    { "menus/motd", iw_lua_menus_motd },
    { "menus/requests", iw_lua_menus_requests },
    { "menus/mods", iw_lua_menus_mods },
    { "menus/pause", iw_lua_menus_pause },
    { "menus/buttons", s1_lua_menus_buttons },
    { "menus/emblems", s1_lua_menus_emblems },
    { "menus/scoreboard", s1_lua_menus_scoreboard },
    { "menus/hooks", s1_lua_menus_hooks },
    { "menus/fresh_start", s1_lua_menus_fresh_start },
    { "menus/killstreaks", s1_lua_menus_killstreaks },
};

static lua_script_parts_t g_menus = { "ffotd.lua", LUA_PARTS(MENUS_PARTS) };

static uintptr_t g_base = 0;
static lua_file_t g_ffotd = {};
static volatile bool g_served = false;

static void* LUI_ReportError_s = nullptr;
static void* DB_FindXAssetHeader_s = nullptr;
static void* LuaFile_Reader_s = nullptr;
static void* LUI_RequireModule_s = nullptr;

static uint64_t LUI_ReportError_d(const char* text, uintptr_t state)
{
    const char* message = nullptr;

    if (state)
    {
        const uintptr_t top = *(const uintptr_t*)(state + LUA_TOP) - LUA_SLOT;

        if (top >= *(const uintptr_t*)(state + LUA_BASE))
            message = ((to_string_t)(g_base + s1_addr::lua::hks_tolstring))(state, top, nullptr);
    }

    log_error("lua", "%s%s%s", text ? text : "Lua error", message ? ": " : "", message ? message : "");

    if (message)
        lua_parts_explain(&g_menus, LUA_FOLDER, message);

    return ((report_error_t)LUI_ReportError_s)(text, state);
}

static uint64_t DB_FindXAssetHeader_d(uint32_t type, const char* name, int32_t flags)
{
    if (type == ASSET_TYPE_LUAFILE && name && str_equals_nocase(name, FFOTD_ASSET))
    {
        g_served = false;
        return (uint64_t)&g_ffotd;
    }

    if (type == ASSET_TYPE_LOCALIZE)
    {
        const void* const entry = iw_localize_find(name);

        if (entry)
            return (uint64_t)entry;
    }

    uint64_t picture = 0;

    if (iw_picture_find(type, name, &picture))
        return picture;

    const uint64_t script = iw_gsc_find(type, name);

    if (script)
        return script;

    return ((find_asset_t)DB_FindXAssetHeader_s)(type, name, flags);
}

static const char* LuaFile_Reader_d(uintptr_t state, void* data, uint64_t* size)
{
    if (data != &g_ffotd)
        return ((lua_reader_t)LuaFile_Reader_s)(state, data, size);

    if (g_served)
    {
        if (size)
            *size = 0;

        return nullptr;
    }

    g_served = true;

    if (size)
        *size = (uint64_t)g_ffotd.length;

    return g_ffotd.buffer;
}

static char LUI_RequireModule_d(const char* name, uintptr_t state)
{
    const char result = ((require_module_t)LUI_RequireModule_s)(name, state);

    if (!result || !name || !state || !str_equals_nocase(name, MAIN_MODULE))
        return result;

    *(uint8_t*)(g_base + s1_addr::lua::luiFFotDChecked) = 1;

    if (!((require_module_t)LUI_RequireModule_s)(FFOTD_MODULE, state))
        log_error("lua", "CoD-x's menus did not load");

    return result;
}

static volatile bool g_restart = false;

void s1_lui_restart()
{
    g_restart = true;
}

void s1_lui_open(const char* menu)
{
    char command[128];

    snprintf(command, sizeof(command), "set codx_lui_open \"%s\"\n", menu);
    ((void (*)(int, const char*))(g_base + s1_addr::console::Cbuf_AddText))(0, command);
}

bool s1_lua_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!HOOK(LUI_ReportError, g_base + s1_addr::lua::LUI_ReportError))
        log_warning("lua", "Lua errors will not be logged");

    static constexpr uint8_t JMP_SHORT = 0xEB;

    if (!patch_value<uint8_t>(g_base + s1_addr::lua::Parser_LocalVarLimitBranch, JMP_SHORT))
        log_warning("lua", "the Lua local variable limit was not raised");

    static constexpr uint32_t REGISTER_LIMIT = 250;
    bool raised = true;

    for (const uintptr_t immediate : s1_addr::lua::Code_RegisterLimitImmediates)
        raised = patch_value<uint32_t>(g_base + immediate, REGISTER_LIMIT) && raised;

    if (!raised)
        log_warning("lua", "the Lua register limit was not raised");

    const char* const script = lua_parts_join(&g_menus);

    if (!script)
    {
        log_error("lua", "out of memory, CoD-x's menus are off");
        return false;
    }

    g_ffotd.name = FFOTD_ASSET;
    g_ffotd.length = (int32_t)strlen(script);
    g_ffotd.reserved = 0;
    g_ffotd.buffer = script;

    const bool reader = HOOK(LuaFile_Reader, g_base + s1_addr::lua::LuaFile_Reader);
    const bool asset = HOOK(DB_FindXAssetHeader, g_base + s1_addr::drawing::DB_FindXAssetHeader);
    const bool require = HOOK(LUI_RequireModule, g_base + s1_addr::lua::LUI_RequireModule);

    if (!reader || !asset || !require)
        log_error("lua", "CoD-x's menus could not be hooked");

    return reader && asset && require;
}

static constexpr char EXIT_DVAR[] = "codx_exit";
static bool g_exiting = false;

static constexpr char LUA_ERROR_DVAR[] = "codx_lua_error";
static char g_lua_error[256];

static void report_lua_error()
{
    char text[256];

    if (!iw_dvar_text(iw_dvar_find(LUA_ERROR_DVAR), IW_DVAR_CURRENT, text, sizeof(text)) || !text[0] || !strcmp(text, g_lua_error))
        return;

    str_copy(g_lua_error, sizeof(g_lua_error), text);
    log_error("lua", "menu error in %s", text);
}

void s1_lua_frame()
{
    char exit_request[8];

    report_lua_error();
    iw_motd_frame();

    if (g_restart)
    {
        g_restart = false;
        ((void (*)())(g_base + s1_addr::lua::LUI_Restart))();
    }

    if (g_exiting || !iw_dvar_text(iw_dvar_find(EXIT_DVAR), IW_DVAR_CURRENT, exit_request, sizeof(exit_request)) || strcmp(exit_request, "1"))
        return;

    g_exiting = true;
    system_exit();
}
