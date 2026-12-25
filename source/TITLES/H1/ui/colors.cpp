#include "TITLES/H1/includes.hpp"

static constexpr size_t PALETTE_SIZE = 16;
static constexpr size_t FRIENDLY = 8;
static constexpr size_t ENEMY = 9;
static constexpr size_t RAINBOW = 10;
static constexpr size_t FACEBOOK = 11;
static constexpr size_t TEAM_FRIENDLY = 0;
static constexpr size_t TEAM_ENEMY = 1;
static constexpr size_t TEAM_FACEBOOK = 3;
static constexpr size_t CLAMP_OPERAND = 2;
static constexpr size_t RANGE_OPERAND = 2;
static constexpr size_t LEA_DISP = 3;
static constexpr size_t LEA_SIZE = 7;
static constexpr uint8_t CLAMP_CODES = 0x10;
static constexpr uint8_t RANGE_LAST = 0x0F;

static uintptr_t g_base = 0;
static volatile uint32_t* g_table = nullptr;

bool h1_colors_install()
{
    g_base = (uintptr_t)get_base_address();

    const uint32_t palette[PALETTE_SIZE] = {
    iw_color_rgb(0, 0, 0),
    iw_color_rgb(255, 49, 49),
    iw_color_rgb(134, 192, 0),
    iw_color_rgb(255, 173, 34),
    iw_color_rgb(0, 135, 193),
    iw_color_rgb(32, 197, 255),
    iw_color_rgb(151, 80, 221),
    iw_color_rgb(255, 255, 255),
        0,
        0,
        0,
        0,
        iw_color_rgb(128, 255, 252),
        iw_color_rgb(255, 173, 34),
        iw_color_rgb(151, 80, 221),
        iw_color_rgb(205, 133, 63),
    };

    iw_colors_web(palette, PALETTE_SIZE, RAINBOW);

    const uintptr_t table = g_base + h1_addr::drawing::colorTableSpare;
    const uintptr_t lea = g_base + h1_addr::drawing::RB_LookupColor_table;
    const int32_t disp = (int32_t)(table - (lea + LEA_SIZE));

    const bool ok = patch_code(table, palette, sizeof(palette))
        && patch_code(lea + LEA_DISP, &disp, sizeof(disp))
        && patch_code(g_base + h1_addr::drawing::RB_LookupColor_clamp + CLAMP_OPERAND, &CLAMP_CODES, sizeof(CLAMP_CODES))
        && patch_code(g_base + h1_addr::drawing::RB_LookupColor_range + RANGE_OPERAND, &RANGE_LAST, sizeof(RANGE_LAST));

    if (!ok)
    {
        log_warning("colors", "the text colors could not be changed");
        return false;
    }

    g_table = (volatile uint32_t*)table;
    return true;
}

void h1_colors_frame()
{
    if (!g_table)
        return;

    const volatile uint32_t* team = (const volatile uint32_t*)(g_base + h1_addr::drawing::teamColors);
    g_table[FRIENDLY] = team[TEAM_FRIENDLY];
    g_table[ENEMY] = team[TEAM_ENEMY];
    g_table[RAINBOW] = iw_color_rainbow();
    g_table[FACEBOOK] = team[TEAM_FACEBOOK];
}
