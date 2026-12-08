#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr int IMAGE_BC_PIXELS = 16;

int image_bc_block_bytes(int kind);
bool image_bc_block(int kind, const uint8_t* block, uint8_t out[IMAGE_BC_PIXELS * 4]);
