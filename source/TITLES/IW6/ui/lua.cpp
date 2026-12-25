#include "TITLES/IW6/includes.hpp"

static constexpr uint32_t ASSET_TYPE_LUAFILE = 53;
static constexpr uint32_t ASSET_TYPE_LOCALIZE = 32;
static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_SLOT = 16;
static constexpr size_t LUA_BASE = 80;

EMBED_TEXT(iw_lua_browser_details, "source/data/SHARED/lua/browser/details.lua");
EMBED_TEXT(iw_lua_browser_join, "source/data/SHARED/lua/browser/join.lua");
EMBED_TEXT(iw_lua_browser_maps, "source/data/SHARED/lua/browser/maps.lua");
EMBED_TEXT(iw_lua_browser_menu, "source/data/SHARED/lua/browser/menu.lua");
EMBED_TEXT(iw_lua_browser_rows, "source/data/SHARED/lua/browser/rows.lua");
EMBED_TEXT(iw_lua_browser_servers, "source/data/SHARED/lua/browser/servers.lua");
EMBED_TEXT(iw_lua_browser_text, "source/data/SHARED/lua/browser/text.lua");
EMBED_TEXT(iw_lua_common_errors, "source/data/SHARED/lua/common/errors.lua");
EMBED_TEXT(iw_lua_common_lists, "source/data/SHARED/lua/common/lists.lua");
EMBED_TEXT(iw_lua_common_text, "source/data/SHARED/lua/common/text.lua");
EMBED_TEXT(iw_lua_keyboard_binds, "source/data/SHARED/lua/keyboard/binds.lua");
EMBED_TEXT(iw_lua_keyboard_modules, "source/data/SHARED/lua/keyboard/modules.lua");
EMBED_TEXT(iw_lua_keyboard_prompts, "source/data/SHARED/lua/keyboard/prompts.lua");
EMBED_TEXT(iw_lua_keyboard_screen, "source/data/SHARED/lua/keyboard/screen.lua");
EMBED_TEXT(iw_lua_menus_common, "source/data/SHARED/lua/menus/common.lua");
EMBED_TEXT(iw_lua_menus_mods, "source/data/SHARED/lua/menus/mods.lua");
EMBED_TEXT(iw_lua_menus_motd, "source/data/SHARED/lua/menus/motd.lua");
EMBED_TEXT(iw_lua_menus_pause, "source/data/SHARED/lua/menus/pause.lua");
EMBED_TEXT(iw_lua_menus_requests, "source/data/SHARED/lua/menus/requests.lua");
EMBED_TEXT(iw_lua_options_choices, "source/data/SHARED/lua/options/choices.lua");
EMBED_TEXT(iw_lua_options_engine, "source/data/SHARED/lua/options/engine.lua");
EMBED_TEXT(iw_lua_options_settings, "source/data/SHARED/lua/options/settings.lua");
EMBED_TEXT(iw_lua_stats_challenges, "source/data/SHARED/lua/stats/challenges.lua");
EMBED_TEXT(iw_lua_stats_members, "source/data/SHARED/lua/stats/members.lua");
EMBED_TEXT(iw_lua_stats_menu, "source/data/SHARED/lua/stats/menu.lua");

EMBED_TEXT(iw6_lua_menus_title, "source/data/IW6/lua/menus/title.lua");
EMBED_TEXT(iw6_lua_menus_browser, "source/data/IW6/lua/menus/browser.lua");
EMBED_TEXT(iw6_lua_menus_stats_menu, "source/data/IW6/lua/menus/stats_menu.lua");
EMBED_TEXT(iw6_lua_menus_pc_options, "source/data/IW6/lua/menus/pc_options.lua");
EMBED_TEXT(iw6_lua_menus_kbm, "source/data/IW6/lua/menus/kbm.lua");
EMBED_TEXT(iw6_lua_menus_killstreaks, "source/data/IW6/lua/menus/killstreaks.lua");
EMBED_TEXT(iw6_lua_menus_mods, "source/data/IW6/lua/menus/mods.lua");
EMBED_TEXT(iw6_lua_menus_buttons, "source/data/IW6/lua/menus/buttons.lua");
EMBED_TEXT(iw6_lua_menus_scoreboard, "source/data/IW6/lua/menus/scoreboard.lua");
EMBED_TEXT(iw6_lua_menus_pause, "source/data/IW6/lua/menus/pause.lua");
EMBED_TEXT(iw6_lua_menus_hooks, "source/data/IW6/lua/menus/hooks.lua");

static const lua_part_t MENUS_PARTS[] = {
    { "common/text", iw_lua_common_text },
    { "common/errors", iw_lua_common_errors },
    { "common/lists", iw_lua_common_lists },
    { "menus/title", iw6_lua_menus_title },
    { "browser/servers", iw_lua_browser_servers },
    { "browser/text", iw_lua_browser_text },
    { "browser/rows", iw_lua_browser_rows },
    { "browser/join", iw_lua_browser_join },
    { "browser/details", iw_lua_browser_details },
    { "browser/menu", iw_lua_browser_menu },
    { "menus/browser", iw6_lua_menus_browser },
    { "menus/stats_menu", iw6_lua_menus_stats_menu },
    { "options/settings", iw_lua_options_settings },
    { "options/engine", iw_lua_options_engine },
    { "options/choices", iw_lua_options_choices },
    { "menus/pc_options", iw6_lua_menus_pc_options },
    { "keyboard/binds", iw_lua_keyboard_binds },
    { "keyboard/modules", iw_lua_keyboard_modules },
    { "keyboard/screen", iw_lua_keyboard_screen },
    { "menus/kbm", iw6_lua_menus_kbm },
    { "menus/killstreaks", iw6_lua_menus_killstreaks },
    { "menus/common", iw_lua_menus_common },
    { "menus/mods", iw6_lua_menus_mods },
    { "menus/buttons", iw6_lua_menus_buttons },
    { "menus/scoreboard", iw6_lua_menus_scoreboard },
    { "menus/pause", iw6_lua_menus_pause },
    { "menus/hooks", iw6_lua_menus_hooks },
};

static lua_script_parts_t g_menus = { "ffotd.lua", LUA_PARTS(MENUS_PARTS) };

using find_asset_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);
using require_module_t = char (*)(const char* name, uintptr_t state);
using lua_reader_t = const char* (*)(uintptr_t state, void* data, uint64_t* size);

static constexpr char LUA_FOLDER[] = "ui/lui";
static constexpr char FFOTD_ASSET[] = "ui/lui/ffotd.lua";
static constexpr char FFOTD_MODULE[] = "lui.ffotd";
static constexpr char MAIN_MODULE[] = "LUI.mp_menus.main";

static uintptr_t g_base = 0;
static lua_file_t g_ffotd = {};
static volatile bool g_served = false;
static int g_loads = 0;

static void* DB_FindXAssetHeader_s = nullptr;
static void* LUI_UpdateFFotD_s = nullptr;
static void* LuaFile_Reader_s = nullptr;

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

static void* LUI_ReportError_s = nullptr;

using report_error_t = uint64_t (*)(const char* text, uintptr_t state);
using to_string_t = const char* (*)(uintptr_t state, uintptr_t slot, size_t* length);

static uint64_t LUI_ReportError_d(const char* text, uintptr_t state)
{
    const char* message = nullptr;

    if (state)
    {
        const uintptr_t top = *(const uintptr_t*)(state + LUA_TOP) - LUA_SLOT;

        if (top >= *(const uintptr_t*)(state + LUA_BASE))
            message = ((to_string_t)(g_base + iw6_addr::lua::hks_tolstring))(state, top, nullptr);
    }

    log_error("lua", "%s%s%s", text ? text : "Lua error", message ? ": " : "", message ? message : "");

    if (message)
        lua_parts_explain(&g_menus, LUA_FOLDER, message);

    return ((report_error_t)LUI_ReportError_s)(text, state);
}

static void* LUI_RequireModule_s = nullptr;

static bool load_codx(uintptr_t state)
{
    uint8_t* const checked = (uint8_t*)(g_base + iw6_addr::lua::luiFFotDChecked);

    if ((*checked & 1) || !state)
        return false;

    *checked = 1;

    const bool loaded = ((require_module_t)LUI_RequireModule_s)(FFOTD_MODULE, state) != 0;

    if (!loaded && g_loads < 8)
    {
        ++g_loads;
        log_error("lua", "CoD-x's menus did not load");
    }

    return loaded;
}

static char LUI_RequireModule_d(const char* name, uintptr_t state)
{
    const char result = ((require_module_t)LUI_RequireModule_s)(name, state);

    if (result && name && str_equals_nocase(name, MAIN_MODULE))
    {
        crash_boot_watch();
        load_codx(state);
    }

    return result;
}

static uint64_t LUI_UpdateFFotD_d()
{
    return load_codx(*(const uintptr_t*)(g_base + iw6_addr::lua::luiState)) ? 1 : 0;
}

static constexpr char EXIT_DVAR[] = "codx_exit";
static bool g_exiting = false;

static volatile bool g_restart = false;
static volatile int g_open_lock = 0;
static char g_open_menu[64] = {};

using lui_open_menu_t = void (*)(int32_t client, const char* menu, uintptr_t state);

void iw6_lui_open(const char* menu)
{
    spin_lock(&g_open_lock);
    str_copy(g_open_menu, sizeof(g_open_menu), menu);
    spin_unlock(&g_open_lock);
}

static void open_requested_menu()
{
    char menu[64];

    spin_lock(&g_open_lock);
    str_copy(menu, sizeof(menu), g_open_menu);
    g_open_menu[0] = 0;
    spin_unlock(&g_open_lock);

    if (!menu[0])
        return;

    const uintptr_t state = *(const uintptr_t*)(g_base + iw6_addr::lua::luiState);

    if (!state)
    {
        const console_reply_t reply;

        log_warning("lui_open", "the menus are not running");
        return;
    }

    ((lui_open_menu_t)(g_base + iw6_addr::lua::LUI_OpenMenu))(0, menu, state);
}

void iw6_lui_restart()
{
    g_restart = true;
}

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

void iw6_lua_frame()
{
    report_lua_error();
    open_requested_menu();

    if (g_restart)
    {
        g_restart = false;
        g_loads = 0;
        ((void (*)())(g_base + iw6_addr::lua::LUI_Restart))();
    }

    char exit_request[8];

    if (iw_dvar_text(iw_dvar_find(EXIT_DVAR), IW_DVAR_CURRENT, exit_request, sizeof(exit_request)) && !strcmp(exit_request, "1") && !g_exiting)
    {
        g_exiting = true;
        system_exit();
    }
}

bool iw6_lua_install()
{
    g_base = (uintptr_t)get_base_address();

    static constexpr uint8_t JMP_SHORT = 0xEB;

    if (!patch_value<uint8_t>(g_base + iw6_addr::lua::Parser_LocalVarLimitBranch, JMP_SHORT))
        log_warning("lua", "the Lua local variable limit was not raised");

    static constexpr uint32_t REGISTER_LIMIT = 250;
    bool raised = true;

    for (const uintptr_t immediate : iw6_addr::lua::Code_RegisterLimitImmediates)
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

    const bool reader = HOOK(LuaFile_Reader, g_base + iw6_addr::lua::LuaFile_Reader);
    const bool asset = HOOK(DB_FindXAssetHeader, g_base + iw6_addr::lua::DB_FindXAssetHeader);

    const bool early = HOOK(LUI_RequireModule, g_base + iw6_addr::lua::LUI_RequireModule);
    const bool update = HOOK(LUI_UpdateFFotD, g_base + iw6_addr::lua::LUI_UpdateFFotD);

    if (!early)
        log_warning("lua", "CoD-x's menus will load after the first menu");

    if (!HOOK(LUI_ReportError, g_base + iw6_addr::lua::LUI_ReportError))
        log_warning("lua", "Lua errors will not be logged");

    if (!reader || !asset || !update)
        log_error("lua", "CoD-x's menus could not be hooked");

    return reader && asset && update;
}
