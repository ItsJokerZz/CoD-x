#include "TITLES/IW6/includes.hpp"

static constexpr size_t TABLE_SIZE = 8;
static constexpr size_t CODE_COUNT = 12;
static constexpr size_t RAINBOW = 10;

bool iw6_colors_install()
{
    const uint32_t palette[CODE_COUNT] = {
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
    };

    iw_colors_web(palette, CODE_COUNT, RAINBOW);
    return iw_colors_install(palette, TABLE_SIZE);
}
