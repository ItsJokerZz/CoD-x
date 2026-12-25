#include "includes.hpp"

static constexpr size_t CLIENT_STACK = 256 * 1024;
static constexpr unsigned CLIENT_TICK_US = 50 * 1000;
static constexpr unsigned SEARCH_TICK_US = 5 * 1000;
static constexpr uint64_t SEARCH_TAIL_US = 3 * 1000 * 1000;
static constexpr unsigned NET_RETRY_US = 2 * 1000 * 1000;
static constexpr int NET_ATTEMPTS = 30;
static constexpr int REFRESH_ATTEMPTS = 10;
static constexpr unsigned REFRESH_RETRY_TICKS = 600;

struct browser_t
{
    const server_profile_t* profile;
    server_list_t*          list;
    bool                    refreshed;
    int                     attempts;
    unsigned                since;
};

static ScePthread g_client;
static bool g_client_running = false;
static volatile int g_client_stop = 0;
static browser_t g_browsers[SERVER_LISTS_MAX];
static int g_browser_count = 0;

static bool wait_or_stop(unsigned microseconds)
{
    for (unsigned waited = 0; waited < microseconds && !g_client_stop; waited += CLIENT_TICK_US)
    {
        update_settle();
        sceKernelUsleep(CLIENT_TICK_US);
    }

    return g_client_stop != 0;
}

static bool bring_up_network()
{
    for (int attempt = 0; attempt < NET_ATTEMPTS && !g_client_stop; ++attempt)
    {
        if (net_init())
            return true;

        if (wait_or_stop(NET_RETRY_US))
            return false;
    }

    log_warning("client", "the network never came up, the server browser is off");
    return false;
}

static void open_browsers()
{
    g_browser_count = 0;

    for (int index = 0; g_browser_count < SERVER_LISTS_MAX; ++index)
    {
        const server_profile_t* profile = server_profile(g_game, index);

        if (!profile)
            break;

        server_list_t* list = serverlist_open(profile);

        if (!list)
        {
            log_warning("client", "could not open the %s server list", profile->name);
            continue;
        }

        g_browsers[g_browser_count++] = { profile, list, false, 0, 0 };
    }
}

static void refresh_step(browser_t& browser)
{
    if (serverlist_take_refresh(browser.list))
    {
        browser.refreshed = false;
        browser.attempts = 0;
        browser.since = 0;
    }

    if (browser.refreshed || browser.attempts >= REFRESH_ATTEMPTS)
        return;

    if (browser.attempts && ++browser.since < REFRESH_RETRY_TICKS)
        return;

    browser.since = 0;
    browser.refreshed = serverlist_refresh(browser.list);
    ++browser.attempts;

    if (!browser.refreshed && browser.attempts == REFRESH_ATTEMPTS)
        log_warning("client", "the master list for %s could not be requested, giving up", browser.profile->name);
}

static void* client_thread(void*)
{
    if (bring_up_network())
    {
        open_browsers();
        webconsole_start();
        update_check_start();

        uint64_t searched_at = 0;

        while (!g_client_stop)
        {
            net_poll();
            update_settle();

            for (int i = 0; i < g_browser_count; ++i)
            {
                serverlist_tick(g_browsers[i].list);
                refresh_step(g_browsers[i]);

                if (serverlist_searching(g_browsers[i].list))
                    searched_at = sceKernelGetProcessTime();
            }

            const bool busy = searched_at && sceKernelGetProcessTime() - searched_at < SEARCH_TAIL_US;

            for (unsigned waited = 0; waited < CLIENT_TICK_US && !g_client_stop; waited += SEARCH_TICK_US)
            {
                sceKernelUsleep(busy ? SEARCH_TICK_US : CLIENT_TICK_US);

                if (!busy)
                    break;

                net_poll();
            }
        }

        update_check_stop();
        webconsole_stop();

        for (int i = 0; i < g_browser_count; ++i)
            serverlist_close(g_browsers[i].list);

        g_browser_count = 0;
    }

    net_shutdown();

    return nullptr;
}

static void client_start()
{
    g_client_stop = 0;
    g_client_running = thread_start(&g_client, client_thread, "CoD-x Browser", CLIENT_STACK, false);

    if (!g_client_running)
        log_warning("client", "could not start the client thread");
}

static void client_stop()
{
    if (!g_client_running)
        return;

    g_client_stop = 1;
    scePthreadJoin(g_client, nullptr);
    g_client_running = false;
}

static constexpr uint64_t BOOT_FAULT_REGION = 2;
static constexpr uint64_t BOOT_FAULT_WINDOW_US = 60ull * 1000 * 1000;
static volatile int g_boot_fault_seen = 0;
static uint64_t g_boot_started = 0;

static bool boot_fault_shape(int signal, uint64_t fault, uint64_t rip)
{
    return signal == SIGSEGV && fault == rip && (rip >> 32) == BOOT_FAULT_REGION;
}

static bool known_boot_fault(int signal, uint64_t fault, uint64_t rip)
{
    return boot_fault_shape(signal, fault, rip) && __sync_lock_test_and_set(&g_boot_fault_seen, 1) == 0;
}

static bool boot_fault_repeat(int signal, uint64_t fault, uint64_t rip)
{
    return boot_fault_shape(signal, fault, rip) && !crash_frames_started() && sceKernelGetProcessTime() - g_boot_started < BOOT_FAULT_WINDOW_US;
}

static void* init_thread(void*)
{
    g_boot_started = sceKernelGetProcessTime();
    get_base_address();

    if (update_handover())
        return nullptr;

    detect_current_game();
    update_took_over();
    data_ensure_dirs();
    crash_set_filter(known_boot_fault);
    crash_set_quiet(boot_fault_repeat);
    crash_install();

    embed_trim();

    if (g_game == game::Unsupported)
        return nullptr;

    if (!embed_unpack())
    {
        log_error("embed", "CoD-x's built-in files could not be unpacked, CoD-x stays off");
        return nullptr;
    }

    client_start();
    title_start(title_for(g_game));

    return nullptr;
}

static void* fini_thread(void*)
{
    title_stop();
    client_stop();
    identity_shutdown();
    patch_restore_all();
    hook_release_all();
    crash_uninstall();

    return nullptr;
}

extern "C"
{
    UPDATE_STAYS int module_start(size_t argc, const void* args)
    {
        update_receive(argc, args);

        return update_leave(run_thread(init_thread, "CoD-x Init"));
    }

    UPDATE_STAYS int module_stop(size_t argc, const void* args)
    {
        return update_left() ? SCE_OK : run_thread(fini_thread, "CoD-x Fini");
    }
}
