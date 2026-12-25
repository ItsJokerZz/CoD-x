#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/ui/draw.hpp"
#include "SHARED/ui/chat.hpp"
#include "SHARED/ui/overlay.hpp"
#include "SHARED/input/kbm.hpp"

static constexpr float CONSOLE_GLYPH = 16.0f;
static constexpr float CONSOLE_LINE = 18.0f;
static constexpr float BACKDROP = 0.05f;
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr float CONSOLE_INPUT_BOX[4] = { 0.2f, 0.2f, 0.2f, 0.9f };
static constexpr float CONSOLE_HINT_BOX[4] = { 0.3f, 0.3f, 0.3f, 1.0f };
static constexpr float CONSOLE_WINDOW[4] = { 0.25f, 0.25f, 0.25f, 0.85f };
static constexpr float CONSOLE_BAR[4] = { 0.5f, 0.5f, 0.5f, 0.6f };
static constexpr float CONSOLE_DVAR_VALUE[4] = { 1.0f, 1.0f, 0.8f, 1.0f };

static void* R_EndFrame_s = nullptr;
static volatile bool g_active = false;
static volatile bool g_in_game = false;

static bool backend_ready(void*)
{
    return g_active && iw_draw_ready();
}

static bool backend_metrics(void*, overlay_metrics_t* out)
{
    out->width = IW_SCREEN_WIDTH;
    out->height = IW_SCREEN_HEIGHT;
    out->font_height = CONSOLE_LINE;

    return true;
}

static void backend_rect(void*, float x, float y, float w, float h, const float* color)
{
    float fill[4];

    for (int i = 0; i < 3; ++i)
        fill[i] = color[i] * color[3] + BACKDROP * (1.0f - color[3]);

    fill[3] = 1.0f;
    iw_draw_rect(x, y, w, h, fill);
}

static void backend_shade(void*, float x, float y, float w, float h, const float* color)
{
    iw_draw_rect(x, y, w, h, color);
}

static void backend_text(void*, const char* text, float x, float baseline, const float* color)
{
    iw_draw_text(text, x, baseline, CONSOLE_GLYPH, color);
}

static float backend_width(void*, const char* text)
{
    return iw_draw_text_width(text, CONSOLE_GLYPH);
}

static void backend_sized(void*, const char* text, float x, float baseline, float glyph, float max_width, const float* color)
{
    iw_draw_text_clipped(text, x, baseline, glyph, max_width, color);
}

static float backend_sized_width(void*, const char* text, float glyph)
{
    return iw_draw_text_width(text, glyph);
}

static void backend_display(void*, const char* text, float x, float baseline, float glyph, const float* color)
{
    iw_draw_text(text, x, baseline, glyph, color);
}

static float backend_display_width(void*, const char* text, float glyph)
{
    return iw_draw_text_width(text, glyph);
}

static bool backend_chat_visible(void*)
{
    return g_in_game;
}

static bool backend_chat_lowered(void*)
{
    return false;
}

static bool backend_in_game(void*)
{
    return g_in_game;
}

static const overlay_backend_t g_backend = { nullptr, backend_ready, backend_metrics, backend_rect, backend_text, backend_width, backend_shade, backend_sized, backend_sized_width, backend_chat_visible, backend_in_game, backend_display, backend_display_width, backend_chat_lowered };

static void overlay_draw()
{
    if (g_active)
    {
        if (iw_draw_ready())
        {
            if (g_in_game && !iw_menu_open())
                iw_chat_draw();

            if (g_iw->hud_draw)
                g_iw->hud_draw();

            iw_kbm_draw();
        }

        overlay_frame(g_backend);
    }
}

static uint64_t R_EndFrame_d(HOOK_ARGS)
{
    overlay_draw();

    return ((hook_passthrough_t)R_EndFrame_s)(HOOK_FORWARD);
}

static uintptr_t end_frame_inline(hook_context_t*)
{
    overlay_draw();

    return 0;
}

void iw_overlay_poll()
{
    g_in_game = iw_dvar_on(IN_GAME_DVAR, false);
}

static void use_console_colors()
{
    overlay_set_console_color(OVERLAY_COLOR_INPUT, CONSOLE_INPUT_BOX);
    overlay_set_console_color(OVERLAY_COLOR_HINT, CONSOLE_HINT_BOX);
    overlay_set_console_color(OVERLAY_COLOR_OUTPUT, CONSOLE_WINDOW);
    overlay_set_console_color(OVERLAY_COLOR_BAR, CONSOLE_BAR);
    overlay_set_console_color(OVERLAY_COLOR_SLIDER, g_iw->console_slider);
    overlay_set_console_color(OVERLAY_COLOR_TITLE, g_iw->console_title);
    overlay_set_console_color(OVERLAY_COLOR_VALUE, CONSOLE_DVAR_VALUE);
}

bool iw_overlay_install()
{
    iw_draw_install();
    use_console_colors();
    g_active = true;

    const uintptr_t end_frame = (uintptr_t)get_base_address() + g_iw->R_EndFrame;

    if (g_iw->end_frame_inline ? !hook_mid("R_EndFrame", end_frame, end_frame_inline) : !HOOK(R_EndFrame, end_frame))
    {
        g_active = false;
        log_warning("overlay", "the in-game console is off, only the web console works");
        return false;
    }

    overlay_set_fps_visible(false);
    overlay_set_chat_native(true);
    input_block_install();
    input_start();

    return true;
}

void iw_overlay_remove()
{
    input_stop();
    g_active = false;
}
