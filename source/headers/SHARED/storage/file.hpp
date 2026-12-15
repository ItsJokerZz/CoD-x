#pragma once

using dir_fn = bool (*)(const char* name, bool is_dir, void* user);

bool file_exists(const char* path);
bool dir_exists(const char* path);
bool file_size(const char* path, uint64_t* size);
bool file_read(const char* path, void* out, size_t capacity, size_t* size);
uint8_t* file_read_all(const char* path, size_t max_size, size_t* size);
bool file_write(const char* path, const void* data, size_t size);
bool file_write_atomic(const char* path, const void* data, size_t size);
bool file_write_atomic_async(const char* path, const void* data, size_t size);
bool file_append(const char* path, const void* data, size_t size);
bool file_copy(const char* from, const char* to);
bool file_backup_once(const char* path);
bool file_backup_session(const char* path);
void file_name_sanitize(char* name);
bool file_remove(const char* path);
bool dir_make_all(const char* path);
bool dir_each(const char* path, dir_fn callback, void* user);
bool path_is_relative(const char* name);
bool path_with_extension(char* out, size_t size, const char* name, const char* extension);
