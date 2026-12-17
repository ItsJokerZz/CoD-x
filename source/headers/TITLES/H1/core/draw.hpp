#pragma once

void* h1_register_material(const char* name);
void h1_draw_pic(const float* color, void* material, float x, float y, float w, float h, float s0, float t0, float s1, float t1);
void h1_draw_text(const char* text, int max_chars, void* font, const float* color, int style, int cursor, float x, float y, float x_scale, float y_scale, float rotation, char cursor_char);
