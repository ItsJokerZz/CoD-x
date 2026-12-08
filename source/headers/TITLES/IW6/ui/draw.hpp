#pragma once

inline constexpr float IW6_SCREEN_WIDTH = 1920.0f;
inline constexpr float IW6_SCREEN_HEIGHT = 1080.0f;

bool iw6_draw_install();
bool iw6_draw_ready();
void iw6_draw_rect(float x, float y, float w, float h, const float* color);
void* iw6_draw_material(const char* name);
void iw6_draw_image(void* material, float x, float y, float w, float h, const float* color);
void iw6_draw_text(const char* text, float x, float baseline, float glyph, const float* color);
void iw6_draw_text_clipped(const char* text, float x, float baseline, float glyph, float max_width, const float* color);
float iw6_draw_text_width(const char* text, float glyph);
void* iw6_draw_font(const char* name);
float iw6_draw_font_height(void* font);
void iw6_draw_font_text(void* font, const char* text, float x, float baseline, float glyph, const float* color, int style);
float iw6_draw_font_width(void* font, const char* text, float glyph);
