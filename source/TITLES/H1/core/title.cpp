#include "TITLES/H1/includes.hpp"

static bool install()
{
    g_iw = h1_engine();
    h1_dvar_names_build();
    h1_localize_install();
    h1_lua_install();
    iw_mods_install();
    h1_gsc_install();

    iw_errors_install();
    iw_fastfiles_install();
    h1_psn_install();
    h1_demonware_install();
    h1_party_install();
    h1_unlock_install();
    h1_join_install();
    h1_storage_install();
    h1_frame_install();
    h1_name_install();
    h1_colors_install();
    h1_graphics_install();
    iw_server_install();
    iw_chat_install();
    iw_kbm_install();
    iw_commands_register();

    return iw_console_install();
}

static void tick()
{
    iw_console_tick();
    h1_demonware_tick();
}

static void uninstall()
{
    iw_console_remove();
    iw_overlay_remove();
}

static const title_t g_title = { game::H1, "H1 (Modern Warfare Remastered)", install, tick, uninstall };

const title_t* h1_title()
{
    return &g_title;
}
