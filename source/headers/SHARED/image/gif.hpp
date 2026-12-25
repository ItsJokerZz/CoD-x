#pragma once

#include "SHARED/image/jpeg.hpp"

bool gif_read(const uint8_t* file, size_t size, int max_side, jpeg_image_t* image, const char** error);
