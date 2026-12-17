#pragma once

bool s1_name_install();
bool s1_name_ready();
void s1_name_frame();
void s1_clanname_show(int player);
void s1_clanname_set(int player, const char* typed);
bool s1_clanname_value(char* out, size_t size);
