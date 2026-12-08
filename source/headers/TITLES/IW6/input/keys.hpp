#pragma once

inline constexpr int IW6_KEY_COUNT = 256;

void iw6_key_name(int key, char* out, size_t size);
int iw6_key_from_name(const char* name);
void iw6_keys_frame();
bool iw6_keys_ready();
const char* iw6_keys_text();
const char* iw6_keys_command(int key);
void iw6_keys_bind(int key, const char* command);
bool iw6_keys_changed();
