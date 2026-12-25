#pragma once

bool t7_servers_install();
void t7_servers_frame();
void t7_servers_lobby_ran();
void t7_servers_connect(const char* address, const char* password);
void t7_servers_remember(const char* address, int32_t session_mode);
int32_t t7_servers_game_mode(const char* address);
