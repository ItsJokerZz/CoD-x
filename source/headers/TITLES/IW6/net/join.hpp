#pragma once

bool iw6_join_install();
void iw6_join_frame();
bool iw6_join_target(net_adr_t* out);
const char* iw6_join_password();
void iw6_join_connect(const char* address, const char* password);
void iw6_join_reconnect();
const char* iw6_join_last_address();
