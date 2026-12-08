#pragma once

#include <stdint.h>
#include <string.h>

inline uint32_t read_u32(const uint8_t* at)
{
    uint32_t value;

    memcpy(&value, at, sizeof(value));
    return value;
}

inline uint64_t read_u64(const uint8_t* at)
{
    uint64_t value;

    memcpy(&value, at, sizeof(value));
    return value;
}

int compare_u32(const void* a, const void* b);
int compare_u64(const void* a, const void* b);
