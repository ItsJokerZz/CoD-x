#include "TITLES/T7/includes.hpp"

EMBED_TEXT(t7_events_mp_txt, "source/data/T7/bgcache/events_mp.txt");
EMBED_TEXT(t7_events_zm_txt, "source/data/T7/bgcache/events_zm.txt");
EMBED_TEXT(t7_menus_mp_txt, "source/data/T7/bgcache/menus_mp.txt");
EMBED_TEXT(t7_menus_zm_txt, "source/data/T7/bgcache/menus_zm.txt");

static constexpr int32_t LIST_MAX = 64;
static constexpr size_t NAME_MAX_LENGTH = 48;
static constexpr int32_t MODE_ZOMBIES_ID = 0;
static constexpr int32_t MODE_MULTIPLAYER_ID = 1;
static constexpr int32_t SLOT_MULTIPLAYER = 0;
static constexpr int32_t SLOT_ZOMBIES = 1;
static constexpr int32_t SLOT_COUNT = 2;
static constexpr int32_t EVENT_LEAD[SLOT_COUNT] = { 2, 1 };
static constexpr char OPEN_MENU_EVENT[] = "open_ingame_menu";

struct list_t
{
    char names[LIST_MAX][NAME_MAX_LENGTH];
    int32_t count;
};

static list_t g_events[SLOT_COUNT];
static list_t g_menus[SLOT_COUNT];
static bool g_parsed = false;
static int32_t g_slot = -1;
static int32_t g_event_lead = 0;

static void parse(const char* text, list_t* list)
{
    list->count = 0;

    while (*text && list->count < LIST_MAX)
    {
        size_t length = 0;

        while (text[length] && text[length] != '\n')
            ++length;

        if (length)
        {
            const size_t copied = length < NAME_MAX_LENGTH - 1 ? length : NAME_MAX_LENGTH - 1;

            memcpy(list->names[list->count], text, copied);
            list->names[list->count][copied] = 0;
            ++list->count;
        }

        text += length;

        if (*text == '\n')
            ++text;
    }
}

static int32_t position(const list_t& list, const char* name)
{
    for (int32_t i = 0; i < list.count; ++i)
    {
        if (str_equals_nocase(list.names[i], name))
            return i + 1;
    }

    return -1;
}

void t7_bgcache_begin(int32_t mode)
{
    if (!g_parsed)
    {
        parse(t7_events_mp_txt, &g_events[SLOT_MULTIPLAYER]);
        parse(t7_events_zm_txt, &g_events[SLOT_ZOMBIES]);
        parse(t7_menus_mp_txt, &g_menus[SLOT_MULTIPLAYER]);
        parse(t7_menus_zm_txt, &g_menus[SLOT_ZOMBIES]);
        g_parsed = true;
    }

    g_slot = mode == MODE_MULTIPLAYER_ID ? SLOT_MULTIPLAYER : mode == MODE_ZOMBIES_ID ? SLOT_ZOMBIES : -1;
    g_event_lead = g_slot >= 0 ? EVENT_LEAD[g_slot] : 0;
}

void t7_bgcache_learn_open_event(int32_t index)
{
    if (g_slot < 0)
        return;

    const int32_t open = position(g_events[g_slot], OPEN_MENU_EVENT);

    if (open < 0 || index - open == g_event_lead)
        return;

    g_event_lead = index - open;
}

const char* t7_bgcache_event(int32_t index)
{
    if (g_slot < 0)
        return nullptr;

    const int32_t at = index - g_event_lead;

    return at >= 1 && at <= g_events[g_slot].count ? g_events[g_slot].names[at - 1] : nullptr;
}

const char* t7_bgcache_menu(int32_t index)
{
    return g_slot >= 0 && index >= 1 && index <= g_menus[g_slot].count ? g_menus[g_slot].names[index - 1] : nullptr;
}

int32_t t7_bgcache_menu_index(const char* name)
{
    return g_slot >= 0 && name && *name ? position(g_menus[g_slot], name) : -1;
}
