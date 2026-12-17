#include "TITLES/H1/includes.hpp"

EMBED_TEXT(h1_localize_shared_browser_ini, "source/data/SHARED/localize/browser.ini");
EMBED_TEXT(h1_localize_shared_menus_ini, "source/data/SHARED/localize/menus.ini");
EMBED_TEXT(h1_localize_menus_ini, "source/data/H1/localize/menus.ini");
EMBED_TEXT(h1_localize_options_video_ini, "source/data/H1/localize/options_video.ini");
EMBED_TEXT(h1_localize_options_controls_ini, "source/data/H1/localize/options_controls.ini");
EMBED_TEXT(h1_localize_keyboard_ini, "source/data/H1/localize/keyboard.ini");
EMBED_TEXT(h1_localize_shared_keyboard_ini, "source/data/SHARED/localize/keyboard.ini");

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
    static const char* const files[] = { h1_localize_shared_browser_ini, h1_localize_shared_menus_ini, h1_localize_options_video_ini, h1_localize_options_controls_ini, h1_localize_keyboard_ini, h1_localize_shared_keyboard_ini, h1_localize_menus_ini };

    return iw_localize_install(files, (int)(sizeof(files) / sizeof(files[0])), g_languages, (int)(sizeof(g_languages) / sizeof(g_languages[0])));
}

static constexpr char MOTD_DAY_FILE[] = "motd_day";
static constexpr uint32_t SECONDS_PER_DAY = 86400;
static constexpr size_t MOTD_PATH = 256;
static constexpr size_t MOTD_DAY_TEXT = 16;

static bool g_motd_checked = false;

static bool motd_day_path(char* out, size_t size)
{
    char folder[MOTD_PATH];

    return data_user_folder(h1_user_id(), folder, sizeof(folder)) && snprintf(out, size, "%s/%s", folder, MOTD_DAY_FILE) < (int)size;
}

static uint32_t motd_today()
{
    return codx_clock_now() / SECONDS_PER_DAY;
}

static constexpr char MOTD_SEEN_DVAR[] = "codx_motd_seen";

static void save_motd_seen()
{
    char path[MOTD_PATH];
    char text[MOTD_DAY_TEXT];

    iw_cbuf_add("set codx_motd_seen 0\n");

    if (!motd_day_path(path, sizeof(path)))
        return;

    const int length = snprintf(text, sizeof(text), "%u", motd_today());

    if (!file_write(path, text, (size_t)length))
        printf("[motd] the day the MOTD was shown could not be saved\n");
}

void h1_motd_frame()
{
    char seen_request[8];

    if (g_motd_checked && iw_dvar_text(iw_dvar_find(MOTD_SEEN_DVAR), IW_DVAR_CURRENT, seen_request, sizeof(seen_request)) && !strcmp(seen_request, "1"))
        save_motd_seen();

    if (g_motd_checked || !iw_console_ready())
        return;

    char path[MOTD_PATH];

    if (!motd_day_path(path, sizeof(path)))
        return;

    g_motd_checked = true;

    uint32_t seen = 0;
    size_t size = 0;
    uint8_t* data = file_read_all(path, MOTD_DAY_TEXT, &size);

    if (data)
    {
        char text[MOTD_DAY_TEXT + 1] = {};
        memcpy(text, data, size < MOTD_DAY_TEXT ? size : MOTD_DAY_TEXT);
        seen = (uint32_t)strtoul(text, nullptr, 10);
        codx_free(data);
    }

    iw_cbuf_add(seen == motd_today() ? "set codx_motd_due 0\n" : "set codx_motd_due 1\n");
}
