#include "TITLES/H1/includes.hpp"

using report_error_t = uint64_t (*)();
using to_string_t = const char* (*)(uintptr_t state, uintptr_t slot, size_t* length);
using find_asset_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);
using require_module_t = char (*)(const char* name, uintptr_t state);
using lua_reader_t = const char* (*)(uintptr_t state, void* data, uint64_t* size);

static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_BASE = 80;
static constexpr size_t LUA_SLOT = 16;
static constexpr uint32_t ASSET_TYPE_LUAFILE = 60;
static constexpr uint32_t ASSET_TYPE_LOCALIZE = 36;
static constexpr uint32_t ASSET_TYPE_MATERIAL = 8;
static constexpr char FFOTD_ASSET[] = "ui/LUI/ffotd.lua";
static constexpr char FFOTD_MODULE[] = "LUI.ffotd";
static constexpr char MAIN_MODULE[] = "LUI.mp_menus.main";
static constexpr char MATCH_ASSET[] = "ui/LUI/codxmatch.lua";
static constexpr char MATCH_MODULE[] = "LUI.codxmatch";

EMBED_TEXT(h1_lua_menus_browser_rows, "source/data/H1/lua/menus/browser_rows.lua");
EMBED_TEXT(h1_lua_menus_browser_menu, "source/data/H1/lua/menus/browser_menu.lua");
EMBED_TEXT(h1_lua_menus_buttons, "source/data/H1/lua/menus/buttons.lua");
EMBED_TEXT(h1_lua_menus_hooks, "source/data/H1/lua/menus/hooks.lua");
EMBED_TEXT(h1_lua_menus_depot, "source/data/H1/lua/menus/depot.lua");
EMBED_TEXT(h1_lua_menus_stats_menu, "source/data/H1/lua/menus/stats_menu.lua");
EMBED_TEXT(h1_lua_menus_pc_options, "source/data/H1/lua/menus/pc_options.lua");
EMBED_TEXT(h1_lua_menus_kbm, "source/data/H1/lua/menus/kbm.lua");
EMBED_TEXT(h1_lua_match_ranked, "source/data/H1/lua/match/ranked.lua");
EMBED_TEXT(h1_lua_match_pause, "source/data/H1/lua/match/pause.lua");

static const lua_part_t MENUS_PARTS[] = {
    { "menus/browser_rows", h1_lua_menus_browser_rows },
    { "menus/browser_menu", h1_lua_menus_browser_menu },
    { "menus/buttons", h1_lua_menus_buttons },
    { "menus/hooks", h1_lua_menus_hooks },
    { "menus/depot", h1_lua_menus_depot },
    { "menus/stats_menu", h1_lua_menus_stats_menu },
    { "menus/pc_options", h1_lua_menus_pc_options },
    { "menus/kbm", h1_lua_menus_kbm },
};

static lua_script_parts_t g_menus = { "codx/menus.lua", LUA_PARTS(MENUS_PARTS) };

static const lua_part_t MATCH_PARTS[] = {
    { "match/ranked", h1_lua_match_ranked },
    { "match/pause", h1_lua_match_pause },
    { "menus/pc_options", h1_lua_menus_pc_options },
    { "menus/kbm", h1_lua_menus_kbm },
};

static lua_script_parts_t g_match_parts = { "codx/match.lua", LUA_PARTS(MATCH_PARTS) };

static uintptr_t g_base = 0;
static lua_file_t g_ffotd = {};
static volatile bool g_served = false;
static lua_file_t g_match = {};
static volatile bool g_match_served = false;

static void* LUI_ReportError_s = nullptr;
static void* DB_FindXAssetHeader_s = nullptr;
static void* LuaFile_Reader_s = nullptr;
static void* LUI_RequireModule_s = nullptr;
static void* Engine_GetDvarBool_s = nullptr;

using find_dvar_t = uintptr_t (*)(const char* name);
using lua_function_t = uint64_t (*)(uintptr_t state);

static constexpr uint8_t DVAR_TYPE_MALLEABLE_BOOL = 10;
static constexpr size_t DVAR_TYPE = 8;
static constexpr size_t DVAR_VALUE = 16;
static constexpr size_t LUA_SLOT_VALUE = 8;

static bool malleable_bool(uintptr_t dvar)
{
    const uint32_t* const keys = (const uint32_t*)(g_base + h1_addr::console::dvarMalleableKeys);
    const uint32_t* const value = (const uint32_t*)(dvar + DVAR_VALUE);
    const uint32_t where = (uint32_t)(dvar + DVAR_VALUE);
    const uint32_t index = *(const uint32_t*)(g_base + h1_addr::console::dvarMalleableIndex);

    const uint32_t words[4] = {
        ~(keys[0] ^ where ^ value[2]),
        where ^ keys[1] ^ value[2] ^ value[0],
        keys[2] ^ where ^ value[0] ^ value[3],
        keys[3] ^ where ^ value[3] ^ value[1],
    };

    return index < sizeof(words) && (((const uint8_t*)words)[index] & 1) != 0;
}

static uint64_t Engine_GetDvarBool_d(uintptr_t state)
{
    uintptr_t dvar = 0;
    const uintptr_t base = *(const uintptr_t*)(state + LUA_BASE);

    if (base < *(const uintptr_t*)(state + LUA_TOP))
    {
        const char* const name = ((to_string_t)(g_base + h1_addr::lua::hks_tolstring))(state, base, nullptr);

        if (name)
            dvar = ((find_dvar_t)(g_base + h1_addr::console::Dvar_FindVar))(name);
    }

    const uint64_t result = ((lua_function_t)Engine_GetDvarBool_s)(state);

    if (dvar && *(const uint8_t*)(dvar + DVAR_TYPE) == DVAR_TYPE_MALLEABLE_BOOL)
        *(int32_t*)(*(const uintptr_t*)(state + LUA_TOP) - LUA_SLOT + LUA_SLOT_VALUE) = malleable_bool(dvar) ? 1 : 0;

    return result;
}

static uint64_t LUI_ReportError_d()
{
    const uintptr_t state = *(const uintptr_t*)(g_base + h1_addr::lua::luiState);
    const char* message = nullptr;

    if (state)
    {
        const uintptr_t top = *(const uintptr_t*)(state + LUA_TOP) - LUA_SLOT;

        if (top >= *(const uintptr_t*)(state + LUA_BASE))
            message = ((to_string_t)(g_base + h1_addr::lua::hks_tolstring))(state, top, nullptr);
    }

    printf("[lua] Lua error%s%s\n", message ? ": " : "", message ? message : "");

    if (message)
        lua_parts_explain(&g_menus, "codx", message);

    return ((report_error_t)LUI_ReportError_s)();
}

static uint64_t DB_FindXAssetHeader_d(uint32_t type, const char* name, int32_t flags)
{
    if (type == ASSET_TYPE_LUAFILE && name && str_equals_nocase(name, FFOTD_ASSET))
    {
        g_served = false;
        return (uint64_t)&g_ffotd;
    }

    if (type == ASSET_TYPE_LUAFILE && name && g_match.buffer && str_equals_nocase(name, MATCH_ASSET))
    {
        g_match_served = false;
        return (uint64_t)&g_match;
    }

    if (type == ASSET_TYPE_MATERIAL && name && h1_cursor_name(name))
    {
        void* const cursor = h1_cursor_material();

        if (cursor)
            return (uint64_t)cursor;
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
    if (data == &g_match)
    {
        if (g_match_served)
        {
            if (size)
                *size = 0;

            return nullptr;
        }

        g_match_served = true;

        if (size)
            *size = (uint64_t)g_match.length;

        return g_match.buffer;
    }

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

    if (result && name && state && g_match.buffer && !*(const uint8_t*)(g_base + h1_addr::lua::luiFrontEnd) && str_equals_nocase(name, MAIN_MODULE))
    {
        if (!((require_module_t)LUI_RequireModule_s)(MATCH_MODULE, state))
            printf("[lua] CoD-x's match Lua did not load, see the Lua error above\n");

        return result;
    }

    if (!result || !name || !state || !str_equals_nocase(name, MAIN_MODULE) || !*(const uint8_t*)(g_base + h1_addr::lua::luiFrontEnd))
        return result;

    *(uint8_t*)(g_base + h1_addr::lua::luiFFotDChecked) = 1;

    if (!((require_module_t)LUI_RequireModule_s)(FFOTD_MODULE, state))
        printf("[lua] CoD-x's Lua did not load, see the Lua error above\n");

    return result;
}

void h1_lui_open(const char* menu)
{
    char command[128];

    snprintf(command, sizeof(command), "set codx_lui_open \"%s\"\n", menu);
    ((void (*)(int, const char*))(g_base + h1_addr::console::Cbuf_AddText))(0, command);
    console_reply("lui_open", "opening %s", menu);
}

bool h1_lua_install()
{
    g_base = (uintptr_t)get_base_address();
    h1_lua_trace_install();

    if (!HOOK(LUI_ReportError, g_base + h1_addr::lua::LUI_ReportError))
        printf("[lua] the game's Lua error report could not be hooked, Lua errors are not logged\n");

    static constexpr uint8_t NOP6[] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };

    if (!patch_code(g_base + h1_addr::lua::Parser_LocalVarLimitBranch, NOP6, sizeof(NOP6)))
        printf("[lua] the Lua compiler's local variable limit could not be patched\n");

    static constexpr uint32_t REGISTER_LIMIT = 250;
    bool raised = true;

    for (const uintptr_t immediate : h1_addr::lua::Code_RegisterLimitImmediates)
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

    const char* const match_script = lua_parts_join(&g_match_parts);

    if (match_script)
    {
        g_match.name = MATCH_ASSET;
        g_match.length = (int32_t)strlen(match_script);
        g_match.reserved = 0;
        g_match.buffer = match_script;
    }
    else
        printf("[lua] no memory to build CoD-x's match Lua, matches stay stock\n");

    if (!HOOK(Engine_GetDvarBool, g_base + h1_addr::lua::Engine_GetDvarBool))
        printf("[lua] Engine.GetDvarBool could not be hooked, private match menus may act like public ones\n");

    const bool reader = HOOK(LuaFile_Reader, g_base + h1_addr::lua::LuaFile_Reader);
    const bool asset = HOOK(DB_FindXAssetHeader, g_base + h1_addr::drawing::DB_FindXAssetHeader);
    const bool require = HOOK(LUI_RequireModule, g_base + h1_addr::lua::LUI_RequireModule);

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

void h1_lua_frame()
{
    char exit_request[8];

    report_lua_error();

    if (g_exiting || !iw_dvar_text(iw_dvar_find(EXIT_DVAR), IW_DVAR_CURRENT, exit_request, sizeof(exit_request)) || strcmp(exit_request, "1"))
        return;

    g_exiting = true;
    system_exit();
}
