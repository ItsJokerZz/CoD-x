#pragma once

#include <stddef.h>
#include <stdint.h>

bool t7_gsc_compile(const char* name, const char* source, size_t length, uint8_t** out, size_t* out_size, char* error, size_t error_size);
bool t7_gsc_from_pc(uint8_t* buffer, size_t size, char* error, size_t error_size);
