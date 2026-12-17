#pragma once

uint32_t iw_color_rgb(uint32_t r, uint32_t g, uint32_t b);
uint32_t iw_color_rainbow();
bool iw_colors_install(const uint32_t* palette, size_t count);
void iw_colors_web(const uint32_t* palette, size_t count, size_t rainbow);
const char* iw_colors_web_text();
