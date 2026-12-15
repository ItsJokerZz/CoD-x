#pragma once

bool iw_mods_install();
void iw_mods_frame();
const char* iw_mods_loaded_path();
bool iw_mods_load(const char* folder, const char* from);
bool iw_mods_unload(const char* from);
