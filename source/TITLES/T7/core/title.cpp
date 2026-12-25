#include "TITLES/T7/includes.hpp"

static bool install()
{
    t7_render_reserve();
    t7_zoneload_reserve();
    t7_crash_install();
    t7_enginelog_install();
    t7_output_install();
    t7_dvarlimit_install();
    t7_psn_install();
    t7_demonware_install();
    t7_storage_install();
    t7_usermaps_install();
    t7_builtins_install();
    t7_mod_menus_install();
    t7_map_guards_install();
    t7_script_room_install();
    t7_asset_room_install();
    t7_table_text_install();
    t7_gsc_install();
    t7_unlock_install();
    t7_loot_install();
    t7_emblems_install();
    t7_names_install();
    t7_dvar_protect_install();
    t7_strings_guard_install();
    t7_voice_install();
    t7_playlists_install();
    t7_localize_install();
    t7_splitscreen_install();
    t7_graphics_install();
    t7_statsync_install();
    t7_lua_install();
    t7_images_install();
    t7_servers_install();
    t7_join_install();
    t7_host_install();
    t7_lan_install();
    t7_lobby_install();
    t7_frame_install();
    t7_kbm_install();
    t7_text_install();
    t7_overlay_install();
    t7_commands_install();

    return t7_console_install();
}

static void tick()
{
    t7_console_tick();
    t7_commands_tick();
    t7_psn_tick();
    t7_demonware_tick();
}

static void uninstall()
{
    t7_console_remove();
    t7_overlay_remove();
    t7_kbm_remove();
}

static const title_t g_title = { game::T7, "T7 (Black Ops III)", install, tick, uninstall };

const title_t* t7_title()
{
    return &g_title;
}
