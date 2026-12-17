#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/ui/colors.hpp"

static constexpr int PARTY_COLOR = 2;
static constexpr uint32_t OPAQUE = 0xFF000000u;
static constexpr uint64_t RAINBOW_STEP_MS = 100;
static constexpr int HUE_RANGE = 256;
static constexpr int HUE_REGION = 43;

using set_team_colors_t = char (*)(float* my_team, float* enemy_team, float* party);

static constexpr char FIRST_CODE = '0';
static constexpr size_t WEB_TEXT_SIZE = 512;

static uintptr_t g_base = 0;
static char g_web[WEB_TEXT_SIZE] = {};
static void* R_SetTeamColors_s = nullptr;

uint32_t iw_color_rgb(uint32_t r, uint32_t g, uint32_t b)
{
    return OPAQUE | r | (g << 8) | (b << 16);
}

static uint32_t hsv_to_rgb(uint32_t h, uint32_t s, uint32_t v)
{
    if (!s)
        return iw_color_rgb(v, v, v);

    const uint32_t region = h / HUE_REGION;
    const uint32_t remainder = (h - region * HUE_REGION) * 6;
    const uint32_t p = (v * (255 - s)) >> 8;
    const uint32_t q = (v * (255 - ((s * remainder) >> 8))) >> 8;
    const uint32_t t = (v * (255 - ((s * (255 - remainder)) >> 8))) >> 8;

    switch (region)
    {
    case 0: return iw_color_rgb(v, t, p);
    case 1: return iw_color_rgb(q, v, p);
    case 2: return iw_color_rgb(p, v, t);
    case 3: return iw_color_rgb(p, q, v);
    case 4: return iw_color_rgb(t, p, v);
    default: return iw_color_rgb(v, p, q);
    }
}

uint32_t iw_color_rainbow()
{
    const uint64_t ms = sceKernelGetProcessTime() / 1000;
    return hsv_to_rgb((uint32_t)((ms / RAINBOW_STEP_MS) % HUE_RANGE), 255, 255);
}

static char R_SetTeamColors_d(float* my_team, float* enemy_team, float* party)
{
    const char result = ((set_team_colors_t)R_SetTeamColors_s)(my_team, enemy_team, party);

    ((volatile uint32_t*)(g_base + g_iw->teamColors))[PARTY_COLOR] = iw_color_rainbow();

    return result;
}

void iw_colors_web(const uint32_t* palette, size_t count, size_t rainbow)
{
    size_t used = 0;

    for (size_t i = 0; i < count && used + 16 < sizeof(g_web); ++i)
    {
        const char code = (char)(FIRST_CODE + i);
        const uint32_t color = palette[i];

        if (i == rainbow)
            used += snprintf(g_web + used, sizeof(g_web) - used, "%c rainbow\n", code);
        else if (!color)
            used += snprintf(g_web + used, sizeof(g_web) - used, "%c\n", code);
        else
            used += snprintf(g_web + used, sizeof(g_web) - used, "%c #%02x%02x%02x\n", code, color & 0xFF, (color >> 8) & 0xFF, (color >> 16) & 0xFF);
    }
}

const char* iw_colors_web_text()
{
    return g_web;
}

bool iw_colors_install(const uint32_t* palette, size_t count)
{
    g_base = (uintptr_t)get_base_address();

    const bool palette_on = patch_code(g_base + g_iw->colorTable, palette, count * sizeof(uint32_t));
    const bool rainbow_on = HOOK(R_SetTeamColors, g_base + g_iw->R_SetTeamColors);

    if (!palette_on || !rainbow_on)
        printf("[colors] text colors %s, ^: rainbow %s\n", palette_on ? "on" : "FAILED", rainbow_on ? "on" : "FAILED");

    return palette_on && rainbow_on;
}
