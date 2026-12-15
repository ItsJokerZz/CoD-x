#include "TITLES/IW6/includes.hpp"

static constexpr uint32_t ASSET_TYPE_LUAFILE = 53;
static constexpr uint32_t ASSET_TYPE_LOCALIZE = 32;
static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_SLOT = 16;
static constexpr size_t LUA_BASE = 80;

EMBED_TEXT(iw6_lua_menus_browser_rows, "source/data/IW6/lua/menus/browser_rows.lua");
EMBED_TEXT(iw6_lua_menus_browser_menu, "source/data/IW6/lua/menus/browser_menu.lua");
EMBED_TEXT(iw6_lua_menus_stats_menu, "source/data/IW6/lua/menus/stats_menu.lua");
EMBED_TEXT(iw6_lua_menus_pc_options, "source/data/IW6/lua/menus/pc_options.lua");
EMBED_TEXT(iw6_lua_menus_kbm, "source/data/IW6/lua/menus/kbm.lua");
EMBED_TEXT(iw6_lua_menus_killstreaks, "source/data/IW6/lua/menus/killstreaks.lua");
EMBED_TEXT(iw6_lua_menus_buttons, "source/data/IW6/lua/menus/buttons.lua");
EMBED_TEXT(iw6_lua_menus_hooks, "source/data/IW6/lua/menus/hooks.lua");

static const lua_part_t MENUS_PARTS[] = {
    { "menus/browser_rows", iw6_lua_menus_browser_rows },
    { "menus/browser_menu", iw6_lua_menus_browser_menu },
    { "menus/stats_menu", iw6_lua_menus_stats_menu },
    { "menus/pc_options", iw6_lua_menus_pc_options },
    { "menus/kbm", iw6_lua_menus_kbm },
    { "menus/killstreaks", iw6_lua_menus_killstreaks },
    { "menus/buttons", iw6_lua_menus_buttons },
    { "menus/hooks", iw6_lua_menus_hooks },
};

static lua_script_parts_t g_menus = { "codx/menus.lua", LUA_PARTS(MENUS_PARTS) };

using find_asset_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);
using require_module_t = char (*)(const char* name, uintptr_t state);
using lua_reader_t = const char* (*)(uintptr_t state, void* data, uint64_t* size);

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

    printf("[lua] %s%s%s\n", text ? text : "Lua error", message ? ": " : "", message ? message : "");

    if (message)
        lua_parts_explain(&g_menus, "codx", message);

    return ((report_error_t)LUI_ReportError_s)(text, state);
}

static void* LUI_RequireModule_s = nullptr;

static bool load_codx(uintptr_t state, const char* when)
{
    uint8_t* const checked = (uint8_t*)(g_base + iw6_addr::lua::luiFFotDChecked);

    if ((*checked & 1) || !state)
        return false;

    *checked = 1;

    const bool loaded = ((require_module_t)LUI_RequireModule_s)(FFOTD_MODULE, state) != 0;

    if (!loaded && g_loads < 8)
    {
        ++g_loads;
        printf("[lua] CoD-x's Lua did NOT load %s, see the game's Lua error\n", when);
    }

    return loaded;
}

static char LUI_RequireModule_d(const char* name, uintptr_t state)
{
    const char result = ((require_module_t)LUI_RequireModule_s)(name, state);

    if (result && name && str_equals_nocase(name, MAIN_MODULE))
    {
        boot_mark("LUI main menus loaded");
        crash_boot_watch();
        load_codx(state, "right after LUI.mp_menus.main, before the first menu opens");
    }

    return result;
}

static uint64_t LUI_UpdateFFotD_d()
{
    return load_codx(*(const uintptr_t*)(g_base + iw6_addr::lua::luiState), "on the first LUI frame") ? 1 : 0;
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
        console_error("lui_open", "LUI is not running");
        return;
    }

    ((lui_open_menu_t)(g_base + iw6_addr::lua::LUI_OpenMenu))(0, menu, state);
    console_reply("lui_open", "opened %s", menu);
}

void iw6_lui_restart()
{
    g_restart = true;
    console_reply("lui_restart", "restarting the menus and every Lua script on the next frame");
}

void iw6_lua_frame()
{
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
        printf("[lua] Exit Game picked in the Main Menu popup\n");
        system_exit();
    }
}

bool iw6_lua_install()
{
    g_base = (uintptr_t)get_base_address();

    static constexpr uint8_t JMP_SHORT = 0xEB;

    if (!patch_value<uint8_t>(g_base + iw6_addr::lua::Parser_LocalVarLimitBranch, JMP_SHORT))
        printf("[lua] the Lua compiler's local variable limit could not be patched\n");

    static constexpr uint32_t REGISTER_LIMIT = 250;
    bool raised = true;

    for (const uintptr_t immediate : iw6_addr::lua::Code_RegisterLimitImmediates)
        raised = patch_value<uint32_t>(g_base + immediate, REGISTER_LIMIT) && raised;

    if (!raised)
        printf("[lua] the Lua compiler's register limit could not be fully raised\n");

    const char* const script = lua_parts_join(&g_menus);

    if (!script)
    {
        printf("[lua] no memory to build CoD-x's Lua, the game's menus stay stock\n");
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
        printf("[lua] the module loader could not be hooked, CoD-x's menu changes apply from the first LUI frame (after the first menu)\n");

    if (!HOOK(LUI_ReportError, g_base + iw6_addr::lua::LUI_ReportError))
        printf("[lua] the game's Lua error report could not be hooked, Lua errors are not logged\n");

    if (!reader || !asset || !update)
        printf("[lua] CoD-x's Lua may not load: reader %s, asset %s, ffotd %s\n", reader ? "on" : "FAILED", asset ? "on" : "FAILED", update ? "on" : "FAILED");

    return reader && asset && update;
}
