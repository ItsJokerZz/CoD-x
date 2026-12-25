#include "TITLES/T7/includes.hpp"

EMBED_TEXT(t7_localize_shared_browser_ini, "source/data/SHARED/localize/browser.ini");
EMBED_TEXT(t7_localize_shared_menus_ini, "source/data/SHARED/localize/menus.ini");
EMBED_TEXT(t7_localize_arabic_ini, "source/data/T7/localize/arabic.ini");
EMBED_TEXT(t7_localize_browser_ini, "source/data/T7/localize/browser.ini");
EMBED_TEXT(t7_localize_controls_ini, "source/data/T7/localize/controls.ini");
EMBED_TEXT(t7_localize_download_ini, "source/data/T7/localize/download.ini");
EMBED_TEXT(t7_localize_emblems_ini, "source/data/T7/localize/emblems.ini");
EMBED_TEXT(t7_localize_graphics_ini, "source/data/T7/localize/graphics.ini");
EMBED_TEXT(t7_localize_lobby_ini, "source/data/T7/localize/lobby.ini");
EMBED_TEXT(t7_localize_maps_ini, "source/data/T7/localize/maps.ini");
EMBED_TEXT(t7_localize_mods_ini, "source/data/T7/localize/mods.ini");
EMBED_TEXT(t7_localize_social_ini, "source/data/T7/localize/social.ini");
EMBED_TEXT(t7_localize_stats_ini, "source/data/T7/localize/stats.ini");
EMBED_TEXT(t7_localize_workshop_ini, "source/data/T7/localize/workshop.ini");
EMBED_TEXT(t7_localize_zombies_ini, "source/data/T7/localize/zombies.ini");

struct language_t
{
    const char* name;
    const char* section;
};

static constexpr char LANGUAGE_DVAR[] = "loc_language";
static constexpr char FALLBACK_SECTION[] = "english";
static constexpr int FRAMES_BETWEEN_CHECKS = 60;

static const language_t g_languages[] = {
    { "english", "english" },
    { "french", "french" },
    { "frenchcanadian", "french" },
    { "german", "german" },
    { "austrian", "german" },
    { "italian", "italian" },
    { "spanish", "spanish" },
    { "british", "english" },
    { "russian", "russian" },
    { "polish", "polish" },
    { "korean", "korean" },
    { "japanese", "japanese" },
    { "czech", "czech" },
    { "fulljapanese", "japanese" },
    { "portuguese", "portuguese" },
    { "mexicanspanish", "mexicanspanish" },
    { "arabic", "arabic" },
    { "traditionalchinese", "traditionalchinese" },
    { "simplifiedchinese", "simplifiedchinese" },
    { "englishgerman", "english" },
    { "englishjapanese", "english" },
    { "hebrew", "english" },
    { "englisharabic", "english" }
};

static constexpr int LANGUAGE_COUNT = (int)(sizeof(g_languages) / sizeof(g_languages[0]));

static const char* const g_forced[] = { "PLATFORM_MUTING_OPTION_TITLE", "MENU_VOICE", "MENU_OPTIONS_NETWORK_CUSTOMER_SERVICE_LINK" };

static int g_shown = -1;
static int g_frames = 0;
static bool g_ready = false;

static int language_from_text(const char* text)
{
    if (text[0] >= '0' && text[0] <= '9')
        return atoi(text);

    for (int i = 0; i < LANGUAGE_COUNT; ++i)
        if (!strcasecmp(text, g_languages[i].name))
            return i;

    return -1;
}

bool t7_localize_install()
{
    static const char* const files[] = { t7_localize_shared_browser_ini, t7_localize_shared_menus_ini, t7_localize_arabic_ini, t7_localize_browser_ini, t7_localize_controls_ini, t7_localize_download_ini, t7_localize_emblems_ini, t7_localize_graphics_ini, t7_localize_lobby_ini, t7_localize_maps_ini, t7_localize_mods_ini, t7_localize_social_ini, t7_localize_stats_ini, t7_localize_workshop_ini, t7_localize_zombies_ini };

    g_ready = true;

    for (const char* const file : files)
        g_ready = localize_load(file, FALLBACK_SECTION) && g_ready;

    if (!g_ready)
        log_error("localize", "could not load CoD-x's text, its menus show key names");

    return g_ready;
}

void t7_localize_frame()
{
    if (!g_ready || ++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    const char* const text = t7_dvar_checked(t7_dvar_find(LANGUAGE_DVAR));

    if (!text)
        return;

    int language = language_from_text(text);

    if (language < 0 || language >= LANGUAGE_COUNT)
        language = 0;

    if (language == g_shown)
        return;

    g_shown = language;
    localize_select(g_languages[language].section);
}

bool t7_localize_forced(const char* name)
{
    if (!g_ready || !name)
        return false;

    for (const char* const forced : g_forced)
        if (!strcasecmp(forced, name))
            return true;

    return false;
}

const void* t7_localize_find(const char* name)
{
    return g_ready ? localize_find(name) : nullptr;
}
