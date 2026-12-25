#pragma once

void t7_profiles_frame();
void t7_profiles_from_pc(uint64_t xuid, int32_t version, const uint8_t* packed, size_t size, const uint8_t ip[4], uint16_t port);
bool t7_profiles_oob(const uint8_t* packet, size_t size);
size_t t7_profiles_pack_own(int controller, uint8_t* out, size_t capacity);
void t7_profiles_forget_pcs();
void t7_profiles_forget_server();
