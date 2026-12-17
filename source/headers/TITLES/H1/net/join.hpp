#pragma once

bool h1_join_install();
void h1_join_frame();
void h1_join_party_tick();
bool h1_join_start(const char* address);
void h1_join_password_set(const char* password);
const char* h1_join_password();
const char* h1_join_last_address();
void h1_join_reconnect();
void h1_browser_connect(const char* address, const char* password);
