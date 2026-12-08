#pragma once

inline constexpr size_t SHA512_SIZE = 64;

void sha512(const void* data, size_t size, uint8_t out[SHA512_SIZE]);

bool sha512_self_test();
