#pragma once

inline constexpr int IW_KEY_COUNT = 256;
inline constexpr char IW_BINDS_FILE[] = "binds.cfg";

void iw_key_name(int key, char* out, size_t size);
int iw_key_from_name(const char* name);
void iw_keys_frame();
bool iw_keys_ready();
bool iw_key_is_pad(int key);
int iw_keys_parts();
const char* iw_keys_part(int part);
void iw_keys_dvar(int part, char* out, size_t size);
const char* iw_keys_command(int key);
void iw_keys_bind(int key, const char* command);
bool iw_keys_changed();
