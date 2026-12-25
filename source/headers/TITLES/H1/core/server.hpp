#pragma once

bool h1_hosting_match();
bool h1_in_match();
void h1_map_restart(bool load_scripts);
void h1_start_party_map(const char* map, bool hosting);
void h1_send_server_command(int client, int type, const char* text);
int h1_bot_limit_get(int team);
void h1_bot_limit_set(int team, int limit);
void h1_bot_connect_set(uint32_t type);
