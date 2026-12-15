#pragma once

inline constexpr size_t IW6_PROFILE_SIZE = 132200;
inline constexpr size_t IW6_PROFILE_SLOT_STRIDE = 37893;
inline constexpr size_t IW6_PROFILE_BODY = 37888;

void iw6_storage_install();
void iw6_storage_frame();
bool iw6_profile_loaded(uint32_t client);
uint8_t* iw6_profile_body(uint32_t client);
bool iw6_profile_save(uint32_t client);
bool iw6_profile_backup();
