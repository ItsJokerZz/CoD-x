#pragma once

bool iw6_name_install();
bool iw6_name_ready();
void iw6_name_frame();
void iw6_clanname_show(int player);
void iw6_clanname_set(int player, const char* typed);
bool iw6_clanname_value(char* out, size_t size);
