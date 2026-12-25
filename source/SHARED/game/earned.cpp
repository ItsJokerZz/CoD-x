#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/game/clan.hpp"
#include "SHARED/game/earned.hpp"
#include "SHARED/game/requests.hpp"
#include "SHARED/game/sealed.hpp"
#include "SHARED/game/users.hpp"

struct earned_t
{
    uint32_t version;
    int32_t  marked;
    int32_t  prestige;
    int32_t  xp;
    int32_t  xp_set;
};

static constexpr uint32_t EARNED_VERSION = 1;
static constexpr char EARNED_FILE[] = "earned";
static constexpr char EARNED_LABEL[] = "earned_stats";
static constexpr char EARNED_NOW[] = "codx_stats_earned";
static constexpr char EARNED_VALUES[] = "codx_stats_earned_values";
static constexpr char EARN_REQUEST[] = "codx_stats_earn";
static constexpr char RESET_REQUEST[] = "codx_stats_reset_earned";
static constexpr char FRESH_REQUEST[] = "codx_stats_fresh_start";
static constexpr size_t VALUE_SIZE = 64;

static earned_t g_earned = {};
static bool g_loaded = false;
static bool g_published = false;
static uintptr_t g_earn_dvar = 0;
static uintptr_t g_reset_dvar = 0;
static uintptr_t g_fresh_dvar = 0;

static void publish()
{
    char values[VALUE_SIZE];

    snprintf(values, sizeof(values), "%d %d %d", g_earned.prestige, g_earned.xp, g_earned.xp_set);
    iw_request_publish(EARNED_NOW, g_earned.marked ? "1" : "0");
    iw_request_publish(EARNED_VALUES, g_earned.marked ? values : "");
}

static void save()
{
    if (!g_earned.marked)
    {
        iw_sealed_remove(EARNED_FILE);
        return;
    }

    g_earned.version = EARNED_VERSION;
    iw_sealed_save("stats", EARNED_FILE, EARNED_LABEL, &g_earned, sizeof(g_earned));
}

static void take_earn(const char* value)
{
    int32_t prestige = 0;
    int32_t xp = 0;
    int32_t xp_set = 0;

    if (sscanf(value, "%d %d %d", &prestige, &xp, &xp_set) != 3)
        return;

    if (!g_earned.marked)
    {
        g_earned.marked = 1;
        g_earned.prestige = prestige;
        g_earned.xp = xp;
    }

    g_earned.xp_set = xp_set;
    save();
    publish();
    g_iw->stats_save();
}

static void take_reset()
{
    if (g_earned.marked)
        log_info("stats", "Stats reset to prestige %d and %d XP", g_earned.prestige, g_earned.xp);

    memset(&g_earned, 0, sizeof(g_earned));
    save();
    publish();
}

static void take_fresh_start()
{
    memset(&g_earned, 0, sizeof(g_earned));
    save();

    g_iw->stats_fresh_start();
}

void iw_earned_frame()
{
    if (!iw_console_ready() || !iw_user_id())
        return;

    if (!g_loaded)
    {
        g_loaded = true;
        iw_sealed_load("stats", EARNED_FILE, EARNED_LABEL, EARNED_VERSION, &g_earned, sizeof(g_earned));
    }

    if (!g_published)
    {
        g_published = true;
        publish();
        return;
    }

    char value[VALUE_SIZE];

    if (iw_request_take(&g_earn_dvar, EARN_REQUEST, value, sizeof(value)))
        take_earn(value);

    if (iw_request_take(&g_reset_dvar, RESET_REQUEST, value, sizeof(value)) && atoi(value) == 1)
        take_reset();

    if (g_iw->stats_fresh_start && iw_request_take(&g_fresh_dvar, FRESH_REQUEST, value, sizeof(value)) && atoi(value) == 1)
        take_fresh_start();
}
