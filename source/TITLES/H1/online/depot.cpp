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
static constexpr int OWNED_PER_DVAR = 20;
static constexpr int32_t WELCOME_CREDITS = 50;
static constexpr int32_t CURRENCY_MAX = 999999;
static constexpr uint32_t CREDIT_SECONDS = 270;
static constexpr uint32_t MAX_STEP = 5;
static constexpr size_t PATH_SIZE = 256;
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
static uint8_t g_sealed[sizeof(depot_t) + SEAL_OVERHEAD] = {};

static void set_dvar(const char* name, const char* value)
{
    if (iw_dvar_find(name))
    {
        h1_dvar_set_string(name, value);
        return;
    }

    char text[TEXT_SIZE];

    if (snprintf(text, sizeof(text), "set %s \"%s\"\n", name, value) < (int)sizeof(text))
        iw_cbuf_add(text);
}

static bool depot_path(char* out, size_t size)
{
    return h1_user_file(DEPOT_FILE, out, size);
}

static int32_t clamp_currency(int64_t value)
{
    return value < 0 ? 0 : value > CURRENCY_MAX ? CURRENCY_MAX : (int32_t)value;
}

static void publish_owned()
{
    char name[VALUE_SIZE];
    char value[TEXT_SIZE];
    const int32_t count = g_depot.owned_count;

    for (int32_t first = 0, chunk = 0; first < count; first += OWNED_PER_DVAR, ++chunk)
    {
        size_t used = 0;
        value[0] = 0;

        for (int32_t i = first; i < count && i < first + OWNED_PER_DVAR; ++i)
            used += snprintf(value + used, sizeof(value) - used, "%s%x", used ? " " : "", g_depot.owned[i]);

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

static void publish()
{
    char value[VALUE_SIZE];

    snprintf(value, sizeof(value), "%d", g_depot.credits);
    set_dvar(CREDITS_DVAR, value);
    snprintf(value, sizeof(value), "%d", g_depot.parts);
    set_dvar(PARTS_DVAR, value);
    publish_owned();
    snprintf(value, sizeof(value), "%u", ++g_revision);
    set_dvar(REVISION_DVAR, value);
}

static void publish_next()
{
    const uint32_t next = g_depot.play_seconds < CREDIT_SECONDS ? CREDIT_SECONDS - g_depot.play_seconds : 0;

    if (next == g_published_next)
        return;

    g_published_next = next;

    char value[VALUE_SIZE];
    snprintf(value, sizeof(value), "%u %u", next, CREDIT_SECONDS);
    set_dvar(NEXT_DVAR, value);
}

static void save()
{
    char path[PATH_SIZE];

    g_dirty = false;

    if (!depot_path(path, sizeof(path)))
        return;

    g_depot.version = DEPOT_VERSION;

    const size_t sealed = seal_pack(DEPOT_LABEL, h1_user_id(), &g_depot, sizeof(g_depot), g_sealed, sizeof(g_sealed));

    if (!sealed || !file_write_atomic(path, g_sealed, sealed))
        printf("[depot] could not save the depot to %s\n", path);
}

static void load()
{
    g_loaded = true;
    memset(&g_depot, 0, sizeof(g_depot));

    char path[PATH_SIZE];
    size_t sealed_size = 0;
    size_t size = 0;
    bool found = false;

    if (depot_path(path, sizeof(path)) && file_exists(path) && file_read(path, g_sealed, sizeof(g_sealed), &sealed_size) && sealed_size)
    {
        static depot_t loaded = {};

        if (seal_open(DEPOT_LABEL, h1_user_id(), g_sealed, sealed_size, (uint8_t*)&loaded, sizeof(loaded), &size) && size == sizeof(loaded) && loaded.version == DEPOT_VERSION)
        {
            g_depot = loaded;
            found = true;
        }
        else
            printf("[depot] %s is not a valid sealed file, the depot starts over\n", path);
    }

    if (g_depot.owned_count < 0 || g_depot.owned_count > OWNED_MAX)
        g_depot.owned_count = 0;

    if (!found)
    {
        g_depot.credits = WELCOME_CREDITS;
        save();
    }

    printf("[depot] %d depot credits, %d parts, %d items owned\n", g_depot.credits, g_depot.parts, g_depot.owned_count);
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
    int items = 0;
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
            ++items;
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

    printf("[depot] %d depot credits, %d parts, %d items owned%s\n", g_depot.credits, g_depot.parts, g_depot.owned_count, items ? " after new items" : "");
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
    {
        save();
        printf("[depot] match over, %d depot credits\n", g_depot.credits);
    }

    g_was_playing = now_playing;
}

void h1_depot_frame()
{
    if (!iw_console_ready() || !h1_user_id())
        return;

    if (!g_loaded)
    {
        load();
        return;
    }

    track_play();
    publish_next();

    if (!g_request_dvar)
    {
        g_request_dvar = iw_dvar_find(REQUEST_DVAR);

        if (!g_request_dvar)
        {
            set_dvar(REQUEST_DVAR, "");
            return;
        }
    }

    char text[TEXT_SIZE];

    if (!iw_dvar_text(g_request_dvar, IW_DVAR_CURRENT, text, sizeof(text)) || !text[0])
        return;

    h1_dvar_set_string(REQUEST_DVAR, "");
    take_request(text);
}
