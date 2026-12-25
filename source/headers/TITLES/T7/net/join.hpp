#pragma once

inline constexpr size_t JOIN_UI_FLAGS = 0;
inline constexpr size_t JOIN_UI_KEY_CATCHERS = 4;
inline constexpr size_t JOIN_UI_CONN_STATE = 8;
inline constexpr size_t JOIN_CONN_CONNECT_TIME = 32;

inline constexpr int32_t JOIN_STATE_DISCONNECTED = 0;
inline constexpr int32_t JOIN_STATE_CHALLENGING = 4;
inline constexpr int32_t JOIN_STATE_CONNECTING = 5;
inline constexpr int32_t JOIN_STATE_CONNECTED = 7;
inline constexpr int32_t JOIN_STATE_LOADING = 10;
inline constexpr int32_t JOIN_STATE_ACTIVE = 11;

bool t7_join_install();
void t7_join_frame();
bool t7_join_loading_map();
uint64_t t7_join_in_match();
bool t7_join_request(const char* address, int32_t session_mode, const char* map_name, const char* game_type, const char* host_name, const char* password);
bool t7_password_ask(const char* address, int32_t session_mode, const char* map_name, const char* game_type, const char* host_name);

int32_t* t7_join_ui_field(int32_t local_client, size_t field);
uint8_t* t7_join_connection(int32_t local_client);
int32_t t7_join_local_client();
