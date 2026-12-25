#pragma once

void t7_bgcache_begin(int32_t mode);
void t7_bgcache_learn_open_event(int32_t index);
const char* t7_bgcache_event(int32_t index);
const char* t7_bgcache_menu(int32_t index);
int32_t t7_bgcache_menu_index(const char* name);
