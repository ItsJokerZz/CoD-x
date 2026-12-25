#include "includes.hpp"

static constexpr size_t TITLE_STACK = 256 * 1024;
static constexpr unsigned TITLE_TICK_US = 50 * 1000;

static const title_t* g_title = nullptr;
static ScePthread g_thread;
static bool g_running = false;
static volatile int g_stop = 0;

static void* run(void*)
{
    while (!g_stop)
    {
        g_title->tick();
        sceKernelUsleep(TITLE_TICK_US);
    }

    return nullptr;
}

static void start_thread()
{
    g_stop = 0;
    g_running = thread_start(&g_thread, run, "CoD-x Title", TITLE_STACK, false);

    if (!g_running)
        log_warning("title", "could not start the %s thread", g_title->name);
}

bool title_start(const title_t* title)
{
    if (g_title || !title || !title->install || title->id != g_game)
        return false;

    g_title = title;

    const bool installed = title->install();

    if (!installed)
        log_error("title", "%s could not be set up", title->name);

    if (installed && title->tick)
        start_thread();

    return installed;
}

void title_stop()
{
    if (!g_title)
        return;

    if (g_running)
    {
        g_stop = 1;
        scePthreadJoin(g_thread, nullptr);
        g_running = false;
    }

    if (g_title->uninstall)
        g_title->uninstall();

    g_title = nullptr;
}
