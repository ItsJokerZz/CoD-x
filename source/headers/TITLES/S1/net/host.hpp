#pragma once

using send_raw_t = int (*)(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len);

bool s1_host_install();
void s1_host_frame();
bool s1_host_active();
bool s1_host_peer(const void* sockaddr);
bool s1_host_pc_client(const void* client);
int s1_host_inbound(int s, uint8_t* buffer, uint64_t capacity, int received, const void* from, uint32_t from_size, send_raw_t send);
size_t s1_host_outbound(const uint8_t* data, size_t size, const void* to);
