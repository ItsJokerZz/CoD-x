#pragma once

#include <stddef.h>
#include <stdint.h>

size_t deflate_work_size();
size_t zlib_bound(size_t size);
size_t zlib_compress(const uint8_t* data, size_t size, uint8_t* out, size_t capacity, void* work);
size_t zlib_store(const uint8_t* data, size_t size, uint8_t* out, size_t capacity);
