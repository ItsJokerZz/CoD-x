#pragma once

bool t7_lan_install();
void t7_lan_frame();
bool t7_lan_packet(const uint8_t* packet, size_t size, const void* from);
int t7_lan_peers(uint8_t (*out)[4], int max);
bool t7_lan_known(const uint8_t ip[4]);
bool t7_lan_send(const uint8_t ip[4], const void* data, size_t size);
void t7_lan_hello(const uint8_t ip[4], uint16_t port);
