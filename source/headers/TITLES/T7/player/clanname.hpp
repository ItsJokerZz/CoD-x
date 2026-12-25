#pragma once

void t7_clanname_frame();
void t7_clanname_set(int player, const char* typed);
void t7_clanname_get(int player, char* out, size_t size);
bool t7_clanname_current(int controller, char* out, size_t size);
