#include "TITLES/H1/includes.hpp"

static constexpr float DIGIT_HEIGHT = 34.0f;
static constexpr float BASELINE = 42.0f;
static constexpr char LATENCY_DVAR[] = "cg_infobar_ping";
static constexpr char LOBBY_DVAR[] = "virtualLobbyActive";
static constexpr int CONNECTION_ACTIVE = 11;
static constexpr int32_t KEYCATCH_UI = 0x10;
static constexpr size_t CLIENT_SNAP_VALID = 19092;
static constexpr size_t CLIENT_SNAP_PING = 19128;
static constexpr int32_t PING_UNKNOWN = 999;
static constexpr float BAR_LEFT = 338.0f;
static constexpr float BAR_TOP = 18.0f;
static constexpr float BAR_HEIGHT = 24.0f;
static constexpr float BAR_PAD = 7.5f;
static constexpr float BAR_GLYPH = 19.5f;
static constexpr float BAR_BASELINE = 20.5f;
static const float BAR_BACK[4] = { 0.0f, 0.0f, 0.0f, 0.5f };
static const float BAR_LABEL[4] = { 0.8f, 0.8f, 0.8f, 1.0f };
static const float BAR_VALUE[4] = { 0.6f, 0.6f, 0.6f, 1.0f };

static uintptr_t g_latency_dvar = 0;
static uintptr_t g_lobby_dvar = 0;

static const char* text_or(const char* key, const char* fallback)
{
    const localize_entry_t* const entry = localize_find(key);

    return entry && entry->value ? entry->value : fallback;
}

static bool dvar_on(uintptr_t* cache, const char* name)
{
    if (!*cache)
        *cache = iw_dvar_find(name);

    char value[8];

    return *cache && iw_dvar_text(*cache, IW_DVAR_CURRENT, value, sizeof(value)) && atoi(value) != 0;
}

static bool own_ping(int* out)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (*(const int32_t*)(base + h1_addr::net::clientConnectionState) < CONNECTION_ACTIVE)
        return false;

    if (*(const int32_t*)(base + h1_addr::net::clientKeyCatchers) & KEYCATCH_UI)
        return false;

    if (dvar_on(&g_lobby_dvar, LOBBY_DVAR))
        return false;

    const uintptr_t client = *(const uintptr_t*)(base + h1_addr::net::clientActives);

    if (!client || !readable(client + CLIENT_SNAP_VALID, CLIENT_SNAP_PING - CLIENT_SNAP_VALID + sizeof(int32_t)))
        return false;

    if (!*(const int32_t*)(client + CLIENT_SNAP_VALID))
        return false;

    *out = *(const int32_t*)(client + CLIENT_SNAP_PING);
    return *out >= 0 && *out < PING_UNKNOWN;
}

static void draw_latency()
{
    if (!dvar_on(&g_latency_dvar, LATENCY_DVAR))
        return;

    int ping = 0;

    if (!own_ping(&ping))
        return;

    const char* const label = text_or("MPHUD_LATENCY", "Latency: ");
    char value[24];
    snprintf(value, sizeof(value), "%d%s", ping, text_or("MPHUD_LATENCY_MS", " ms"));

    const float label_width = iw_draw_text_width(label, BAR_GLYPH);
    const float width = BAR_PAD * 2.0f + label_width + iw_draw_text_width(value, BAR_GLYPH);

    iw_draw_rect(BAR_LEFT, BAR_TOP, width, BAR_HEIGHT, BAR_BACK);
    iw_draw_text(label, BAR_LEFT + BAR_PAD, BAR_TOP + BAR_BASELINE, BAR_GLYPH, BAR_LABEL);
    iw_draw_text(value, BAR_LEFT + BAR_PAD + label_width, BAR_TOP + BAR_BASELINE, BAR_GLYPH, BAR_VALUE);
}

void h1_fps_draw()
{
    draw_latency();

    char text[16];

    if (!iw_fps_text(text, sizeof(text)))
        return;

    const float width = iw_draw_text_width(text, DIGIT_HEIGHT);

    iw_draw_text(text, IW_SCREEN_WIDTH - IW_FPS_EDGE - width, BASELINE, DIGIT_HEIGHT, IW_FPS_COLOR);
}
