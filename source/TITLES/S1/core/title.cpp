#include "TITLES/S1/includes.hpp"

static bool install()
{
    g_iw = s1_engine();

    iw_errors_install();
    iw_fastfiles_install();
    s1_mode_install();
    s1_localize_install();
    s1_lua_install();
    s1_vlobby_install();
    s1_party_install();
    s1_psn_install();
    s1_emblems_install();
    s1_unlock_install();
    s1_gsc_install();
    iw_mods_install();
    s1_demonware_install();
    iw_overlay_install();
    s1_colors_install();
    s1_name_install();
    s1_join_install();
    s1_content_install();
    s1_cards_install();
    s1_storage_install();
    s1_graphics_install();
    iw_server_install();
    iw_chat_install();
    iw_kbm_install();
    s1_frame_install();
    iw_commands_register();

    return iw_console_install();
}

static void tick()
{
    iw_console_tick();
    s1_demonware_tick();
}

static void uninstall()
{
    iw_console_remove();
    iw_overlay_remove();
}

static const title_t g_title = { game::S1, "S1 (Advanced Warfare)", install, tick, uninstall };

const title_t* s1_title()
{
    return &g_title;
}
