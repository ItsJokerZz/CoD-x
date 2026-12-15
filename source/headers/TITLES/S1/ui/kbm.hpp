#pragma once

void s1_kbm_key_event(int key, bool down);
void s1_kbm_cursor_send(float x, float y);
bool s1_kbm_cursor_move(float* x, float* y, int dx, int dy);
bool s1_kbm_cursor_screen(float x, float y, float* screen_x, float* screen_y);
