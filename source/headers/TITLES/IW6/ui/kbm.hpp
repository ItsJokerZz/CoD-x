#pragma once

void iw6_kbm_key_event(int key, bool down);
void iw6_kbm_cursor_send(float x, float y);
bool iw6_kbm_cursor_move(float* x, float* y, int dx, int dy);
bool iw6_kbm_cursor_screen(float x, float y, float* screen_x, float* screen_y);
