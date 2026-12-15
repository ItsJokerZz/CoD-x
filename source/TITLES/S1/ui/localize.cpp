#include "TITLES/S1/includes.hpp"

EMBED_TEXT(s1_localize_shared_browser_ini, "source/data/SHARED/localize/browser.ini");
EMBED_TEXT(s1_localize_shared_menus_ini, "source/data/SHARED/localize/menus.ini");
EMBED_TEXT(s1_localize_options_video_ini, "source/data/S1/localize/options_video.ini");
EMBED_TEXT(s1_localize_options_controls_ini, "source/data/S1/localize/options_controls.ini");
EMBED_TEXT(s1_localize_keyboard_ini, "source/data/S1/localize/keyboard.ini");
EMBED_TEXT(s1_localize_shared_keyboard_ini, "source/data/SHARED/localize/keyboard.ini");
EMBED_TEXT(s1_localize_menus_ini, "source/data/S1/localize/menus.ini");
EMBED_TEXT(s1_localize_browser_ini, "source/data/S1/localize/browser.ini");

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
    static const char* const files[] = { s1_localize_shared_browser_ini, s1_localize_shared_menus_ini, s1_localize_options_video_ini, s1_localize_options_controls_ini, s1_localize_keyboard_ini, s1_localize_shared_keyboard_ini, s1_localize_menus_ini, s1_localize_browser_ini };

    return iw_localize_install(files, (int)(sizeof(files) / sizeof(files[0])), g_languages, (int)(sizeof(g_languages) / sizeof(g_languages[0])));
}
