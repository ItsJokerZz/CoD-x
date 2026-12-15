#include "TITLES/IW6/includes.hpp"

EMBED_TEXT(iw6_localize_shared_browser_ini, "source/data/SHARED/localize/browser.ini");
EMBED_TEXT(iw6_localize_shared_menus_ini, "source/data/SHARED/localize/menus.ini");
EMBED_TEXT(iw6_localize_shared_keyboard_ini, "source/data/SHARED/localize/keyboard.ini");
EMBED_TEXT(iw6_localize_browser_ini, "source/data/IW6/localize/browser.ini");
EMBED_TEXT(iw6_localize_menus_ini, "source/data/IW6/localize/menus.ini");
EMBED_TEXT(iw6_localize_keyboard_ini, "source/data/IW6/localize/keyboard.ini");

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

bool iw6_localize_install()
{
    static const char* const files[] = { iw6_localize_shared_browser_ini, iw6_localize_shared_menus_ini, iw6_localize_shared_keyboard_ini, iw6_localize_browser_ini, iw6_localize_menus_ini, iw6_localize_keyboard_ini };

    return iw_localize_install(files, (int)(sizeof(files) / sizeof(files[0])), g_languages, (int)(sizeof(g_languages) / sizeof(g_languages[0])));
}
