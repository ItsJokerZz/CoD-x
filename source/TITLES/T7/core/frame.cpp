#include "TITLES/T7/includes.hpp"

static void* Com_Frame_s = nullptr;

static uint64_t Com_Frame_d(HOOK_ARGS)
{
    crash_frame_tick();
    t7_console_frame();
    t7_join_frame();
    t7_host_frame();
    t7_lan_frame();
    t7_profiles_frame();
    t7_playlists_frame();
    t7_lua_frame();
    t7_servers_frame();
    t7_unlock_frame();
    t7_statsync_frame();
    t7_truestats_frame();
    t7_rounds_frame();
    t7_graphics_frame();
    t7_identity_frame();
    t7_emblems_frame();
    t7_support_frame();
    t7_quit_frame();
    t7_name_frame();
    t7_clanname_frame();
    t7_localize_frame();
    t7_chat_frame();
    t7_gamepad_frame();
    t7_pad_binds_frame();
    t7_autorun_frame();
    t7_dvarlimit_frame();
    t7_usermaps_frame();
    t7_download_frame();
    t7_workshop_frame();
    t7_lobby_frame();
    t7_mod_menus_frame();
    t7_output_mod_frame();
    t7_builtins_frame();
    t7_bgb_frame();
    t7_commands_frame();
    t7_sound_frame();
    t7_zoneload_frame();
    t7_images_frame();
    t7_overlay_poll();

    return ((hook_passthrough_t)Com_Frame_s)(HOOK_FORWARD);
}

bool t7_frame_install()
{
    return HOOK(Com_Frame, (uintptr_t)get_base_address() + t7_addr::console::Com_Frame);
}

bool t7_database_idle()
{
    const uint64_t flag = *(const uint64_t*)((uintptr_t)get_base_address() + t7_addr::assets::databaseReadyFlag);

    if (!flag)
        return false;

    uint64_t pattern = 0;

    return sceKernelPollEventFlag((SceKernelEventFlag)flag, 1, SCE_KERNEL_EVF_WAITMODE_AND, &pattern) == SCE_OK;
}
