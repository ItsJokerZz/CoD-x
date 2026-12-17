#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/ui/localize.hpp"

static constexpr char YES_KEY[] = "EXE_YES";
using find_yes_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);
static constexpr char LANGUAGE_DVAR[] = "loc_language";
static constexpr char FALLBACK_SECTION[] = "english";
static constexpr int FRAMES_BETWEEN_CHECKS = 60;
static constexpr char MOTD_DVAR[] = "motd";
static constexpr char MOTD_KEY[] = "CODX_MOTD";
static constexpr char MOTD_GAME_MARK[] = "&&1";

static char g_shown[32] = {};
static int g_frames = 0;
static bool g_ready = false;

static const char* const* g_languages = nullptr;
static int g_language_count = 0;

bool iw_localize_install(const char* const* files, int count, const char* const* languages, int language_count)
{
    g_languages = languages;
    g_language_count = language_count;
    g_ready = true;

    for (int i = 0; i < count; ++i)
        g_ready = localize_load(files[i], FALLBACK_SECTION) && g_ready;

    if (!g_ready)
        printf("[localize] some CoD-x strings did not load, menus may show raw keys\n");

    return g_ready;
}

using set_dvar_string_t = void (*)(const char* dvar, const char* value);

static void update_motd()
{
    const localize_entry_t* const entry = localize_find(MOTD_KEY);

    if (!entry || !entry->value)
        return;

    char motd[512];
    const char* const mark = strstr(entry->value, MOTD_GAME_MARK);

    if (mark)
        snprintf(motd, sizeof(motd), "%.*s%s%s", (int)(mark - entry->value), entry->value, g_iw->game_name, mark + sizeof(MOTD_GAME_MARK) - 1);
    else
        str_copy(motd, sizeof(motd), entry->value);

    char current[512];

    if (iw_dvar_text(iw_dvar_find(MOTD_DVAR), IW_DVAR_CURRENT, current, sizeof(current)) && !strcmp(current, motd))
        return;

    if (g_iw->set_dvar_string)
        g_iw->set_dvar_string(MOTD_DVAR, motd);
    else
        ((set_dvar_string_t)((uintptr_t)get_base_address() + g_iw->Dvar_SetStringByName))(MOTD_DVAR, motd);
}

void iw_localize_frame()
{
    if (!g_ready || g_frames++ % FRAMES_BETWEEN_CHECKS)
        return;

    char text[16];

    if (!iw_dvar_text(iw_dvar_find(LANGUAGE_DVAR), IW_DVAR_CURRENT, text, sizeof(text)))
        return;

    int language = atoi(text);

    if (language < 0 || language >= g_language_count)
        language = 0;

    const uint64_t yes = ((find_yes_t)((uintptr_t)get_base_address() + g_iw->DB_FindXAssetHeader))(g_iw->asset_localize, YES_KEY, 0);
    const char* const section = localize_section_for_yes(yes ? *(const char* const*)yes : nullptr, g_languages[language]);

    if (section && strcmp(section, g_shown))
    {
        str_copy(g_shown, sizeof(g_shown), section);
        localize_select(section);

        printf("[localize] using the %s strings\n", localize_section());
    }

    update_motd();
}

const void* iw_localize_find(const char* name)
{
    if (!g_ready || !name)
        return nullptr;

    if (name[0] == '@')
        ++name;

    return localize_find(name);
}
