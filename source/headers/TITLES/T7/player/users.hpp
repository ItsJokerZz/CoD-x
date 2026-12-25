#pragma once

inline constexpr char T7_SETTINGS_FILE[] = "config.cfg";
inline constexpr char T7_GRAPHICS_FILE[] = "graphics.cfg";
inline constexpr char T7_BINDS_FILE[] = "binds.cfg";

uint32_t t7_user_id(int controller);
int t7_user_player(int32_t user);
int32_t t7_user_controller_of(int32_t local_client);
int32_t t7_user_local_client_of(int32_t controller);
bool t7_user_folder(int controller, char* out, size_t size);
bool t7_user_file(int controller, const char* leaf, char* out, size_t size);
bool t7_user_config(char* out, size_t size);
void t7_user_name(int controller, char* out, size_t size);
int t7_user_identity(int controller);
int t7_user_joining_identity();
