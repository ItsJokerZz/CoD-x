#pragma once

void t7_console_dvars_install();
void t7_console_dvars_remove();
bool t7_game_command_exists(const char* name);
void t7_dvar_label(uintptr_t dvar, char* out, size_t size);
void t7_dvar_domain(uintptr_t dvar, char* out, size_t size);
