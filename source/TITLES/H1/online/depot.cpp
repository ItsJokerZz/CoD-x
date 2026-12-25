#include "TITLES/H1/includes.hpp"

static constexpr int OWNED_MAX = 2048;

struct depot_t
{
    uint32_t version;
    int32_t  credits;
    int32_t  parts;
    uint32_t play_seconds;
    int32_t  owned_count;
    uint32_t owned[OWNED_MAX];
};

static constexpr uint32_t DEPOT_VERSION = 1;
static constexpr char DEPOT_FILE[] = "loot";
static constexpr char DEPOT_LABEL[] = "depot";
static constexpr char CREDITS_DVAR[] = "codx_depot_credits";
static constexpr char PARTS_DVAR[] = "codx_depot_parts";
static constexpr char REVISION_DVAR[] = "codx_depot_rev";
static constexpr char NEXT_DVAR[] = "codx_depot_next";
static constexpr char OWNED_DVAR[] = "codx_depot_owned_%d";
static constexpr char REQUEST_DVAR[] = "codx_depot_request";
static constexpr char MAP_DVAR[] = "mapname";
static constexpr char VIRTUAL_LOBBY_PREFIX[] = "mp_vlobby";
static constexpr int32_t WELCOME_CREDITS = 50;
static constexpr int32_t CURRENCY_MAX = 999999;
static constexpr uint32_t CREDIT_SECONDS = 270;
static constexpr uint32_t MAX_STEP = 5;
static constexpr size_t VALUE_SIZE = 64;
static constexpr size_t TEXT_SIZE = 1024;

static depot_t g_depot = {};
static bool g_loaded = false;
static bool g_dirty = false;
static bool g_was_playing = false;
static uint32_t g_last_tick = 0;
static uint32_t g_revision = 0;
static uint32_t g_published_next = 0xFFFFFFFF;
static int32_t g_owned_chunks = 0;
static uintptr_t g_request_dvar = 0;

static int32_t clamp_currency(int64_t value)
{
    return value < 0 ? 0 : value > CURRENCY_MAX ? CURRENCY_MAX : (int32_t)value;
}

static void publish()
{
    char value[VALUE_SIZE];

    snprintf(value, sizeof(value), "%d", g_depot.credits);
    iw_request_publish(CREDITS_DVAR, value);
    snprintf(value, sizeof(value), "%d", g_depot.parts);
    iw_request_publish(PARTS_DVAR, value);
    iw_request_publish_owned(OWNED_DVAR, g_depot.owned, g_depot.owned_count, &g_owned_chunks);
    snprintf(value, sizeof(value), "%u", ++g_revision);
    iw_request_publish(REVISION_DVAR, value);
}

static void publish_next()
{
    const uint32_t next = g_depot.play_seconds < CREDIT_SECONDS ? CREDIT_SECONDS - g_depot.play_seconds : 0;

    if (next == g_published_next)
        return;

    g_published_next = next;

    char value[VALUE_SIZE];
    snprintf(value, sizeof(value), "%u %u", next, CREDIT_SECONDS);
    iw_request_publish(NEXT_DVAR, value);
}

static void save()
{
    g_dirty = false;
    g_depot.version = DEPOT_VERSION;
    iw_sealed_save("depot", DEPOT_FILE, DEPOT_LABEL, &g_depot, sizeof(g_depot));
}

static void load()
{
    g_loaded = true;
    memset(&g_depot, 0, sizeof(g_depot));

    const bool found = iw_sealed_load("depot", DEPOT_FILE, DEPOT_LABEL, DEPOT_VERSION, &g_depot, sizeof(g_depot));

    if (g_depot.owned_count < 0 || g_depot.owned_count > OWNED_MAX)
        g_depot.owned_count = 0;

    if (!found)
    {
        g_depot.credits = WELCOME_CREDITS;
        save();
    }

    publish();
    publish_next();
}

static bool owned(uint32_t guid)
{
    for (int32_t i = 0; i < g_depot.owned_count; ++i)
        if (g_depot.owned[i] == guid)
            return true;

    return false;
}

static void own(uint32_t guid)
{
    if (!guid || owned(guid) || g_depot.owned_count >= OWNED_MAX)
        return;

    g_depot.owned[g_depot.owned_count++] = guid;
}

static void take_request(char* text)
{
    char* at = text;

    while (*at)
    {
        while (*at == ' ')
            ++at;

        if (!*at)
            break;

        const char kind = *at++;
        char* end = at;

        if (kind == 'o')
        {
            const unsigned long guid = strtoul(at, &end, 16);
            own((uint32_t)guid);
        }
        else
        {
            const long long amount = strtoll(at, &end, 10);

            if (kind == 'c')
                g_depot.credits = clamp_currency((int64_t)g_depot.credits + amount);
            else if (kind == 'p')
                g_depot.parts = clamp_currency((int64_t)g_depot.parts + amount);
            else if (kind == 'C')
                g_depot.credits = clamp_currency(amount);
            else if (kind == 'P')
                g_depot.parts = clamp_currency(amount);
        }

        if (end == at)
        {
            while (*at && *at != ' ')
                ++at;
        }
        else
            at = end;
    }

    log_info("depot", "%d depot credits, %d parts, %d items", g_depot.credits, g_depot.parts, g_depot.owned_count);
    save();
    publish();
}

static bool playing()
{
    if (!h1_in_match())
        return false;

    char map[64];
    map[0] = 0;
    iw_dvar_text(iw_dvar_find(MAP_DVAR), IW_DVAR_CURRENT, map, sizeof(map));

    return map[0] && strncmp(map, VIRTUAL_LOBBY_PREFIX, sizeof(VIRTUAL_LOBBY_PREFIX) - 1) != 0;
}

static void track_play()
{
    const bool now_playing = playing();
    const uint32_t now = codx_clock_now();

    if (now_playing && g_was_playing && now > g_last_tick)
    {
        const uint32_t step = now - g_last_tick;

        if (step <= MAX_STEP)
        {
            g_depot.play_seconds += step;
            g_dirty = true;
        }
    }

    g_last_tick = now;

    if (g_depot.play_seconds >= CREDIT_SECONDS)
    {
        const uint32_t earned = g_depot.play_seconds / CREDIT_SECONDS;

        g_depot.play_seconds %= CREDIT_SECONDS;
        g_depot.credits = clamp_currency((int64_t)g_depot.credits + earned);
        save();
        publish();
    }

    if (g_was_playing && !now_playing && g_dirty)
        save();

    g_was_playing = now_playing;
}

void h1_depot_frame()
{
    if (!iw_console_ready() || !iw_user_id())
        return;

    if (!g_loaded)
    {
        load();
        return;
    }

    track_play();
    publish_next();

    if (!iw_dvar_find(REQUEST_DVAR))
    {
        iw_request_publish(REQUEST_DVAR, "");
        return;
    }

    char text[TEXT_SIZE];

    if (iw_request_take(&g_request_dvar, REQUEST_DVAR, text, sizeof(text)))
        take_request(text);
}
