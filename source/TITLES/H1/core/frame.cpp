#include "TITLES/H1/includes.hpp"

static void* Com_Frame_Try_Block_Function_s = nullptr;
static bool g_first_frame = false;

static uint64_t Com_Frame_Try_Block_Function_d(HOOK_ARGS)
{
    if (!g_first_frame)
    {
        g_first_frame = true;
        boot_mark("first game frame");
        iw_overlay_install();
    }

    crash_frame_tick();
    codx_clock_now();
    iw_console_frame();
    iw_overlay_poll();
    h1_storage_frame();
    h1_name_frame();
    h1_demonware_frame();
    h1_party_frame();
    h1_unlock_frame();
    h1_stats_frame();
    h1_depot_frame();
    h1_join_frame();
    h1_host_frame();
    iw_localize_frame();
    h1_motd_frame();
    h1_lua_frame();
    h1_graphics_frame();
    iw_browser_frame();
    iw_mods_frame();
    iw_binds_frame();
    iw_kbm_frame();
    h1_cursor_frame();
    iw_server_frame();

    const uint64_t result = ((hook_passthrough_t)Com_Frame_Try_Block_Function_s)(HOOK_FORWARD);
    h1_colors_frame();

    return result;
}

bool h1_frame_install()
{
    return HOOK(Com_Frame_Try_Block_Function, (uintptr_t)get_base_address() + h1_addr::console::Com_Frame_Try_Block_Function);
}
