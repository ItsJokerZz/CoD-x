#pragma once

void t7_name_frame();
const char* t7_name_override(int controller = 0);
void t7_name_get(int player, char* out, size_t size);
void t7_name_set(int player, const char* typed, char* out, size_t size);
