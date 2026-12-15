#include "TITLES/S1/includes.hpp"

using set_dvar_string_t = void (*)(const char* name, const char* value);
using add_text_t = void (*)(int32_t controller, const char* text);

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
static constexpr int OWNED_PER_DVAR = 20;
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
static constexpr size_t PATH_SIZE = 256;
static constexpr size_t VALUE_SIZE = 64;
static constexpr size_t OPEN_SIZE = 256;

static loot_t g_loot = {};
static constexpr int MODE_ZOMBIES = 5;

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
static uint8_t g_sealed[sizeof(loot_t) + SEAL_OVERHEAD] = {};

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static void set_dvar(const char* name, const char* value)
{
    if (iw_dvar_find(name))
    {
        ((set_dvar_string_t)(base() + s1_addr::console::Dvar_SetStringByName))(name, value);
        return;
    }

    char text[PATH_SIZE];

    if (snprintf(text, sizeof(text), "set %s \"%s\"\n", name, value) < (int)sizeof(text))
        ((add_text_t)(base() + s1_addr::console::Cbuf_AddText))(0, text);
}

static bool loot_path(char* out, size_t size)
{
    return s1_user_file(LOOT_FILE, out, size);
}

static uint32_t today()
{
    return codx_clock_now() / DAY_SECONDS;
}

static uint32_t drop_seconds()
{
    return DROP_SECONDS;
}

static void publish_counts()
{
    char value[VALUE_SIZE];

    snprintf(value, sizeof(value), "%d %d", g_loot.regular, g_loot.advanced);
    set_dvar(COUNTS_DVAR, value);
}

static void publish_owned()
{
    char name[VALUE_SIZE];
    char value[OPEN_SIZE];
    const int32_t count = g_loot.owned_count;

    for (int32_t first = 0, chunk = 0; first < count; first += OWNED_PER_DVAR, ++chunk)
    {
        size_t used = 0;
        value[0] = 0;

        for (int32_t i = first; i < count && i < first + OWNED_PER_DVAR; ++i)
            used += snprintf(value + used, sizeof(value) - used, "%s%x", used ? " " : "", g_loot.owned[i]);

        snprintf(name, sizeof(name), OWNED_DVAR, chunk);
        set_dvar(name, value);
    }

    const int32_t chunks = (count + OWNED_PER_DVAR - 1) / OWNED_PER_DVAR;

    for (int32_t chunk = chunks; chunk < g_owned_chunks; ++chunk)
    {
        snprintf(name, sizeof(name), OWNED_DVAR, chunk);
        set_dvar(name, "");
    }

    g_owned_chunks = chunks;
}

static void publish_timers(bool force)
{
    const uint32_t need = drop_seconds();
    const uint32_t next = g_loot.play_seconds < need ? need - g_loot.play_seconds : 0;
    const uint32_t day = today();
    char value[VALUE_SIZE];

    if (force || next != g_published_next)
    {
        g_published_next = next;
        snprintf(value, sizeof(value), "%u", next);
        set_dvar(NEXT_DVAR, value);
    }

    if (force || day != g_published_day)
    {
        g_published_day = day;
        snprintf(value, sizeof(value), "%u", day);
        set_dvar(DAY_DVAR, value);
        set_dvar(DAILY_DONE_DVAR, g_loot.daily_day == day ? "1" : "0");
        set_dvar(DAILY_KIND_DVAR, (g_loot.daily_total + (g_loot.daily_day == day ? 0 : 1)) % ADVANCED_EVERY == 0 ? "2" : "1");
    }
}

static void load()
{
    g_loaded = true;
    memset(&g_loot, 0, sizeof(g_loot));

    char path[PATH_SIZE];
    size_t sealed_size = 0;
    size_t size = 0;

    if (loot_path(path, sizeof(path)) && file_exists(path) && file_read(path, g_sealed, sizeof(g_sealed), &sealed_size) && sealed_size)
    {
        static loot_t loaded = {};

        if (seal_open(LOOT_LABEL, s1_user_id(), g_sealed, sealed_size, (uint8_t*)&loaded, sizeof(loaded), &size) && size == sizeof(loaded) && loaded.version == LOOT_VERSION)
            g_loot = loaded;
        else
            printf("[loot] %s is not a valid sealed file, supply drops start empty\n", path);
    }

    if (g_loot.owned_count < 0 || g_loot.owned_count > LOOT_OWNED_MAX)
        g_loot.owned_count = 0;

    printf("[loot] %d supply drops, %d advanced supply drops and %d items from drops, next drop after %u more seconds in matches\n", g_loot.regular, g_loot.advanced, g_loot.owned_count, drop_seconds() > g_loot.play_seconds ? drop_seconds() - g_loot.play_seconds : 0);

    publish_counts();
    publish_owned();
    publish_timers(true);
}

static void save()
{
    char path[PATH_SIZE];

    g_dirty = false;

    if (!loot_path(path, sizeof(path)))
        return;

    g_loot.version = LOOT_VERSION;

    const size_t sealed = seal_pack(LOOT_LABEL, s1_user_id(), &g_loot, sizeof(g_loot), g_sealed, sizeof(g_sealed));

    if (!sealed || !file_write_atomic(path, g_sealed, sealed))
        printf("[loot] could not save supply drops to %s\n", path);
}

static bool request(uintptr_t* handle, const char* name, char* value, size_t size)
{
    if (!*handle)
        *handle = iw_dvar_find(name);

    if (!*handle || !iw_dvar_text(*handle, IW_DVAR_CURRENT, value, size) || !value[0])
        return false;

    ((set_dvar_string_t)(base() + s1_addr::console::Dvar_SetStringByName))(name, "");
    return true;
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
    int items = 0;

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
        ++items;
        at = end;
    }

    printf("[loot] opened %s supply drop with %d items, %d supply drops and %d advanced left, %d items owned from drops\n", origin == ORIGIN_ADVANCED ? "an advanced" : "a", items, g_loot.regular, g_loot.advanced, g_loot.owned_count);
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
        printf("[loot] item %x redeemed for XP, %d items owned from drops\n", key, g_loot.owned_count);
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

    printf("[loot] daily challenge %d done, 1 %s earned, %d supply drops and %d advanced now\n", g_loot.daily_total, advanced ? "advanced supply drop" : "supply drop", g_loot.regular, g_loot.advanced);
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

    const uint32_t need = drop_seconds();

    if (g_loot.play_seconds >= need)
    {
        g_loot.play_seconds -= need;
        g_loot.regular = clamp_count(g_loot.regular + 1);
        printf("[loot] %u seconds played, 1 supply drop earned, %d now\n", need, g_loot.regular);
        save();
        publish_counts();
    }

    if (g_was_playing && !playing && g_dirty)
        save();

    g_was_playing = playing;
}

void s1_loot_frame()
{
    if (!iw_console_ready() || !s1_user_id())
        return;

    if (!g_loaded)
    {
        load();
        return;
    }

    track_play();
    publish_timers(false);

    char value[OPEN_SIZE];

    if (request(&g_open_dvar, OPEN_REQUEST, value, sizeof(value)))
        take_open(value);

    if (request(&g_redeem_dvar, REDEEM_REQUEST, value, sizeof(value)))
        take_redeem(value);

    if (request(&g_daily_dvar, DAILY_REQUEST, value, sizeof(value)) && atoi(value) > 0)
        take_daily(atoi(value));
}
