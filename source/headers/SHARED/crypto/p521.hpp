#pragma once

inline constexpr size_t P521_BYTES = 66;
inline constexpr size_t P521_PUBLIC_BYTES = 133;
inline constexpr size_t P521_SIGNATURE_MAX = 144;
inline constexpr size_t P521_PUBLIC_DER_MAX = 160;
inline constexpr size_t P521_INPUT_MAX = 128;
inline constexpr size_t P521_SEED_MAX = 256;

bool p521_key_from_seed(const uint8_t* seed, size_t seed_size, uint8_t private_key[P521_BYTES], uint8_t public_key[P521_PUBLIC_BYTES]);

bool p521_sign(const uint8_t private_key[P521_BYTES], const uint8_t* message, size_t message_size, const uint8_t* nonce, size_t nonce_size, uint8_t* signature,
    size_t capacity, size_t* signature_size);

bool p521_public_der(const uint8_t public_key[P521_PUBLIC_BYTES], uint8_t* out, size_t capacity, size_t* size);

bool p521_self_test();
bool crypto_self_test();
