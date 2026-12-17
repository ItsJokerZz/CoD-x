#include "TITLES/H1/includes.hpp"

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
static constexpr char LOG_REQUEST[] = "codx_stats_log";
static constexpr char FRESH_REQUEST[] = "codx_stats_fresh_start";
static constexpr size_t PATH_SIZE = 256;
static constexpr size_t VALUE_SIZE = 64;
static constexpr size_t LOG_SIZE = 256;

static earned_t g_earned = {};
static bool g_loaded = false;
static bool g_published = false;
static uintptr_t g_earn_dvar = 0;
static uintptr_t g_reset_dvar = 0;
static uintptr_t g_log_dvar = 0;
static uintptr_t g_fresh_dvar = 0;
static uint8_t g_sealed[sizeof(earned_t) + SEAL_OVERHEAD] = {};

static void set_dvar(const char* name, const char* value)
{
    if (iw_dvar_find(name))
    {
        h1_dvar_set_string(name, value);
        return;
    }

    char text[PATH_SIZE];

    if (snprintf(text, sizeof(text), "set %s \"%s\"\n", name, value) < (int)sizeof(text))
        iw_cbuf_add(text);
}

static bool earned_path(char* out, size_t size)
{
    return h1_user_file(EARNED_FILE, out, size);
}

static void publish()
{
    char values[VALUE_SIZE];

    snprintf(values, sizeof(values), "%d %d %d", g_earned.prestige, g_earned.xp, g_earned.xp_set);
    set_dvar(EARNED_NOW, g_earned.marked ? "1" : "0");
    set_dvar(EARNED_VALUES, g_earned.marked ? values : "");
}

static void load()
{
    g_loaded = true;
    memset(&g_earned, 0, sizeof(g_earned));

    char path[PATH_SIZE];
    size_t sealed_size = 0;
    size_t size = 0;
    earned_t loaded = {};

    if (!earned_path(path, sizeof(path)) || !file_exists(path) || !file_read(path, g_sealed, sizeof(g_sealed), &sealed_size) || !sealed_size)
        return;

    if (!seal_open(EARNED_LABEL, h1_user_id(), g_sealed, sealed_size, (uint8_t*)&loaded, sizeof(loaded), &size) || size != sizeof(loaded) || loaded.version != EARNED_VERSION)
    {
        printf("[stats] %s is not a valid sealed file, the earned stats are not restored from it\n", path);
        return;
    }

    g_earned = loaded;
    printf("[stats] earned prestige %d and %d XP are kept in %s\n", g_earned.prestige, g_earned.xp, path);
}

static void save()
{
    char path[PATH_SIZE];

    if (!earned_path(path, sizeof(path)))
        return;

    if (!g_earned.marked)
    {
        if (file_exists(path))
            file_remove(path);
        return;
    }

    g_earned.version = EARNED_VERSION;

    const size_t sealed = seal_pack(EARNED_LABEL, h1_user_id(), &g_earned, sizeof(g_earned), g_sealed, sizeof(g_sealed));

    if (!sealed || !file_write_atomic(path, g_sealed, sealed))
        printf("[stats] could not save the earned stats to %s\n", path);
}

static bool request(uintptr_t* handle, const char* name, char* value, size_t size)
{
    if (!*handle)
        *handle = iw_dvar_find(name);

    if (!*handle || !iw_dvar_text(*handle, IW_DVAR_CURRENT, value, size) || !value[0])
        return false;

    set_dvar(name, "");
    return true;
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
    h1_storage_save_now();
}

static void take_reset()
{
    if (g_earned.marked)
        printf("[stats] stats reset to the earned prestige %d and %d XP plus what was gained since\n", g_earned.prestige, g_earned.xp);

    memset(&g_earned, 0, sizeof(g_earned));
    save();
    publish();
}

static void take_fresh_start()
{
    memset(&g_earned, 0, sizeof(g_earned));
    save();

    h1_storage_fresh_start();
    h1_clanname_set(0, "");
}

void h1_stats_frame()
{
    if (!iw_console_ready() || !h1_user_id())
        return;

    if (!g_loaded)
        load();

    if (!g_published)
    {
        g_published = true;
        publish();
        return;
    }

    char value[VALUE_SIZE];

    if (request(&g_earn_dvar, EARN_REQUEST, value, sizeof(value)))
        take_earn(value);

    if (request(&g_reset_dvar, RESET_REQUEST, value, sizeof(value)) && atoi(value) == 1)
        take_reset();

    if (request(&g_fresh_dvar, FRESH_REQUEST, value, sizeof(value)) && atoi(value) == 1)
    {
        take_fresh_start();
        return;
    }

    char line[LOG_SIZE];

    if (request(&g_log_dvar, LOG_REQUEST, line, sizeof(line)))
        printf("[stats] %s\n", line);
}
