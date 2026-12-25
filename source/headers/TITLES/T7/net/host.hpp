#pragma once

inline constexpr int T7_HOST_PASS = -2;

bool t7_host_install();
void t7_host_frame();
bool t7_host_active();
bool t7_host_peer(const void* address, bool touch);
bool t7_host_pc_usercmds(const uint8_t* client);
int t7_host_oob(const uint8_t* packet, size_t size, const void* from, uint8_t* out, size_t capacity);
bool t7_host_known_ip(const uint8_t ip[4]);
