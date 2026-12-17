#include "TITLES/S1/includes.hpp"

static constexpr char FPS_DVAR[] = "cg_drawFPS";
static constexpr char FPS_FONT[] = "fonts/normalfont";
static constexpr int HISTORY = 32;
static constexpr float EDGE = 10.0f;
static constexpr float GHOSTS_DIGIT_HEIGHT = 21.0f;
static constexpr float S1_DIGIT_HEIGHT = 11.0f;
static constexpr float GHOSTS_BASELINE = 34.0f;
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr int MODE_ZOMBIES = 5;
static constexpr int TEXT_STYLE = 6;
static constexpr uint32_t DVAR_SAVED = 0x1;
static constexpr uint64_t MICROSECONDS = 1000000ull;
static const float FPS_COLOR[4] = { 0.6f, 1.0f, 0.0f, 1.0f };
static const char* FPS_CHOICES[] = { "Off", "On" };
static constexpr int32_t FPS_CHOICE_COUNT = 2;

static uintptr_t g_dvar = 0;
static float g_glyph = 0.0f;
static uint64_t g_last = 0;
static uint64_t g_history[HISTORY] = {};
static int g_index = 0;
static int g_count = 0;

static void measure()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_last && now > g_last)
    {
        g_history[g_index] = now - g_last;
        g_index = (g_index + 1) % HISTORY;

        if (g_count < HISTORY)
            ++g_count;
    }

    g_last = now;
}

void s1_fps_draw()
{
    measure();

    if (!g_dvar)
    {
        g_dvar = iw_dvar_find(FPS_DVAR);

        if (!g_dvar)
            return;

        *(uint32_t*)(g_dvar + IW_DVAR_FLAGS) |= DVAR_SAVED;

        if (*(const int8_t*)(g_dvar + IW_DVAR_TYPE) == IW_DVAR_ENUM)
        {
            *(int32_t*)(g_dvar + IW_DVAR_DOMAIN_COUNT) = FPS_CHOICE_COUNT;
            *(const char***)(g_dvar + IW_DVAR_DOMAIN_STRINGS) = FPS_CHOICES;
        }
    }

    for (const size_t slot : { IW_DVAR_CURRENT, IW_DVAR_LATCHED, IW_DVAR_RESET })
        if (*(const int32_t*)(g_dvar + slot) >= FPS_CHOICE_COUNT)
            *(int32_t*)(g_dvar + slot) = 1;

    if (!*(const int32_t*)(g_dvar + IW_DVAR_CURRENT) || !g_count)
        return;

    void* const font = iw_draw_font(FPS_FONT, 0);

    if (!font)
        return;

    const float own = iw_draw_font_height(font) * GHOSTS_DIGIT_HEIGHT / S1_DIGIT_HEIGHT;

    if (g_glyph <= 0.0f && s1_mode_current() != MODE_ZOMBIES && !iw_dvar_on(IN_GAME_DVAR, true))
        g_glyph = own;

    uint64_t total = 0;

    for (int i = 0; i < g_count; ++i)
        total += g_history[i];

    if (!total)
        return;

    char text[16];
    snprintf(text, sizeof(text), "%d", (int)((double)MICROSECONDS * g_count / (double)total + 0.5));

    const float height = g_glyph > 0.0f ? g_glyph : own;
    const float width = iw_draw_font_width(font, text, height);

    iw_draw_font_text(font, text, IW_SCREEN_WIDTH - EDGE - width, GHOSTS_BASELINE, height, FPS_COLOR, TEXT_STYLE);
}
