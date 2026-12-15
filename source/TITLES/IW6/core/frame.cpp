#include "TITLES/IW6/includes.hpp"

static void* Com_Frame_Try_Block_Function_s = nullptr;
static bool g_first_frame = false;

static uint64_t Com_Frame_Try_Block_Function_d(HOOK_ARGS)
{
    if (!g_first_frame)
    {
        g_first_frame = true;
        boot_mark("first game frame");
    }

    crash_frame_tick();
    codx_clock_now();
    iw_console_frame();
    iw6_name_frame();
    iw_server_frame();
    iw_overlay_poll();
    iw6_unlock_frame();
    iw6_storage_frame();
    iw6_playerdata_frame();
    iw_localize_frame();
    iw6_lua_frame();
    iw6_graphics_frame();
    iw_binds_frame();
    iw_kbm_frame();
    iw6_population_frame();
    iw_browser_frame();
    iw_mods_frame();
    iw6_join_frame();
    iw6_protocol_frame();
    iw6_streaks_frame();
    iw6_host_frame();

    return ((hook_passthrough_t)Com_Frame_Try_Block_Function_s)(HOOK_FORWARD);
}

bool iw6_frame_install()
{
    return HOOK(Com_Frame_Try_Block_Function, (uintptr_t)get_base_address() + iw6_addr::console::Com_Frame_Try_Block_Function);
}
