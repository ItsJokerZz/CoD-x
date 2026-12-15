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
static constexpr char FFOTD_ASSET[] = "ui/LUI/ffotd.lua";
static constexpr char FFOTD_MODULE[] = "LUI.ffotd";
static constexpr char MAIN_MODULE[] = "LUI.mp_menus.main";

EMBED_TEXT(s1_lua_menus_browser_rows, "source/data/S1/lua/menus/browser_rows.lua");
EMBED_TEXT(s1_lua_menus_browser_menu, "source/data/S1/lua/menus/browser_menu.lua");
EMBED_TEXT(s1_lua_menus_loot, "source/data/S1/lua/menus/loot.lua");
EMBED_TEXT(s1_lua_menus_stats_menu, "source/data/S1/lua/menus/stats_menu.lua");
EMBED_TEXT(s1_lua_menus_pc_options, "source/data/S1/lua/menus/pc_options.lua");
EMBED_TEXT(s1_lua_menus_kbm, "source/data/S1/lua/menus/kbm.lua");
EMBED_TEXT(s1_lua_menus_buttons, "source/data/S1/lua/menus/buttons.lua");
EMBED_TEXT(s1_lua_menus_hooks, "source/data/S1/lua/menus/hooks.lua");

static const lua_part_t MENUS_PARTS[] = {
    { "menus/browser_rows", s1_lua_menus_browser_rows },
    { "menus/browser_menu", s1_lua_menus_browser_menu },
    { "menus/loot", s1_lua_menus_loot },
    { "menus/stats_menu", s1_lua_menus_stats_menu },
    { "menus/pc_options", s1_lua_menus_pc_options },
    { "menus/kbm", s1_lua_menus_kbm },
    { "menus/buttons", s1_lua_menus_buttons },
    { "menus/hooks", s1_lua_menus_hooks },
};

static lua_script_parts_t g_menus = { "codx/menus.lua", LUA_PARTS(MENUS_PARTS) };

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

    printf("[lua] %s%s%s\n", text ? text : "Lua error", message ? ": " : "", message ? message : "");

    if (message)
        lua_parts_explain(&g_menus, "codx", message);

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
        printf("[lua] CoD-x's Lua did not load, see the Lua error above\n");

    return result;
}

static volatile bool g_restart = false;

void s1_lui_restart()
{
    g_restart = true;
    console_reply("lui_restart", "restarting the menus and every Lua script on the next frame");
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
        printf("[lua] the game's Lua error report could not be hooked, Lua errors are not logged\n");

    static constexpr uint8_t JMP_SHORT = 0xEB;

    if (!patch_value<uint8_t>(g_base + s1_addr::lua::Parser_LocalVarLimitBranch, JMP_SHORT))
        printf("[lua] the Lua compiler's local variable limit could not be patched\n");

    static constexpr uint32_t REGISTER_LIMIT = 250;
    bool raised = true;

    for (const uintptr_t immediate : s1_addr::lua::Code_RegisterLimitImmediates)
        raised = patch_value<uint32_t>(g_base + immediate, REGISTER_LIMIT) && raised;

    if (!raised)
        printf("[lua] the Lua compiler's register limit could not be raised everywhere\n");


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

    const bool reader = HOOK(LuaFile_Reader, g_base + s1_addr::lua::LuaFile_Reader);
    const bool asset = HOOK(DB_FindXAssetHeader, g_base + s1_addr::drawing::DB_FindXAssetHeader);
    const bool require = HOOK(LUI_RequireModule, g_base + s1_addr::lua::LUI_RequireModule);

    if (!reader || !asset || !require)
        printf("[lua] CoD-x's Lua cannot load: reader %s, asset %s, module loader %s\n", reader ? "on" : "FAILED", asset ? "on" : "FAILED", require ? "on" : "FAILED");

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
    printf("[lua] CoD-x menu error in %s\n", text);
}

void s1_lua_frame()
{
    char exit_request[8];

    report_lua_error();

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
