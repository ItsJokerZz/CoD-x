#pragma once

uint32_t iw_user_find();
uint32_t iw_user_id();
bool iw_user_ready();
bool iw_user_folder(char* out, size_t size);
bool iw_user_file(const char* leaf, char* out, size_t size);
bool iw_user_file_of(uint32_t user, const char* leaf, char* out, size_t size);
bool iw_user_config(char* out, size_t size);
