#pragma once

#include <stddef.h>

inline constexpr size_t ZONE_CHECK_ERROR_SIZE = 192;

bool t7_zone_check(const char* path, char* error, size_t error_size);
