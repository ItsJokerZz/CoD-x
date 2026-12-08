#include "TITLES/IW6/includes.hpp"

static constexpr char FPS_DVAR[] = "cg_drawFPS";
static constexpr char FPS_FONT[] = "fonts/normalfont";
static constexpr int HISTORY = 32;
static constexpr float EDGE = 10.0f;
static constexpr float LINE_SCALE = 1.2f;
static constexpr int TEXT_STYLE = 6;
static constexpr uint32_t DVAR_SAVED = 0x1;
static constexpr uint64_t MICROSECONDS = 1000000ull;
static const float FPS_COLOR[4] = { 0.6f, 1.0f, 0.0f, 1.0f };
static const char* FPS_CHOICES[] = { "Off", "On" };
static constexpr int32_t FPS_CHOICE_COUNT = 2;

static uintptr_t g_dvar = 0;
static void* g_font = nullptr;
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

void iw6_fps_draw()
{
    measure();

    if (!g_dvar)
    {
        g_dvar = iw6_dvar_find(FPS_DVAR);

        if (!g_dvar)
            return;

        *(uint32_t*)(g_dvar + IW6_DVAR_FLAGS) |= DVAR_SAVED;

        if (*(const int8_t*)(g_dvar + IW6_DVAR_TYPE) == IW6_DVAR_ENUM)
        {
            *(int32_t*)(g_dvar + IW6_DVAR_DOMAIN_COUNT) = FPS_CHOICE_COUNT;
            *(const char***)(g_dvar + IW6_DVAR_DOMAIN_STRINGS) = FPS_CHOICES;
        }
    }

    for (const size_t slot : { IW6_DVAR_CURRENT, IW6_DVAR_LATCHED, IW6_DVAR_RESET })
        if (*(const int32_t*)(g_dvar + slot) >= FPS_CHOICE_COUNT)
            *(int32_t*)(g_dvar + slot) = 1;

    if (!*(const int32_t*)(g_dvar + IW6_DVAR_CURRENT) || !g_count)
        return;

    if (!g_font)
    {
        g_font = iw6_draw_font(FPS_FONT);

        if (!g_font)
            return;
    }

    uint64_t total = 0;

    for (int i = 0; i < g_count; ++i)
        total += g_history[i];

    if (!total)
        return;

    char text[16];
    snprintf(text, sizeof(text), "%d", (int)((double)MICROSECONDS * g_count / (double)total + 0.5));

    const float height = iw6_draw_font_height(g_font);
    const float width = iw6_draw_font_width(g_font, text, height);

    iw6_draw_font_text(g_font, text, IW6_SCREEN_WIDTH - EDGE - width, height * LINE_SCALE, height, FPS_COLOR, TEXT_STYLE);
}
