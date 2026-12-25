#pragma once

void steam_account_user(uint32_t user);
bool steam_account_get(steam_account_t* out);
bool steam_account_shown(char* name, size_t size, bool* refused);
bool steam_account_keep(const steam_account_t& account);
void steam_account_forget();
uint32_t steam_account_changes();

steam_t* steam_open_account(http_t* http, net_stop_t stopped);
steam_t* steam_open_best(http_t* http, net_stop_t stopped);
