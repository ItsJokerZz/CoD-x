#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/unlock.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/dvars.hpp"

static constexpr int TOGGLES_MAX = 16;
static constexpr char UNLOCK_PREFIX[] = "cg_unlockall_";
static constexpr char UNLIMITED_PREFIX[] = "cg_unlimited_";
static constexpr char STATS_MAX_COMMAND[] = "set codx_stats_max 1\n";

static iw_toggle_t* g_toggles = nullptr;
static int g_count = 0;
static volatile bool g_ready = false;

void iw_toggles_use(iw_toggle_t* toggles, int count)
{
    g_toggles = toggles;
    g_count = count < TOGGLES_MAX ? count : TOGGLES_MAX;
}

bool iw_toggles_ready()
{
    return g_ready;
}

bool iw_toggle_on(int index)
{
    const uintptr_t dvar = g_toggles ? g_toggles[index].handle : 0;

    return dvar && *(const uint8_t*)(dvar + IW_DVAR_CURRENT) != 0;
}

static void register_toggles()
{
    for (int i = 0; i < g_count; ++i)
    {
        const uintptr_t existing = iw_dvar_find(g_toggles[i].dvar);
        g_toggles[i].handle = existing ? existing : iw_register_bool(g_toggles[i].dvar, false, 0);
    }

    __sync_synchronize();
    g_ready = true;
}

static void save_changes()
{
    for (int i = 0; i < g_count; ++i)
    {
        const int now = iw_toggle_on(i) ? 1 : 0;

        if (now == g_toggles[i].seen)
            continue;

        const bool first = g_toggles[i].seen < 0;
        g_toggles[i].seen = now;

        if (first)
            continue;

        char line[64];
        snprintf(line, sizeof(line), "%s %d", g_toggles[i].dvar, now);

        if (!console_config_set(g_toggles[i].dvar, line))
            log_warning("unlock", "%s could not be saved to config.cfg", g_toggles[i].dvar);
    }
}

void iw_toggles_frame()
{
    if (!iw_console_ready())
        return;

    if (!g_ready)
        register_toggles();

    save_changes();
}

static const char* toggle_name(int index)
{
    const char* const dvar = g_toggles[index].dvar;

    if (!strncmp(dvar, UNLOCK_PREFIX, sizeof(UNLOCK_PREFIX) - 1))
        return dvar + sizeof(UNLOCK_PREFIX) - 1;

    if (!strncmp(dvar, UNLIMITED_PREFIX, sizeof(UNLIMITED_PREFIX) - 1))
        return dvar + sizeof(UNLIMITED_PREFIX) - 1;

    return dvar;
}

static void report(const bool* states)
{
    char text[512];
    int length = 0;

    text[0] = 0;

    for (int i = 0; i < g_count && length >= 0 && (size_t)length < sizeof(text); ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, "%s %s%s", toggle_name(i), states[i] ? "on" : "off", i + 1 < g_count ? ", " : "");

    log_info("unlock", "%s", text);
}

static void apply(const bool* states)
{
    for (int i = 0; i < g_count; ++i)
    {
        char command[80];

        snprintf(command, sizeof(command), "set %s %d\n", g_toggles[i].dvar, states[i] ? 1 : 0);
        iw_cbuf_add(command);
    }

    report(states);
}

static bool usable()
{
    if (g_ready)
        return true;

    log_error("unlock", "the game is still starting, try again in a moment");
    return false;
}

void iw_toggles_unlockall(const char* value)
{
    if (!usable())
        return;

    const bool on = !value[0] || parse_bool_or(value, true);
    bool states[TOGGLES_MAX];

    for (int i = 0; i < g_count; ++i)
        states[i] = on;

    apply(states);

    if (on)
        iw_cbuf_add(STATS_MAX_COMMAND);
}

void iw_toggles_unlock(const char* name, const char* value)
{
    if (!usable())
        return;

    bool states[TOGGLES_MAX];

    for (int i = 0; i < g_count; ++i)
        states[i] = iw_toggle_on(i);

    if (!name[0])
    {
        report(states);
        return;
    }

    for (int i = 0; i < g_count; ++i)
    {
        if (strcasecmp(name, toggle_name(i)))
            continue;

        states[i] = value[0] ? parse_bool_or(value, states[i]) : !states[i];
        apply(states);
        return;
    }

    log_info("unlock", "no toggle named %s, type unlock to list them", name);
}
