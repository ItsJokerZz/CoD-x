#pragma once

#include <stddef.h>
#include <stdint.h>

using parallel_part_t = void (*)(void* context, size_t begin, size_t end);

void parallel_parts(size_t count, size_t bytes, parallel_part_t part, void* context);
void parallel_copy(void* destination, const void* source, size_t size);
void parallel_copy_from_gpu(void* destination, const void* source, size_t size);
void parallel_zero(void* destination, size_t size);
