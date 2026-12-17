#pragma once

void h1_stats_ensure(uint32_t controller);
void h1_storage_frame();
void h1_storage_save_now();
bool h1_storage_fresh_start();
bool h1_storage_install();
bool h1_stats_ready();
uint32_t h1_user_id();
bool h1_user_ready();
bool h1_user_file(const char* leaf, char* out, size_t size);
