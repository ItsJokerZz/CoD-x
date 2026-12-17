#pragma once

void h1_kbm_key_event(int key, bool down);
void h1_kbm_cursor_send(float x, float y);
bool h1_kbm_cursor_move(float* x, float* y, int dx, int dy);
bool h1_kbm_cursor_screen(float x, float y, float* screen_x, float* screen_y);
int h1_kbm_controller_index();
int h1_kbm_client_of_controller(int controller);
bool h1_kbm_lui_event(const char* name, int controller, bool immediate, bool dispatch_children);
bool h1_kbm_key_name(int key, char* out, size_t size);
void h1_kbm_open_menu(int client, const char* menu);
