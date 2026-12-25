#include "TITLES/IW6/includes.hpp"

static bool install()
{
    g_iw = iw6_engine();

    iw_errors_install();
    iw_fastfiles_install();
    iw6_psn_install();
    iw6_party_install();
    iw6_join_install();
    iw6_content_install();
    iw6_storage_install();
    iw6_playerdata_install();
    iw6_name_install();
    iw6_graphics_install();
    iw_server_install();
    iw6_localize_install();
    iw6_lua_install();
    iw6_population_install();
    iw6_chat_install();
    iw_overlay_install();
    iw6_colors_install();
    iw_kbm_install();
    iw6_gsc_install();
    iw_mods_install();
    iw6_frame_install();
    iw_commands_register();

    return iw_console_install();
}

static void tick()
{
    iw6_users_tick();
    iw_console_tick();
    iw6_demonware_tick();
}

static void uninstall()
{
    iw_console_remove();
    iw_overlay_remove();
}

static const title_t g_title = { game::IW6, "IW6 (Ghosts)", install, tick, uninstall };

const title_t* iw6_title()
{
    return &g_title;
}
