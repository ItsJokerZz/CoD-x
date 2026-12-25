#pragma once

inline constexpr size_t X25519_SIZE = 32;

void x25519(uint8_t out[X25519_SIZE], const uint8_t scalar[X25519_SIZE], const uint8_t point[X25519_SIZE]);
void x25519_public(uint8_t out[X25519_SIZE], const uint8_t scalar[X25519_SIZE]);
