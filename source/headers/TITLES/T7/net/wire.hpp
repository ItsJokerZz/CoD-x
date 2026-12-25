#pragma once

bool t7_wire_install();
void t7_wire_begin(const uint8_t ip[4], uint16_t port, const char* address, const char* name, const char* password);
bool t7_wire_password_refused();
bool t7_wire_bad_signature();
void t7_wire_end();
void t7_wire_forget_challenge();
int t7_wire_send_raw(const void* data, size_t size, const void* to, uint32_t to_size);
uint16_t t7_wire_port();
void t7_wire_use_pc_port();
bool t7_wire_target_ip(const uint8_t ip[4]);
