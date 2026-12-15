#pragma once

inline constexpr char DATA_ROOT[] = "/data/CoD-x";
inline constexpr char DATA_USER_FOLDER[] = "storage";

bool data_root_path(char* out, size_t size, const char* leaf);
bool data_path(char* out, size_t size, const char* leaf);
bool data_ensure_dirs();
bool data_user_folder(uint32_t user, char* out, size_t size);
bool data_user_sorted(const char* folder, const char* leaf, char* out, size_t size);
