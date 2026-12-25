#include "TITLES/S1/includes.hpp"

EMBED_TEXT(iw_localize_options_ini, "source/data/SHARED/localize/options.ini");
EMBED_TEXT(s1_localize_browser_ini, "source/data/S1/localize/browser.ini");
EMBED_TEXT(s1_localize_menus_ini, "source/data/S1/localize/menus.ini");
EMBED_TEXT(s1_localize_options_ini, "source/data/S1/localize/options.ini");

extern "C" const char iw_localize_browser_ini[];
extern "C" const char iw_localize_menus_ini[];
extern "C" const char iw_localize_keyboard_ini[];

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
    "english",
};

bool s1_localize_install()
{
    static const char* const files[] = { iw_localize_browser_ini, iw_localize_menus_ini, iw_localize_keyboard_ini, iw_localize_options_ini, s1_localize_browser_ini, s1_localize_menus_ini, s1_localize_options_ini };

    return iw_localize_install(files, (int)(sizeof(files) / sizeof(files[0])), g_languages, (int)(sizeof(g_languages) / sizeof(g_languages[0])));
}
