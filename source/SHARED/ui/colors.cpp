#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/ui/colors.hpp"

static constexpr int PALETTE_SIZE = 8;
static constexpr int PARTY_COLOR = 2;
static constexpr uint32_t OPAQUE = 0xFF000000u;
static constexpr uint64_t RAINBOW_STEP_MS = 100;
static constexpr int HUE_RANGE = 256;
static constexpr int HUE_REGION = 43;

static constexpr uint32_t rgb(uint32_t r, uint32_t g, uint32_t b)
{
    return OPAQUE | r | (g << 8) | (b << 16);
}

static const uint32_t MOD_PALETTE[PALETTE_SIZE] = {
    rgb(0, 0, 0),
    rgb(255, 49, 49),
    rgb(134, 192, 0),
    rgb(255, 173, 34),
    rgb(0, 135, 193),
    rgb(32, 197, 255),
    rgb(151, 80, 221),
    rgb(255, 255, 255),
};

using set_team_colors_t = char (*)(float* my_team, float* enemy_team, float* party);

static uintptr_t g_base = 0;
static void* R_SetTeamColors_s = nullptr;

static uint32_t hsv_to_rgb(uint32_t h, uint32_t s, uint32_t v)
{
    if (!s)
        return rgb(v, v, v);

    const uint32_t region = h / HUE_REGION;
    const uint32_t remainder = (h - region * HUE_REGION) * 6;
    const uint32_t p = (v * (255 - s)) >> 8;
    const uint32_t q = (v * (255 - ((s * remainder) >> 8))) >> 8;
    const uint32_t t = (v * (255 - ((s * (255 - remainder)) >> 8))) >> 8;

    switch (region)
    {
    case 0: return rgb(v, t, p);
    case 1: return rgb(q, v, p);
    case 2: return rgb(p, v, t);
    case 3: return rgb(p, q, v);
    case 4: return rgb(t, p, v);
    default: return rgb(v, p, q);
    }
}

static uint32_t rainbow()
{
    const uint64_t ms = sceKernelGetProcessTime() / 1000;
    return hsv_to_rgb((uint32_t)((ms / RAINBOW_STEP_MS) % HUE_RANGE), 255, 255);
}

static char R_SetTeamColors_d(float* my_team, float* enemy_team, float* party)
{
    const char result = ((set_team_colors_t)R_SetTeamColors_s)(my_team, enemy_team, party);

    ((volatile uint32_t*)(g_base + g_iw->teamColors))[PARTY_COLOR] = rainbow();

    return result;
}

bool iw_colors_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool palette = patch_code(g_base + g_iw->colorTable, MOD_PALETTE, sizeof(MOD_PALETTE));
    const bool rainbow_on = HOOK(R_SetTeamColors, g_base + g_iw->R_SetTeamColors);

    if (!palette || !rainbow_on)
        printf("[colors] text colors %s, ^: rainbow %s\n", palette ? "on" : "FAILED", rainbow_on ? "on" : "FAILED");

    return palette && rainbow_on;
}
