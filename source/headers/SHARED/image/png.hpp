#pragma once

inline constexpr int PNG_MAX_SIDE = 8192;

struct png_image_t
{
    int            width;
    int            height;
    int            color_type;
    int            bit_depth;
    int            channels;
    bool           interlaced;
    uint8_t        palette[256 * 4];
    bool           has_key;
    uint16_t       key[3];
    const uint8_t* file;
    size_t         size;
};

bool png_open(const uint8_t* file, size_t size, png_image_t* image, const char** error);
bool png_scale(const png_image_t& image, uint8_t* out, int width, int height, size_t stride, const char** error);
