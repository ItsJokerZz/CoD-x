#include "TITLES/S1/includes.hpp"

static constexpr int MODE_ZOMBIES = 5;
static constexpr int LOOT_OWNED_MAX = 2048;

struct loot_t
{
    uint32_t version;
    int32_t  regular;
    int32_t  advanced;
    uint32_t play_seconds;
    uint32_t daily_day;
    int32_t  daily_total;
    int32_t  owned_count;
    uint32_t owned[LOOT_OWNED_MAX];
};

static constexpr uint32_t LOOT_VERSION = 1;
static constexpr char LOOT_FILE[] = "loot";
static constexpr char LOOT_LABEL[] = "supply_drops";
static constexpr char COUNTS_DVAR[] = "codx_loot_counts";
static constexpr char NEXT_DVAR[] = "codx_loot_next";
static constexpr char DAY_DVAR[] = "codx_loot_day";
static constexpr char DAILY_DONE_DVAR[] = "codx_loot_daily_done";
static constexpr char DAILY_KIND_DVAR[] = "codx_loot_daily_kind";
static constexpr char OWNED_DVAR[] = "codx_loot_owned_%d";
static constexpr char OPEN_REQUEST[] = "codx_loot_open";
static constexpr char DAILY_REQUEST[] = "codx_loot_daily";
static constexpr char REDEEM_REQUEST[] = "codx_loot_redeem";
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr char LOBBY_DVAR[] = "virtualLobbyActive";
static constexpr uint32_t DROP_SECONDS = 1800;
static constexpr uint32_t DAY_SECONDS = 86400;
static constexpr uint32_t MAX_STEP = 5;
static constexpr int32_t COUNT_MAX = 99;
static constexpr int32_t ORIGIN_ADVANCED = 4;
static constexpr int32_t ADVANCED_EVERY = 7;
static constexpr int REWARD_ADVANCED = 2;
static constexpr uint32_t LOOT_FLAG = 0x40000000;
static constexpr size_t VALUE_SIZE = 64;
static constexpr size_t OPEN_SIZE = 256;

static loot_t g_loot = {};
static bool g_loaded = false;
static bool g_dirty = false;
static bool g_was_playing = false;
static uint32_t g_last_tick = 0;
static uint32_t g_published_next = 0xFFFFFFFF;
static uint32_t g_published_day = 0xFFFFFFFF;
static uintptr_t g_open_dvar = 0;
static uintptr_t g_daily_dvar = 0;
static uintptr_t g_redeem_dvar = 0;
static int32_t g_owned_chunks = 0;

static uint32_t today()
{
    return codx_clock_now() / DAY_SECONDS;
}

static void publish_counts()
{
    char value[VALUE_SIZE];

    snprintf(value, sizeof(value), "%d %d", g_loot.regular, g_loot.advanced);
    iw_request_publish(COUNTS_DVAR, value);
}

static void publish_owned()
{
    iw_request_publish_owned(OWNED_DVAR, g_loot.owned, g_loot.owned_count, &g_owned_chunks);
}

static void publish_timers(bool force)
{
    const uint32_t next = g_loot.play_seconds < DROP_SECONDS ? DROP_SECONDS - g_loot.play_seconds : 0;
    const uint32_t day = today();
    char value[VALUE_SIZE];

    if (force || next != g_published_next)
    {
        g_published_next = next;
        snprintf(value, sizeof(value), "%u", next);
        iw_request_publish(NEXT_DVAR, value);
    }

    if (force || day != g_published_day)
    {
        g_published_day = day;
        snprintf(value, sizeof(value), "%u", day);
        iw_request_publish(DAY_DVAR, value);
        iw_request_publish(DAILY_DONE_DVAR, g_loot.daily_day == day ? "1" : "0");
        iw_request_publish(DAILY_KIND_DVAR, (g_loot.daily_total + (g_loot.daily_day == day ? 0 : 1)) % ADVANCED_EVERY == 0 ? "2" : "1");
    }
}

static void load()
{
    g_loaded = true;
    memset(&g_loot, 0, sizeof(g_loot));
    iw_sealed_load("loot", LOOT_FILE, LOOT_LABEL, LOOT_VERSION, &g_loot, sizeof(g_loot));

    if (g_loot.owned_count < 0 || g_loot.owned_count > LOOT_OWNED_MAX)
        g_loot.owned_count = 0;

    publish_counts();
    publish_owned();
    publish_timers(true);
}

static void save()
{
    g_dirty = false;
    g_loot.version = LOOT_VERSION;
    iw_sealed_save("loot", LOOT_FILE, LOOT_LABEL, &g_loot, sizeof(g_loot));
}

static int32_t clamp_count(int32_t value)
{
    return value < 0 ? 0 : value > COUNT_MAX ? COUNT_MAX : value;
}

bool s1_loot_owned(uint32_t guid)
{
    const uint32_t key = guid & ~LOOT_FLAG;
    const int32_t count = g_loot.owned_count;

    for (int32_t i = 0; i < count; ++i)
        if (g_loot.owned[i] == key)
            return true;

    return false;
}

static void own(uint32_t guid)
{
    if (!guid || s1_loot_owned(guid) || g_loot.owned_count >= LOOT_OWNED_MAX)
        return;

    g_loot.owned[g_loot.owned_count] = guid & ~LOOT_FLAG;
    __sync_synchronize();
    ++g_loot.owned_count;
}

static void take_open(char* value)
{
    char* at = value;
    const long origin = strtol(at, &at, 10);
    const long keep = strtol(at, &at, 10);

    if (!keep && origin == ORIGIN_ADVANCED)
        g_loot.advanced = clamp_count(g_loot.advanced - 1);
    else if (!keep)
        g_loot.regular = clamp_count(g_loot.regular - 1);

    while (*at)
    {
        char* end = nullptr;
        const unsigned long guid = strtoul(at, &end, 16);

        if (end == at)
            break;

        own((uint32_t)guid);
        at = end;
    }

    log_info("loot", "%s supply drop opened (%d supply drops, %d advanced left)", origin == ORIGIN_ADVANCED ? "Advanced" : "Regular", g_loot.regular, g_loot.advanced);
    save();
    publish_counts();
    publish_owned();
}

static void take_redeem(const char* value)
{
    const uint32_t key = (uint32_t)strtoul(value, nullptr, 16) & ~LOOT_FLAG;
    const int32_t count = g_loot.owned_count;

    for (int32_t i = 0; i < count; ++i)
    {
        if (g_loot.owned[i] != key)
            continue;

        g_loot.owned[i] = g_loot.owned[count - 1];
        __sync_synchronize();
        g_loot.owned_count = count - 1;
        log_info("loot", "Item %x redeemed for XP", key);
        save();
        publish_owned();
        return;
    }
}

static void take_daily(int reward)
{
    const uint32_t day = today();

    if (g_loot.daily_day == day)
        return;

    g_loot.daily_day = day;
    ++g_loot.daily_total;

    const bool advanced = reward == REWARD_ADVANCED || g_loot.daily_total % ADVANCED_EVERY == 0;

    if (advanced)
        g_loot.advanced = clamp_count(g_loot.advanced + 1);
    else
        g_loot.regular = clamp_count(g_loot.regular + 1);

    log_info("loot", "Daily challenge done, %s earned", advanced ? "advanced supply drop" : "supply drop");
    save();
    publish_counts();
    publish_owned();
    publish_timers(true);
}

static void track_play()
{
    const bool playing = iw_dvar_on(IN_GAME_DVAR, false) && !iw_dvar_on(LOBBY_DVAR, false) && s1_mode_current() != MODE_ZOMBIES;
    const uint32_t now = codx_clock_now();

    if (playing && g_was_playing && now > g_last_tick)
    {
        const uint32_t step = now - g_last_tick;

        if (step <= MAX_STEP)
        {
            g_loot.play_seconds += step;
            g_dirty = true;
        }
    }

    if (g_was_playing != playing || now != g_last_tick)
        g_last_tick = now;

    if (g_loot.play_seconds >= DROP_SECONDS)
    {
        g_loot.play_seconds -= DROP_SECONDS;
        g_loot.regular = clamp_count(g_loot.regular + 1);
        log_info("loot", "Supply drop earned (%d supply drops, %d advanced)", g_loot.regular, g_loot.advanced);
        save();
        publish_counts();
    }

    if (g_was_playing && !playing && g_dirty)
        save();

    g_was_playing = playing;
}

void s1_loot_frame()
{
    if (!iw_console_ready() || !iw_user_id())
        return;

    if (!g_loaded)
    {
        load();
        return;
    }

    track_play();
    publish_timers(false);

    char value[OPEN_SIZE];

    if (iw_request_take(&g_open_dvar, OPEN_REQUEST, value, sizeof(value)))
        take_open(value);

    if (iw_request_take(&g_redeem_dvar, REDEEM_REQUEST, value, sizeof(value)))
        take_redeem(value);

    if (iw_request_take(&g_daily_dvar, DAILY_REQUEST, value, sizeof(value)) && atoi(value) > 0)
        take_daily(atoi(value));
}
