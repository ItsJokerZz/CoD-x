#include "TITLES/IW6/includes.hpp"

static constexpr char FPS_FONT[] = "fonts/normalfont";
static constexpr float LINE_SCALE = 1.2f;
static constexpr int TEXT_STYLE = 6;

static void* g_font = nullptr;

void iw6_fps_draw()
{
    char text[16];

    if (!iw_fps_text(text, sizeof(text)))
        return;

    if (!g_font)
    {
        g_font = iw_draw_font(FPS_FONT, 0);

        if (!g_font)
            return;
    }

    const float height = iw_draw_font_height(g_font);
    const float width = iw_draw_font_width(g_font, text, height);

    iw_draw_font_text(g_font, text, IW_SCREEN_WIDTH - IW_FPS_EDGE - width, height * LINE_SCALE, height, IW_FPS_COLOR, TEXT_STYLE);
}
