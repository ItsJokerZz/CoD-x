#pragma once

using send_raw_t = int (*)(int s, const void* buf, uint64_t len, int flags, const void* to, uint32_t to_len);

bool iw6_host_install();
void iw6_host_frame();
bool iw6_host_active();
bool iw6_host_peer(const void* sockaddr);
bool iw6_host_pc_client(const void* client);
bool iw6_host_pc_client_num(int num);
int iw6_host_inbound(int s, uint8_t* buffer, uint64_t capacity, int received, const void* from, uint32_t from_size, send_raw_t send);
size_t iw6_host_outbound(const uint8_t* data, size_t size, const void* to);
