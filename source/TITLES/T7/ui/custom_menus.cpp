#include "TITLES/T7/includes.hpp"

static constexpr size_t MAP_NAME_SPAN = 64;
static constexpr size_t MODULE_NAME_SPAN = 16;
static constexpr char FIRST_MODULE[] = "ui.LUI.LUI";

static void* LUI_LoadModule_s = nullptr;
static uintptr_t g_ready_state = 0;

void t7_custom_menus_prepare(uintptr_t state)
{
    const uintptr_t map_at = (uintptr_t)get_base_address() + t7_addr::client::currentMap;
    const char* const map = readable(map_at, MAP_NAME_SPAN) ? (const char*)map_at : "";

    if (!state || state == g_ready_state || !t7_usermaps_menus_need_pc(map) || !t7_lua_try_lock())
        return;

    char* const info = t7_usermaps_menu_info(map);

    if (info)
    {
        g_ready_state = state;

        if (t7_lua_exec_on(state, info, "@codx/custom_menus_info") && t7_lua_exec_on(state, t7_lua_custom_menus_source(), "@codx/custom_menus.lua"))
            log_info("lua", "PC menu support is in for %s", map);
        else
            log_error("lua", "PC menu support did not load for %s, its own menus may not work", map);
    }

    codx_free(info);
    t7_lua_unlock();
}

static uint64_t LUI_LoadModule_d(HOOK_ARGS)
{
    const uintptr_t state = *(const uintptr_t*)((uintptr_t)get_base_address() + t7_addr::lua::luaState);

    if (a1 && a1 == state)
    {
        if (a2 && readable(a2, MODULE_NAME_SPAN) && !strncmp((const char*)a2, FIRST_MODULE, MODULE_NAME_SPAN))
        {
            g_ready_state = 0;
            t7_mod_menus_started();
        }

        t7_custom_menus_prepare(state);
    }

    return ((hook_passthrough_t)LUI_LoadModule_s)(HOOK_FORWARD);
}

void t7_custom_menus_install()
{
    if (!HOOK(LUI_LoadModule, (uintptr_t)get_base_address() + t7_addr::lua::LUI_LoadModule))
        log_error("lua", "custom map and mod menus may not work, the module hook failed");
}
