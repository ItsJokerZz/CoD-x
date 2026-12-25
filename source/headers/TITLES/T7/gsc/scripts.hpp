#pragma once

#include <stdint.h>

bool t7_gsc_install();
uint64_t t7_gsc_find(const char* name);
int t7_gsc_scan_mods();
const char* t7_gsc_mod(int index, const char** title, const char** description, bool* raw);
const char* t7_gsc_mod_place(int index);
const char* t7_gsc_mod_path(const char* folder);
