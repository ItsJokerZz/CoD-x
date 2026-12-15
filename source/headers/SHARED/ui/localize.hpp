#pragma once

bool iw_localize_install(const char* const* files, int count, const char* const* languages, int language_count);
void iw_localize_frame();
const void* iw_localize_find(const char* name);
