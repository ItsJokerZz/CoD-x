#pragma once

bool h1_gsc_install();
bool h1_scripts_blocked();
int32_t h1_load_script(const char* name);
uint16_t h1_exec_thread(int32_t handle, uint32_t params);
