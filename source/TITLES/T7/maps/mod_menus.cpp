#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

using kill_server_t = void (*)(uint64_t controller);

static constexpr int CHECK_FRAMES = 15;
static constexpr uint64_t SETTLE_US = 1000ull * 1000;
static constexpr uint64_t BUILD_LIMIT_US = 45ull * 1000 * 1000;
static constexpr char OPEN_DVAR[] = "codx_mods_open";
static constexpr char BUILT_DVAR[] = "codx_menus_built";
static constexpr char PROBE[] = "local l=rawget(_G,\"LUI\") local m=l and l.createMenu if m and (m.Main or m.main) then Engine.SetDvar(\"codx_menus_built\",\"1\") end";
static constexpr int TRIES_MAX = 3;
static constexpr uint64_t RELOAD_WINDOW_US = 60ull * 1000 * 1000;
static constexpr int MOVIE_START = 0;
static constexpr int MOVIE_SPINNER = 1;
static constexpr int MOVIE_LOOP = 2;

static void* Cinematic_StartPlayback_s = nullptr;
static bool g_quiet = false;
static int g_frames = 0;
static bool g_checking = false;
static bool g_swapping = false;
static volatile bool g_restart_wanted = false;
static t7_mod_list_t g_ui_mods = {};
static int g_reloads = 0;
static int g_applies = 0;
static uint64_t g_window_since = 0;
static t7_mod_list_t g_last_wanted = {};
static uint64_t g_idle_since = 0;

static uint64_t Cinematic_StartPlayback_d(HOOK_ARGS)
{
    const uint64_t* const movies = (const uint64_t*)game_offset(t7_addr::client::frontendMovies);

    if (g_quiet && a1 && movies[MOVIE_SPINNER] && (a1 == movies[MOVIE_START] || a1 == movies[MOVIE_LOOP]))
        a1 = movies[MOVIE_SPINNER];

    return ((hook_passthrough_t)Cinematic_StartPlayback_s)(HOOK_FORWARD);
}

static void restart_menus()
{
    outdate_menu_scripts();
    g_quiet = Cinematic_StartPlayback_s != nullptr;
    ((kill_server_t)game_offset(t7_addr::maps::SV_KillServer))(0);
    g_quiet = false;
    g_idle_since = 0;
    free_menu_scripts();
}

static void reload_menus()
{
    menu_file_mods(&g_ui_mods);
    g_checking = true;
    log_info("maps", "Reloading the menus, %d loaded mod(s) change them", g_ui_mods.count);
    restart_menus();
}

void t7_usermap::outdate_menus()
{
    g_ui_mods.count = 0;
}

bool t7_usermap::swapping_menu_mods()
{
    return g_swapping;
}

void t7_usermap::menu_mods_swapped()
{
    g_swapping = false;
}

static void swap_mods()
{
    log_info("maps", "Restarting the menus with other mods");
    g_swapping = true;
    restart_menus();

    if (g_swapping)
    {
        g_swapping = false;
        outdate_menus();
        log_warning("maps", "The game did not unload its menus, the mods change on their own");

        if (free_menu_mods())
            load_menu_mods(menu_mode_there());

        return;
    }

    menu_file_mods(&g_ui_mods);
    g_checking = g_ui_mods.count != 0;
}

void t7_mod_menus_restart()
{
    g_restart_wanted = true;
}

void t7_mod_menus_started()
{
    g_ui_mods.count = 0;

    if (t7_database_idle())
        menu_file_mods(&g_ui_mods);

    g_checking = g_ui_mods.count != 0;
}

static void turn_off_broken()
{
    if (t7_download_borrows_mods())
        return;

    for (int i = active_mods() - 1; i >= 0; --i)
    {
        if (!menu_files_of(i))
            continue;

        t7_mod_list_t chosen;

        t7_mods_chosen(&chosen);
        log_warning("maps", "The menus did not build with the mod %s, so it is off", active_mod_name(i));
        notify("CoD-x: %s is off, its menus don't work on this console", active_mod_name(i));

        if (t7_mods_remove(&chosen, active_mod_name(i)))
            t7_mods_choose(chosen);

        return;
    }
}

static void check_built(uint64_t now)
{
    if (!g_checking)
        return;

    t7_dvar_set(BUILT_DVAR, "0");

    if (t7_lua_run_cached(PROBE, "@codx/menus_probe") && t7_dvar_on(BUILT_DVAR, false))
    {
        g_checking = false;
        return;
    }

    if (time_since(now, g_idle_since) < BUILD_LIMIT_US)
        return;

    g_checking = false;
    turn_off_broken();
}

static bool apply_mods()
{
    t7_mod_list_t wanted;

    t7_usermaps_menus_wanted(&wanted);

    if (!t7_mods_same(wanted, g_last_wanted))
    {
        g_last_wanted = wanted;
        g_applies = 0;

        if (t7_usermaps_menus_current() && menu_mods_there() == (wanted.count != 0))
            return false;
    }
    else if (t7_usermaps_menus_current())
    {
        if (menu_mods_there())
            g_applies = 0;

        if (menu_mods_there() || !menu_mods_expected() || !wanted.count)
            return false;
    }

    if (g_applies >= TRIES_MAX)
        return false;

    ++g_applies;

    if (wanted.count)
        notify("CoD-x: loading your mods");

    if (menu_mods_there())
        swap_mods();
    else if (free_menu_mods())
        load_menu_mods(menu_mode_there());

    g_idle_since = 0;

    return true;
}

void t7_mod_menus_frame()
{
    if (++g_frames < CHECK_FRAMES)
        return;

    g_frames = 0;

    if (t7_lobby_in_level())
    {
        g_applies = 0;
        g_idle_since = 0;
        g_restart_wanted = false;
        return;
    }

    if (t7_join_loading_map() || t7_join_in_match() || !t7_database_idle())
    {
        g_idle_since = 0;
        return;
    }

    const uint64_t now = sceKernelGetProcessTime();

    if (!g_idle_since)
        g_idle_since = now;

    check_built(now);

    if (drop_failed_mods())
        return;

    t7_lobby_host_t host;

    if (g_checking || time_since(now, g_idle_since) < SETTLE_US || t7_dvar_on(OPEN_DVAR, false) || t7_download_borrows_mods() || t7_lobby_guest(&host))
        return;

    if (apply_mods())
        return;

    if (g_restart_wanted)
    {
        g_restart_wanted = false;
        reload_menus();
        return;
    }

    t7_mod_list_t menu_mods;

    menu_file_mods(&menu_mods);

    if (t7_mods_same(menu_mods, g_ui_mods))
        return;

    if (time_since(now, g_window_since) > RELOAD_WINDOW_US)
    {
        g_window_since = now;
        g_reloads = 0;
    }

    if (g_reloads >= TRIES_MAX)
        return;

    ++g_reloads;
    reload_menus();
}

void t7_mod_menus_install()
{
    if (!HOOK(Cinematic_StartPlayback, game_offset(t7_addr::client::Cinematic_StartPlayback)))
        log_warning("maps", "The menus show their intro video when mods are loaded, a hook failed.");
}
