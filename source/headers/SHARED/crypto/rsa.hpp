#pragma once

inline constexpr size_t RSA_BYTES_MAX = 512;

bool rsa_encrypt(const char* modulus, const char* exponent, const void* plain, size_t size, uint8_t* out, size_t capacity, size_t* out_size);
