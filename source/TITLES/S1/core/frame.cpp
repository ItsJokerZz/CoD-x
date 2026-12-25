#include "TITLES/S1/includes.hpp"

static void* Com_Frame_Try_Block_Function_s = nullptr;

static uint64_t Com_Frame_Try_Block_Function_d(HOOK_ARGS)
{
    crash_frame_tick();
    codx_clock_now();
    iw_name_frame();
    iw_console_frame();
    iw_players_frame();
    iw_server_frame();
    iw_toggles_frame();
    s1_unlock_frame();
    iw_mods_frame();
    iw_earned_frame();
    s1_loot_frame();
    iw_overlay_poll();
    iw_stats_frame();
    s1_vlobby_frame();
    s1_emblems_frame();
    iw_localize_frame();
    s1_lua_frame();
    iw_pictures_frame();
    iw_graphics_frame();
    s1_mode_frame();
    iw_browser_frame();
    s1_join_frame();
    s1_streaks_frame();
    iw_host_frame();
    iw_binds_frame();
    iw_kbm_frame();

    return ((hook_passthrough_t)Com_Frame_Try_Block_Function_s)(HOOK_FORWARD);
}

bool s1_frame_install()
{
    return HOOK(Com_Frame_Try_Block_Function, (uintptr_t)get_base_address() + s1_addr::console::Com_Frame_Try_Block_Function);
}
