#include "TITLES/IW6/includes.hpp"

static bool install()
{
    iw6_errors_install();
    iw6_psn_install();
    iw6_party_install();
    iw6_join_install();
    iw6_content_install();
    iw6_playerdata_install();
    iw6_unlock_install();
    iw6_name_install();
    iw6_server_install();
    iw6_localize_install();
    iw6_lua_install();
    iw6_population_install();
    iw6_chat_install();
    iw6_overlay_install();
    iw6_colors_install();
    iw6_kbm_install();
    iw6_gsc_install();
    iw6_mods_install();
    iw6_frame_install();

    return iw6_console_install();
}

static void tick()
{
    iw6_users_tick();
    iw6_console_tick();
    iw6_demonware_tick();
}

static void uninstall()
{
    iw6_console_remove();
    iw6_overlay_remove();
}

static const title_t g_title = { game::IW6, "IW6 (Ghosts)", install, tick, uninstall };

const title_t* iw6_title()
{
    return &g_title;
}
