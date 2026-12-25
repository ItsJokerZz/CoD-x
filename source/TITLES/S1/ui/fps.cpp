#include "TITLES/S1/includes.hpp"

static constexpr char FPS_FONT[] = "fonts/normalfont";
static constexpr float GHOSTS_DIGIT_HEIGHT = 21.0f;
static constexpr float S1_DIGIT_HEIGHT = 11.0f;
static constexpr float GHOSTS_BASELINE = 34.0f;
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr int MODE_ZOMBIES = 5;
static constexpr int TEXT_STYLE = 6;

static float g_glyph = 0.0f;

void s1_fps_draw()
{
    char text[16];

    if (!iw_fps_text(text, sizeof(text)))
        return;

    void* const font = iw_draw_font(FPS_FONT, 0);

    if (!font)
        return;

    const float own = iw_draw_font_height(font) * GHOSTS_DIGIT_HEIGHT / S1_DIGIT_HEIGHT;

    if (g_glyph <= 0.0f && s1_mode_current() != MODE_ZOMBIES && !iw_dvar_on(IN_GAME_DVAR, true))
        g_glyph = own;

    const float height = g_glyph > 0.0f ? g_glyph : own;
    const float width = iw_draw_font_width(font, text, height);

    iw_draw_font_text(font, text, IW_SCREEN_WIDTH - IW_FPS_EDGE - width, GHOSTS_BASELINE, height, IW_FPS_COLOR, TEXT_STYLE);
}
