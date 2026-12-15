#pragma once

void s1_stats_ensure(uint32_t controller);
void s1_storage_frame();
void s1_storage_save_now();
bool s1_storage_install();
uint32_t s1_user_id();
bool s1_user_ready();
bool s1_user_file(const char* leaf, char* out, size_t size);
