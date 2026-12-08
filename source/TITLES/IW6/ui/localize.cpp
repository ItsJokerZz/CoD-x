#include "TITLES/IW6/includes.hpp"

EMBED_TEXT(iw6_localize_browser_ini, "source/data/IW6/localize/browser.ini");
EMBED_TEXT(iw6_localize_menus_ini, "source/data/IW6/localize/menus.ini");
EMBED_TEXT(iw6_localize_keyboard_ini, "source/data/IW6/localize/keyboard.ini");

static constexpr char LANGUAGE_DVAR[] = "loc_language";
static constexpr char FALLBACK_SECTION[] = "english";
static constexpr int FRAMES_BETWEEN_CHECKS = 60;
static constexpr char MOTD_DVAR[] = "motd";
static constexpr char MOTD_KEY[] = "CODX_MOTD";

static const char* const g_languages[] = {
    "english",
    "french",
    "german",
    "italian",
    "spanish",
    "english",
    "russian",
    "polish",
    "korean",
    "traditionalchinese",
    "japanese",
    "simplifiedchinese",
    "english",
    "czech",
    "mexicanspanish",
    "portuguese",
};

static constexpr int LANGUAGE_COUNT = (int)(sizeof(g_languages) / sizeof(g_languages[0]));

static int g_shown = -1;
static int g_frames = 0;
static bool g_ready = false;

bool iw6_localize_install()
{
    static const char* const files[] = { iw6_localize_browser_ini, iw6_localize_menus_ini, iw6_localize_keyboard_ini };

    g_ready = true;

    for (const char* const file : files)
        g_ready = localize_load(file, FALLBACK_SECTION) && g_ready;

    printf("[localize] %d strings in %d languages ready (%d keys)\n", localize_entry_count(), localize_section_count(), localize_key_count());

    return g_ready;
}

using set_dvar_string_t = void (*)(const char* dvar, const char* value);

static void iw6_localize_motd()
{
    const localize_entry_t* const entry = localize_find(MOTD_KEY);

    if (!entry || !entry->value)
        return;

    char current[512];

    if (iw6_dvar_text(iw6_dvar_find(MOTD_DVAR), IW6_DVAR_CURRENT, current, sizeof(current)) && !strcmp(current, entry->value))
        return;

    ((set_dvar_string_t)((uintptr_t)get_base_address() + iw6_addr::client::Dvar_SetStringByName))(MOTD_DVAR, entry->value);
}

void iw6_localize_frame()
{
    if (!g_ready || g_frames++ % FRAMES_BETWEEN_CHECKS)
        return;

    char text[16];

    if (!iw6_dvar_text(iw6_dvar_find(LANGUAGE_DVAR), IW6_DVAR_CURRENT, text, sizeof(text)))
        return;

    int language = atoi(text);

    if (language < 0 || language >= LANGUAGE_COUNT)
        language = 0;

    if (language != g_shown)
    {
        g_shown = language;
        localize_select(g_languages[language]);

        printf("[localize] %s is \"%s\", using the %s strings\n", LANGUAGE_DVAR, text, localize_section());
    }

    iw6_localize_motd();
}

const void* iw6_localize_find(const char* name)
{
    if (!g_ready || !name)
        return nullptr;

    if (name[0] == '@')
        ++name;

    return localize_find(name);
}
