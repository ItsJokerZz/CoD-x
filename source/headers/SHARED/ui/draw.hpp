#pragma once

bool iw_draw_install();
bool iw_draw_ready();
void iw_draw_rect(float x, float y, float w, float h, const float* color);
void* iw_draw_material(const char* name);
void iw_draw_image(void* material, float x, float y, float w, float h, const float* color);
void iw_draw_text(const char* text, float x, float baseline, float glyph, const float* color);
void iw_draw_text_clipped(const char* text, float x, float baseline, float glyph, float max_width, const float* color);
float iw_draw_text_width(const char* text, float glyph);
void* iw_draw_font(const char* name, int size);
float iw_draw_font_height(void* font);
void iw_draw_font_text(void* font, const char* text, float x, float baseline, float glyph, const float* color, int style);
float iw_draw_font_width(void* font, const char* text, float glyph);
