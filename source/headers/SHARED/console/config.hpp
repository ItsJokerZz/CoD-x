#pragma once

inline constexpr char CONSOLE_CONFIG_FILE[] = "config.cfg";

bool console_config_use(const char* path);
bool console_config_path(char* out, size_t size);
bool console_config_load(const char* path);
bool console_config_run();
bool console_config_set(const char* key, const char* line);
bool console_config_set_in(const char* path, const char* key, const char* line);
bool console_config_set_many_in(const char* path, const char* const* keys, const char* const* lines, int count);

using console_config_each_t = void (*)(const console_args_t& args, void* user);

bool console_config_each(const char* path, console_config_each_t each, void* user);
