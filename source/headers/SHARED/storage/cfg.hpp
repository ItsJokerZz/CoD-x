#pragma once

using cfg_fn = bool (*)(const char* key, const char* value, void* user);

bool cfg_parse(char* text, cfg_fn on_entry, void* user);
bool cfg_load(const char* path, cfg_fn on_entry, void* user);
bool cfg_set(const char* path, const char* key, const char* value);
