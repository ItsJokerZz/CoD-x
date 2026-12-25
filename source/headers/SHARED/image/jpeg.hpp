#pragma once

struct jpeg_image_t
{
    int       width;
    int       height;
    uint32_t* pixels;
};

bool jpeg_read(const uint8_t* file, size_t size, int max_side, jpeg_image_t* image, const char** error);
void jpeg_free(jpeg_image_t* image);
