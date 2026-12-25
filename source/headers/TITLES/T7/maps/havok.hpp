#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr size_t HAVOK_ERROR_SIZE = 192;

bool t7_havok_nav_convert(const uint8_t* pc, size_t pc_size, uint8_t** out, size_t* out_size, char* error, size_t error_size);
void t7_havok_free(uint8_t* buffer);
