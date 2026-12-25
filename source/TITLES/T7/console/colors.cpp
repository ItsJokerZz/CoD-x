#include "TITLES/T7/includes.hpp"

struct console_color_dvar_t
{
    const char* name;
    int         which;
    uint8_t     rgba[4];
};

static const console_color_dvar_t CONSOLE_COLOR_DVARS[] = {
    { "con_inputBoxColor", OVERLAY_COLOR_INPUT, { 64, 64, 51, 255 } },
    { "con_inputHintBoxColor", OVERLAY_COLOR_HINT, { 102, 102, 89, 255 } },
    { "con_outputWindowColor", OVERLAY_COLOR_OUTPUT, { 89, 89, 77, 191 } },
    { "con_outputBarColor", OVERLAY_COLOR_BAR, { 255, 255, 242, 153 } },
    { "con_outputSliderColor", OVERLAY_COLOR_SLIDER, { 38, 38, 26, 153 } },
};

static constexpr char NOPRINT_DVAR[] = "cl_noprint";
static constexpr char PREFIX_ONLY_DVAR[] = "con_matchPrefixOnly";
static constexpr int CONSOLE_DVAR_FRAMES = 30;
static bool g_console_dvars_made = false;
static int g_console_dvar_frames = 0;

void t7_console_colors_frame()
{
    if (!g_console_dvars_made)
    {
        bool made = t7_dvar_register_bool(NOPRINT_DVAR, false) && t7_dvar_register_bool(PREFIX_ONLY_DVAR, true);

        for (const console_color_dvar_t& entry : CONSOLE_COLOR_DVARS)
            made = t7_dvar_register_color(entry.name, entry.rgba) && made;

        g_console_dvars_made = made;

        if (!made)
            return;
    }

    if (++g_console_dvar_frames % CONSOLE_DVAR_FRAMES)
        return;

    overlay_set_noprint(t7_dvar_on(NOPRINT_DVAR, false));
    edit_set_prefix_only(t7_dvar_on(PREFIX_ONLY_DVAR, true));

    for (const console_color_dvar_t& entry : CONSOLE_COLOR_DVARS)
    {
        const uintptr_t dvar = t7_dvar_find(entry.name);

        if (!dvar || !readable(dvar + T7_DVAR_CURRENT, 4))
            continue;

        const uint8_t* const bytes = (const uint8_t*)(dvar + T7_DVAR_CURRENT);
        const float rgba[4] = { bytes[0] / 255.0f, bytes[1] / 255.0f, bytes[2] / 255.0f, bytes[3] / 255.0f };

        overlay_set_console_color(entry.which, rgba);
    }
}
