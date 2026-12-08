#pragma once

inline constexpr size_t SHA1_SIZE = 20;

void sha1(const void* data, size_t size, uint8_t out[SHA1_SIZE]);

bool sha1_self_test();
