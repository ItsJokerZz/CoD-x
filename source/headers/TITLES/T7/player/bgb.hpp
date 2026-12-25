#pragma once

void t7_bgb_frame();
inline constexpr size_t T7_BGB_NAME_MAX = 64;
inline constexpr int32_t T7_BGB_PACK_SIZE = 5;

bool t7_bgb_request(int32_t player, const char (*names)[T7_BGB_NAME_MAX], int32_t count);
bool t7_bgb_remote(int32_t client, const char* response);
bool t7_bgb_server_reply(const char* text);
bool t7_level_int(const char* field, int32_t* value);
bool t7_player_int_field(int32_t entity, const char* field, int32_t value);
