#pragma once

bool s1_join_install();
void s1_join_frame();
bool s1_join_start(const char* address);
void s1_join_password_set(const char* password);
const char* s1_join_password();
bool s1_join_target(net_adr_t* out);
void s1_join_reconnect();
const char* s1_join_last_address();
