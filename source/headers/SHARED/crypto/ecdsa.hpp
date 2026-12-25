#pragma once

inline constexpr size_t EC_POINT_MAX = 97;

enum class ec_curve_t : uint8_t
{
    P256,
    P384
};

struct ec_key_t
{
    ec_curve_t curve;
    size_t     size;
    uint8_t    point[EC_POINT_MAX];
};

bool ecdsa_verify(const ec_key_t& key, const uint8_t* hash, size_t hash_size, const uint8_t* signature, size_t signature_size);
