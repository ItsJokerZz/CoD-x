#pragma once

inline constexpr size_t SEAL_MAGIC_BYTES = 4;
inline constexpr size_t SEAL_NONCE_BYTES = 16;
inline constexpr size_t SEAL_TAG_BYTES = 16;
inline constexpr size_t SEAL_OVERHEAD = SEAL_MAGIC_BYTES + SEAL_NONCE_BYTES + SEAL_TAG_BYTES;
inline constexpr size_t SEAL_PLAIN_MAX = 64 * 1024;

size_t seal_pack(const char* label, uint32_t owner, const void* plain, size_t size, uint8_t* out, size_t capacity);
bool seal_open(const char* label, uint32_t owner, const uint8_t* sealed, size_t size, uint8_t* out, size_t capacity, size_t* plain_size);
