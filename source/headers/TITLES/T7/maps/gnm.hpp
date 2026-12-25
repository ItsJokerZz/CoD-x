#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr int GNM_TILE_THIN_1D = 13;
inline constexpr int GNM_TILE_LINEAR_ALIGNED = 8;
inline constexpr int GNM_TEXTURE_2D = 9;
inline constexpr int GNM_TEXTURE_3D = 10;
inline constexpr int GNM_TEXTURE_CUBE = 11;
inline constexpr int GNM_TEXTURE_2D_ARRAY = 13;
inline constexpr size_t GNM_HEADER_SIZE = 32;
inline constexpr int GNM_MAX_MIPS = 32;
inline constexpr size_t GNM_ERROR_SIZE = 192;

struct gnm_format_t
{
    uint32_t dxgi;
    int      ps4;
    uint32_t data_format;
    int      surface;
    int      channel_type;
    int      swizzle;
    int      total_bits;
    int      texels;
};

struct gnm_surface_t
{
    int     pitch;
    int     height;
    int     depth;
    int64_t size;
};

struct gnm_mip_t
{
    int     level;
    int64_t offset;
    int64_t size_per_slice;
    int     pitch;
    int     height;
    int     depth;
};

struct gnm_texture_t
{
    gnm_format_t format;
    int          type;
    int          width;
    int          height;
    int          depth;
    int          levels;
    int          slices;
    int          tile;
    int          pitch;
};

struct gnm_image_t
{
    int      parts;
    int      map_type;
    int      category;
    int      width;
    int      height;
    int      texture_width;
    int      texture_height;
    int      depth;
    int      levels;
    int      low_mip;
    int      streamed;
    uint64_t pixels_pointer;
    uint64_t low_pointer;
    uint32_t pixels_size;
    uint32_t low_size;
    uint32_t dxgi;
    uint64_t name_pointer;
    bool     reference;
};

bool t7_gnm_known_dxgi(uint32_t dxgi);
bool t7_gnm_ps4_format(uint32_t dxgi, int* ps4);
int t7_gnm_texel_bytes(uint32_t dxgi);
int64_t t7_gnm_pc_surface_size(uint32_t dxgi, int width, int height, int depth);
int t7_gnm_next_pow2(int value);
bool t7_gnm_format(uint32_t dxgi, gnm_format_t* out, char* error, size_t error_size);
bool t7_gnm_surface_info(const gnm_format_t* format, int tile, int width, int height, int depth, int mip, int base_pitch, bool pow2_pad, bool cube, bool volume,
    gnm_surface_t* out, char* error, size_t error_size);
bool t7_gnm_texture(const gnm_format_t* format, int type, int width, int height, int depth, int levels, int slices, gnm_texture_t* out, char* error, size_t error_size);
bool t7_gnm_pow2_pad(const gnm_texture_t* texture);
int t7_gnm_array_slices(const gnm_texture_t* texture);
int t7_gnm_last_array(const gnm_texture_t* texture);
bool t7_gnm_layout(const gnm_texture_t* texture, gnm_mip_t* mips, int capacity, int* count, int64_t* total, char* error, size_t error_size);
void t7_gnm_header(const gnm_texture_t* texture, uint8_t out[GNM_HEADER_SIZE]);
bool t7_gnm_tile_thin(const uint8_t* source, size_t source_size, int linear_width, int linear_height, int linear_depth, int pitch, int height, int element_bytes,
    uint8_t* output, size_t output_size);
bool t7_gnm_tile_linear(const uint8_t* source, size_t source_size, int linear_width, int linear_height, int linear_depth, int pitch, int height, int element_bytes,
    uint8_t* output, size_t output_size);

void t7_gnm_image(const uint8_t* pc_struct, gnm_image_t* out);
bool t7_gnm_image_type(const gnm_image_t* image, int* type, char* error, size_t error_size);
int t7_gnm_image_faces(const gnm_image_t* image);
bool t7_gnm_image_texture(const gnm_image_t* image, gnm_texture_t* out, char* error, size_t error_size);
bool t7_gnm_image_low_texture(const gnm_image_t* image, gnm_texture_t* out, char* error, size_t error_size);
bool t7_gnm_convert_size(const gnm_texture_t* texture, int first_mip, int end_mip, int64_t* size, char* error, size_t error_size);
bool t7_gnm_convert_mips(const gnm_image_t* image, const uint8_t* pc, size_t pc_size, int first_mip, int end_mip, const gnm_texture_t* texture, bool whole_image,
    uint8_t* output, size_t output_size, int64_t* consumed, char* error, size_t error_size);
int64_t t7_gnm_pc_size(const gnm_image_t* image, int first_mip, int end_mip, const gnm_texture_t* texture, bool whole_image);
