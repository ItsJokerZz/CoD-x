#include "TITLES/H1/includes.hpp"

EMBED_TEXT(h1_localize_menus_ini, "source/data/H1/localize/menus.ini");
EMBED_TEXT(h1_localize_options_ini, "source/data/H1/localize/options.ini");

extern "C" const char iw_localize_browser_ini[];
extern "C" const char iw_localize_menus_ini[];
extern "C" const char iw_localize_keyboard_ini[];
extern "C" const char iw_localize_options_ini[];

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

bool h1_localize_install()
{
    static const char* const files[] = { iw_localize_browser_ini, iw_localize_menus_ini, iw_localize_keyboard_ini, iw_localize_options_ini, h1_localize_menus_ini, h1_localize_options_ini };

    return iw_localize_install(files, (int)(sizeof(files) / sizeof(files[0])), g_languages, (int)(sizeof(g_languages) / sizeof(g_languages[0])));
}
