#pragma once

bool iw_name_ready();
bool iw_name_frame();
const char* iw_name_chosen(int player = 0);
const char* iw_name_for(int controller);
void iw_name_joined(int player, const char* name);
bool iw_name_typed(const char* command);
void iw_name_show(const char* name);
