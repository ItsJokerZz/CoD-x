#pragma once

struct iw_cursor_t
{
    const char* root;
    uintptr_t   client;
    float       x;
    float       y;
};

bool iw_cursor_move(float* x, float* y, int dx, int dy);
bool iw_cursor_screen(float x, float y, float* screen_x, float* screen_y);
bool iw_cursor_place(float x, float y, int controller, uintptr_t state, iw_cursor_t* out);
