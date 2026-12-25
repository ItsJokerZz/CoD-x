#include "TITLES/T7/maps/gnm.hpp"
#include "SHARED/core/text.hpp"
#include "SHARED/core/bytes.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <string.h>

static constexpr int64_t MAX_BUFFER = 0x7FFFFFFF;

static const uint32_t PS4_DATA_FORMAT[] = {
    0, 0, 0, 0x00924001, 0x00204001, 0x00004401, 0x00204002, 0x00204002, 0x00004402, 0x00204702, 0x0022c003, 0x0022c103,
    0x0032e010, 0x00f2e013, 0x00204704, 0x00204704, 0x0022c005, 0x0022c105, 0x0022c705, 0x003ac722, 0x00fac00a, 0x00fac10a,
    0x00f2e00a, 0x00fac90a, 0x00fac009, 0x00f2e009, 0x003ac706, 0x0022c70b, 0x00fac00c, 0x00fac70c, 0x00fac70e, 0x00fac023,
    0x00fac923, 0x00fac024, 0x00fac924, 0x00fac025, 0x00fac925, 0x00204026, 0x0022c027, 0x003ac028, 0x003ac128, 0x00fac029,
    0x00fac929, 0x00fac40e, 0x00004404, 0x0002c40b,
};

struct dxgi_ps4_t
{
    uint32_t dxgi;
    int      ps4;
};

static const dxgi_ps4_t DXGI_TO_PS4[] = {
    { 45, 2 }, { 65, 3 }, { 61, 4 }, { 62, 5 }, { 55, 6 }, { 56, 7 }, { 57, 8 }, { 54, 9 }, { 49, 10 }, { 51, 11 }, { 85, 12 }, { 115, 13 },
    { 40, 14 }, { 41, 15 }, { 35, 16 }, { 37, 17 }, { 34, 18 }, { 67, 19 }, { 28, 20 }, { 31, 21 }, { 87, 22 }, { 29, 23 }, { 24, 24 },
    { 26, 26 }, { 16, 27 }, { 11, 28 }, { 10, 29 }, { 2, 30 }, { 71, 31 }, { 72, 32 }, { 74, 33 }, { 75, 34 }, { 77, 35 }, { 78, 36 },
    { 80, 37 }, { 83, 38 }, { 95, 39 }, { 96, 40 }, { 98, 41 }, { 99, 42 }, { 3, 43 }, { 42, 44 }, { 17, 45 },
};

struct surface_bits_t
{
    int surface;
    int bits;
    int texels;
};

static const surface_bits_t SURFACE_BITS[] = {
    { 0x01, 8, 1 }, { 0x02, 16, 1 }, { 0x03, 16, 1 }, { 0x04, 32, 1 }, { 0x05, 32, 1 }, { 0x06, 32, 1 }, { 0x07, 32, 1 },
    { 0x08, 32, 1 }, { 0x09, 32, 1 }, { 0x0a, 32, 1 }, { 0x0b, 64, 1 }, { 0x0c, 64, 1 }, { 0x0d, 96, 1 }, { 0x0e, 128, 1 },
    { 0x10, 16, 1 }, { 0x11, 16, 1 }, { 0x12, 16, 1 }, { 0x13, 16, 1 }, { 0x22, 32, 1 },
    { 0x23, 64, 16 }, { 0x24, 128, 16 }, { 0x25, 128, 16 }, { 0x26, 64, 16 }, { 0x27, 128, 16 }, { 0x28, 128, 16 }, { 0x29, 128, 16 },
};

static const uint32_t DXGI_BC8[] = { 70, 71, 72, 79, 80 };
static const uint32_t DXGI_BC16[] = { 73, 74, 75, 76, 77, 78, 82, 83, 94, 95, 96, 97, 98, 99 };

struct texel_bytes_t
{
    uint32_t dxgi;
    int      bytes;
};

static const texel_bytes_t DXGI_TEXEL_BYTES[] = {
    { 2, 16 }, { 3, 16 }, { 10, 8 }, { 11, 8 }, { 16, 8 }, { 17, 8 }, { 19, 8 }, { 20, 8 },
    { 23, 4 }, { 24, 4 }, { 26, 4 }, { 27, 4 }, { 28, 4 }, { 29, 4 }, { 31, 4 }, { 34, 4 }, { 35, 4 }, { 37, 4 }, { 39, 4 }, { 40, 4 }, { 41, 4 },
    { 42, 4 }, { 44, 4 }, { 46, 4 }, { 67, 4 }, { 87, 4 }, { 88, 4 },
    { 49, 2 }, { 51, 2 }, { 53, 2 }, { 54, 2 }, { 55, 2 }, { 56, 2 }, { 57, 2 }, { 85, 2 }, { 115, 2 }, { 61, 1 }, { 62, 1 }, { 65, 1 },
};

static const int MORTON[64] = {
    0, 1, 4, 5, 16, 17, 20, 21,
    2, 3, 6, 7, 18, 19, 22, 23,
    8, 9, 12, 13, 24, 25, 28, 29,
    10, 11, 14, 15, 26, 27, 30, 31,
    32, 33, 36, 37, 48, 49, 52, 53,
    34, 35, 38, 39, 50, 51, 54, 55,
    40, 41, 44, 45, 56, 57, 60, 61,
    42, 43, 46, 47, 58, 59, 62, 63,
};

static bool contains(const uint32_t* list, size_t count, uint32_t value)
{
    for (size_t i = 0; i < count; ++i)
        if (list[i] == value)
            return true;

    return false;
}

static bool is_bc8(uint32_t dxgi)
{
    return contains(DXGI_BC8, sizeof(DXGI_BC8) / sizeof(DXGI_BC8[0]), dxgi);
}

static bool is_bc16(uint32_t dxgi)
{
    return contains(DXGI_BC16, sizeof(DXGI_BC16) / sizeof(DXGI_BC16[0]), dxgi);
}

static int plain_texel_bytes(uint32_t dxgi)
{
    for (const texel_bytes_t& entry : DXGI_TEXEL_BYTES)
        if (entry.dxgi == dxgi)
            return entry.bytes;

    return 0;
}

static bool ps4_format(uint32_t dxgi, int* ps4)
{
    for (const dxgi_ps4_t& entry : DXGI_TO_PS4)
    {
        if (entry.dxgi == dxgi)
        {
            *ps4 = entry.ps4;
            return true;
        }
    }

    return false;
}

static int align(int value, int alignment)
{
    return (value + alignment - 1) & ~(alignment - 1);
}

static int max_int(int a, int b)
{
    return a > b ? a : b;
}

bool t7_gnm_ps4_format(uint32_t dxgi, int* ps4)
{
    return ps4_format(dxgi, ps4);
}

bool t7_gnm_known_dxgi(uint32_t dxgi)
{
    int ps4 = 0;
    return ps4_format(dxgi, &ps4);
}

int t7_gnm_texel_bytes(uint32_t dxgi)
{
    return is_bc8(dxgi) || is_bc16(dxgi) ? 0 : plain_texel_bytes(dxgi);
}

int64_t t7_gnm_pc_surface_size(uint32_t dxgi, int width, int height, int depth)
{
    if (is_bc8(dxgi))
        return 8ll * depth * ((height + 3) >> 2) * ((width + 3) >> 2);

    if (is_bc16(dxgi))
        return 16ll * depth * ((height + 3) >> 2) * ((width + 3) >> 2);

    return (int64_t)plain_texel_bytes(dxgi) * width * height * depth;
}

int t7_gnm_next_pow2(int value)
{
    uint32_t v = (uint32_t)(value - 1);
    v |= v >> 1;
    v |= v >> 2;
    v |= v >> 4;
    v |= v >> 8;
    v |= v >> 16;
    return (int)(v + 1);
}

bool t7_gnm_format(uint32_t dxgi, gnm_format_t* out, char* error, size_t error_size)
{
    int ps4 = 0;

    if (!ps4_format(dxgi, &ps4))
    {
        error_text(error, error_size, "DXGI format %u has no PS4 texture format", dxgi);
        return false;
    }

    out->dxgi = dxgi;
    out->ps4 = ps4;
    out->data_format = PS4_DATA_FORMAT[ps4];
    out->surface = (int)(out->data_format & 0xFF);
    out->channel_type = (int)((out->data_format >> 8) & 0xF);
    out->swizzle = (int)((out->data_format >> 12) & 0xFFF);

    for (const surface_bits_t& entry : SURFACE_BITS)
    {
        if (entry.surface == out->surface)
        {
            out->total_bits = entry.bits;
            out->texels = entry.texels;
            return true;
        }
    }

    error_text(error, error_size, "DXGI format %u (PS4 %d) has no texture surface layout", dxgi, ps4);
    return false;
}

static bool is_bc(const gnm_format_t* format)
{
    return format->texels > 1;
}

static int bits_per_fragment(const gnm_format_t* format)
{
    return format->total_bits / format->texels;
}

static int element_bytes(const gnm_format_t* format)
{
    return format->total_bits / 8;
}

bool t7_gnm_surface_info(const gnm_format_t* format, int tile, int width, int height, int depth, int mip, int base_pitch, bool pow2_pad, bool cube, bool volume,
    gnm_surface_t* out, char* error, size_t error_size)
{
    int bits = bits_per_fragment(format);
    int lw = width;
    int lh = height;
    int ld = volume ? depth : 1;
    int request = base_pitch;
    int expand = 1;

    if (is_bc(format))
    {
        expand = 4;
        bits *= 16;

        if (mip == 0)
        {
            lw = align(lw, 4);
            lh = align(lh, 4);
            request = align(request, 4);
        }
    }

    if (mip > 0)
        lw = max_int(base_pitch >> mip, 1);

    lw = max_int((lw + expand - 1) / expand, 1);
    lh = max_int((lh + expand - 1) / expand, 1);
    request = max_int((request + expand - 1) / expand, 1);

    if (pow2_pad)
    {
        lw = t7_gnm_next_pow2(lw);
        lh = t7_gnm_next_pow2(lh);
        ld = t7_gnm_next_pow2(ld);
        request = t7_gnm_next_pow2(request);
    }

    int dimensions = cube && mip == 0 ? 2 : 0;
    int pitch = mip == 0 && base_pitch > 0 ? request : lw;
    const int out_height_base = lh;
    int out_height = out_height_base;
    int out_depth = ld;

    if (mip > 0 && cube)
        dimensions = ld > 1 ? 3 : 2;

    if (dimensions == 0)
        dimensions = 3;

    if (tile == GNM_TILE_LINEAR_ALIGNED)
    {
        const int bytes_per_element = (bits + 7) / 8;
        const int pitch_align = max_int(8, 64 / bytes_per_element);
        pitch = align(pitch, pitch_align);

        if (dimensions > 2 && cube)
            out_depth = t7_gnm_next_pow2(out_depth);

        const int slice_align = max_int(64, 256 / bytes_per_element);

        while ((int64_t)pitch * out_height % slice_align != 0)
            pitch += pitch_align;

        const int64_t slice_bytes = ((int64_t)pitch * out_height * bits + 7) / 8;
        *out = { pitch, out_height, out_depth, slice_bytes * out_depth };
        return true;
    }

    if (tile == GNM_TILE_THIN_1D)
    {
        pitch = align(pitch, 8);

        if (dimensions > 1)
            out_height = align(out_height, 8);

        if (dimensions > 2 && cube)
            out_depth = t7_gnm_next_pow2(out_depth);

        int64_t logical = ((int64_t)pitch * out_height * bits + 7) / 8;

        while (logical % 256 != 0)
        {
            pitch += 8;
            logical = ((int64_t)pitch * out_height * bits + 7) / 8;
        }

        *out = { pitch, out_height, out_depth, logical * out_depth };
        return true;
    }

    error_text(error, error_size, "Gnm tile mode %d", tile);
    return false;
}

bool t7_gnm_pow2_pad(const gnm_texture_t* texture)
{
    return texture->levels > 1;
}

static bool texture_cube(const gnm_texture_t* texture)
{
    return texture->type == GNM_TEXTURE_CUBE;
}

static bool texture_volume(const gnm_texture_t* texture)
{
    return texture->type == GNM_TEXTURE_3D;
}

bool t7_gnm_texture(const gnm_format_t* format, int type, int width, int height, int depth, int levels, int slices, gnm_texture_t* out, char* error, size_t error_size)
{
    out->format = *format;
    out->type = type;
    out->width = width;
    out->height = height;
    out->depth = type == GNM_TEXTURE_3D ? depth : 1;
    out->levels = levels;
    out->slices = slices;
    out->tile = is_bc(format) ? GNM_TILE_THIN_1D : GNM_TILE_LINEAR_ALIGNED;

    gnm_surface_t surface;

    if (!t7_gnm_surface_info(format, out->tile, width, height, out->depth, 0, 0, t7_gnm_pow2_pad(out), texture_cube(out), texture_volume(out), &surface, error,
            error_size))
        return false;

    out->pitch = surface.pitch * (is_bc(format) ? 4 : 1);
    return true;
}

static int plain_slices(const gnm_texture_t* texture)
{
    return texture_cube(texture) ? texture->slices * 6 : texture_volume(texture) ? 1 : texture->slices;
}

int t7_gnm_array_slices(const gnm_texture_t* texture)
{
    const int n = plain_slices(texture);
    return t7_gnm_pow2_pad(texture) ? t7_gnm_next_pow2(n) : n;
}

int t7_gnm_last_array(const gnm_texture_t* texture)
{
    return plain_slices(texture) - 1;
}

bool t7_gnm_layout(const gnm_texture_t* texture, gnm_mip_t* mips, int capacity, int* count, int64_t* total, char* error, size_t error_size)
{
    int64_t offset = 0;
    const int slices = t7_gnm_array_slices(texture);

    *count = 0;

    for (int m = 0; m < texture->levels; ++m)
    {
        const int lw = max_int(texture->width >> m, 1);
        const int lh = max_int(texture->height >> m, 1);
        const int ld = max_int(texture->depth >> m, 1);
        gnm_surface_t surface;

        if (!t7_gnm_surface_info(&texture->format, texture->tile, lw, lh, ld, m, texture->pitch, t7_gnm_pow2_pad(texture), texture_cube(texture),
                texture_volume(texture), &surface, error, error_size))
            return false;

        if (*count >= capacity)
        {
            error_text(error, error_size, "texture has more than %d mips", capacity);
            return false;
        }

        mips[(*count)++] = { m, offset, surface.size, surface.pitch, surface.height, surface.depth };
        offset += slices * surface.size;

        if (lw == 1 && lh == 1 && ld == 1)
            break;
    }

    *total = offset;
    return true;
}

static void put32(uint8_t* out, uint32_t value)
{
    out[0] = (uint8_t)value;
    out[1] = (uint8_t)(value >> 8);
    out[2] = (uint8_t)(value >> 16);
    out[3] = (uint8_t)(value >> 24);
}

void t7_gnm_header(const gnm_texture_t* texture, uint8_t out[GNM_HEADER_SIZE])
{
    memset(out, 0, GNM_HEADER_SIZE);

    const gnm_format_t& format = texture->format;
    const uint32_t w1 = ((uint32_t)(format.surface & 0x3F) << 20) | ((uint32_t)format.channel_type << 26);
    const uint32_t w2 = (uint32_t)(texture->width - 1) | ((uint32_t)(texture->height - 1) << 14) | 0x70000000u;
    const uint32_t w3 = (uint32_t)format.swizzle | ((uint32_t)(texture->levels - 1) << 16) | ((uint32_t)texture->tile << 20) |
                        ((uint32_t)(t7_gnm_pow2_pad(texture) ? 1 : 0) << 25) | (1u << 26) | ((uint32_t)texture->type << 28);
    const int depth_field = texture_volume(texture) ? texture->depth - 1 : texture->slices - 1;
    const uint32_t w4 = (uint32_t)depth_field | ((uint32_t)(texture->pitch - 1) << 13);
    const uint32_t w5 = (uint32_t)t7_gnm_last_array(texture) << 13;

    put32(out + 4, w1);
    put32(out + 8, w2);
    put32(out + 12, w3);
    put32(out + 16, w4);
    put32(out + 20, w5);
}

static constexpr int TILE_EDGE = 8;
static constexpr int TILE_ELEMENTS = 64;

template <int E>
static void tile_slice(const uint8_t* src, int width, int height, int tiles_per_row, uint8_t* slice)
{
    const int tile_columns = (width + TILE_EDGE - 1) / TILE_EDGE;
    const int tile_rows = (height + TILE_EDGE - 1) / TILE_EDGE;

    for (int ty = 0; ty < tile_rows; ++ty)
    {
        const int y0 = ty * TILE_EDGE;
        const int rows = height - y0 < TILE_EDGE ? height - y0 : TILE_EDGE;

        for (int tx = 0; tx < tile_columns; ++tx)
        {
            const int x0 = tx * TILE_EDGE;
            const int columns = width - x0 < TILE_EDGE ? width - x0 : TILE_EDGE;
            uint8_t* const tile = slice + ((int64_t)ty * tiles_per_row + tx) * TILE_ELEMENTS * E;

            for (int r = 0; r < rows; ++r)
            {
                const uint8_t* const line = src + ((int64_t)(y0 + r) * width + x0) * E;
                const int* const order = MORTON + r * TILE_EDGE;

                if (columns == TILE_EDGE)
                {
                    memcpy(tile + order[0] * E, line, E);
                    memcpy(tile + order[1] * E, line + E, E);
                    memcpy(tile + order[2] * E, line + 2 * E, E);
                    memcpy(tile + order[3] * E, line + 3 * E, E);
                    memcpy(tile + order[4] * E, line + 4 * E, E);
                    memcpy(tile + order[5] * E, line + 5 * E, E);
                    memcpy(tile + order[6] * E, line + 6 * E, E);
                    memcpy(tile + order[7] * E, line + 7 * E, E);
                    continue;
                }

                for (int c = 0; c < columns; ++c)
                    memcpy(tile + order[c] * E, line + c * E, E);
            }
        }
    }
}

static bool tile_thin_fast(const uint8_t* source, size_t source_size, int linear_width, int linear_height, int linear_depth, int pitch, int height, int element_bytes,
    uint8_t* output, size_t output_size)
{
    const int tiles_per_row = pitch / TILE_EDGE;
    const int64_t tiles_per_slice = (int64_t)tiles_per_row * (height / TILE_EDGE);
    const int64_t slice_bytes = tiles_per_slice * TILE_ELEMENTS * element_bytes;
    const int64_t per_slice = (int64_t)linear_width * linear_height * element_bytes;

    if (linear_width <= 0 || linear_height <= 0 || tiles_per_slice < 1 || (linear_width + TILE_EDGE - 1) / TILE_EDGE > tiles_per_row ||
        (linear_height + TILE_EDGE - 1) / TILE_EDGE > height / TILE_EDGE)
        return false;

    if ((int64_t)linear_depth * slice_bytes > (int64_t)output_size || (int64_t)linear_depth * per_slice > (int64_t)source_size)
        return false;

    for (int z = 0; z < linear_depth; ++z)
    {
        uint8_t* const slice = output + z * slice_bytes;
        const uint8_t* const src = source + z * per_slice;

        switch (element_bytes)
        {
        case 1:
            tile_slice<1>(src, linear_width, linear_height, tiles_per_row, slice);
            break;
        case 2:
            tile_slice<2>(src, linear_width, linear_height, tiles_per_row, slice);
            break;
        case 4:
            tile_slice<4>(src, linear_width, linear_height, tiles_per_row, slice);
            break;
        case 8:
            tile_slice<8>(src, linear_width, linear_height, tiles_per_row, slice);
            break;
        case 16:
            tile_slice<16>(src, linear_width, linear_height, tiles_per_row, slice);
            break;
        default:
            return false;
        }
    }

    return true;
}

bool t7_gnm_tile_thin(const uint8_t* source, size_t source_size, int linear_width, int linear_height, int linear_depth, int pitch, int height, int element_bytes,
    uint8_t* output, size_t output_size)
{
    if (tile_thin_fast(source, source_size, linear_width, linear_height, linear_depth, pitch, height, element_bytes, output, output_size))
        return true;

    const int tiles_per_row = pitch / 8;
    const int64_t row_tiles_total = (int64_t)tiles_per_row * (height / 8);
    const int64_t tiles_per_slice = row_tiles_total > 1 ? row_tiles_total : 1;
    const int64_t slice_bytes = tiles_per_slice * 64 * element_bytes;
    const int64_t per_slice = (int64_t)linear_width * linear_height * element_bytes;

    for (int z = 0; z < linear_depth; ++z)
    {
        if ((int64_t)(z + 1) * slice_bytes > (int64_t)output_size || (int64_t)(z + 1) * per_slice > (int64_t)source_size)
            return false;

        uint8_t* const slice = output + z * slice_bytes;
        const uint8_t* const src = source + z * per_slice;

        for (int y = 0; y < linear_height; ++y)
        {
            const int row_tiles = (y >> 3) * tiles_per_row;
            const int morton_row = (y & 7) * 8;

            for (int x = 0; x < linear_width; ++x)
            {
                const int64_t destination = ((int64_t)(row_tiles + (x >> 3)) * 64 + MORTON[morton_row + (x & 7)]) * element_bytes;

                if (destination + element_bytes > slice_bytes)
                    return false;

                memcpy(slice + destination, src + ((int64_t)y * linear_width + x) * element_bytes, (size_t)element_bytes);
            }
        }
    }

    return true;
}

bool t7_gnm_tile_linear(const uint8_t* source, size_t source_size, int linear_width, int linear_height, int linear_depth, int pitch, int height, int element_bytes,
    uint8_t* output, size_t output_size)
{
    const int64_t row = (int64_t)linear_width * element_bytes;

    for (int z = 0; z < linear_depth; ++z)
    {
        for (int y = 0; y < linear_height; ++y)
        {
            const int64_t from = ((int64_t)z * linear_height + y) * row;
            const int64_t to = ((int64_t)z * pitch * height + (int64_t)y * pitch) * element_bytes;

            if (from + row > (int64_t)source_size || to + row > (int64_t)output_size)
                return false;

            memcpy(output + to, source + from, (size_t)row);
        }
    }

    return true;
}

static uint16_t get16(const uint8_t* at)
{
    return (uint16_t)(at[0] | (at[1] << 8));
}

void t7_gnm_image(const uint8_t* pc_struct, gnm_image_t* out)
{
    out->parts = pc_struct[160];
    out->map_type = pc_struct[162];
    out->category = pc_struct[163];
    out->width = get16(pc_struct + 192);
    out->height = get16(pc_struct + 194);
    out->texture_width = get16(pc_struct + 196);
    out->texture_height = get16(pc_struct + 198);
    out->depth = get16(pc_struct + 200);
    out->levels = pc_struct[208];
    out->low_mip = pc_struct[209];
    out->streamed = pc_struct[210];
    out->pixels_pointer = read_u64(pc_struct + 216);
    out->low_pointer = read_u64(pc_struct + 224);
    out->pixels_size = read_u32(pc_struct + 232);
    out->low_size = read_u32(pc_struct + 236);
    out->dxgi = read_u32(pc_struct + 240);
    out->name_pointer = read_u64(pc_struct + 248);
    out->reference = true;

    for (size_t i = 0; i < 248; ++i)
    {
        if (pc_struct[i])
        {
            out->reference = false;
            break;
        }
    }
}

bool t7_gnm_image_type(const gnm_image_t* image, int* type, char* error, size_t error_size)
{
    switch (image->map_type)
    {
        case 1:
            *type = GNM_TEXTURE_2D;
            return true;
        case 2:
            *type = GNM_TEXTURE_2D_ARRAY;
            return true;
        case 3:
            *type = GNM_TEXTURE_3D;
            return true;
        case 4:
        case 5:
            *type = GNM_TEXTURE_CUBE;
            return true;
        default:
            error_text(error, error_size, "image map type %d has no Gnm texture type", image->map_type);
            return false;
    }
}

int t7_gnm_image_faces(const gnm_image_t* image)
{
    return image->map_type == 4 || image->map_type == 5 ? 6 : 1;
}

static bool array_image(const gnm_image_t* image)
{
    return image->map_type == 2 || image->map_type == 5;
}

bool t7_gnm_image_texture(const gnm_image_t* image, gnm_texture_t* out, char* error, size_t error_size)
{
    const int slices = array_image(image) ? image->depth : 1;
    gnm_format_t format;
    int type = 0;

    if (!t7_gnm_format(image->dxgi, &format, error, error_size) || !t7_gnm_image_type(image, &type, error, error_size))
        return false;

    return t7_gnm_texture(&format, type, image->texture_width, image->texture_height, image->depth, image->levels, slices, out, error, error_size);
}

bool t7_gnm_image_low_texture(const gnm_image_t* image, gnm_texture_t* out, char* error, size_t error_size)
{
    gnm_format_t format;

    if (!t7_gnm_format(image->dxgi, &format, error, error_size))
        return false;

    return t7_gnm_texture(&format, GNM_TEXTURE_2D, max_int(image->texture_width >> image->low_mip, 1), max_int(image->texture_height >> image->low_mip, 1), 1, 1, 1,
        out, error, error_size);
}

bool t7_gnm_convert_size(const gnm_texture_t* texture, int first_mip, int end_mip, int64_t* size, char* error, size_t error_size)
{
    gnm_mip_t mips[GNM_MAX_MIPS];
    int count = 0;
    int64_t total = 0;

    if (!t7_gnm_layout(texture, mips, GNM_MAX_MIPS, &count, &total, error, error_size))
        return false;

    if (end_mip > count)
    {
        error_text(error, error_size, "image mips %d..%d exceed its %d-mip Gnm layout", first_mip, end_mip, count);
        return false;
    }

    const int slices = t7_gnm_array_slices(texture);
    *size = 0;

    for (int m = first_mip; m < end_mip; ++m)
        *size += slices * mips[m].size_per_slice;

    return true;
}

bool t7_gnm_convert_mips(const gnm_image_t* image, const uint8_t* pc, size_t pc_size, int first_mip, int end_mip, const gnm_texture_t* texture, bool whole_image,
    uint8_t* output, size_t output_size, int64_t* consumed, char* error, size_t error_size)
{
    gnm_texture_t own;

    if (whole_image)
    {
        if (!t7_gnm_image_texture(image, &own, error, error_size))
            return false;

        texture = &own;
    }

    gnm_mip_t mips[GNM_MAX_MIPS];
    int count = 0;
    int64_t total = 0;

    if (!t7_gnm_layout(texture, mips, GNM_MAX_MIPS, &count, &total, error, error_size))
        return false;

    if (end_mip > count)
    {
        error_text(error, error_size, "image mips %d..%d exceed its %d-mip Gnm layout", first_mip, end_mip, count);
        return false;
    }

    const int slices = t7_gnm_array_slices(texture);
    const int faces = whole_image ? t7_gnm_image_faces(image) : 1;
    const int copies = whole_image && array_image(image) ? image->depth : 1;
    int64_t size = 0;

    for (int m = first_mip; m < end_mip; ++m)
        size += slices * mips[m].size_per_slice;

    if (size > (int64_t)output_size || size > MAX_BUFFER)
    {
        error_text(error, error_size, "converted image needs %lld bytes, the buffer holds %zu", (long long)size, output_size);
        return false;
    }

    memset(output, 0, (size_t)size);

    int64_t base_offset = 0;
    int64_t pc_offset = 0;
    const gnm_format_t* const format = &texture->format;

    for (int m = first_mip; m < end_mip; ++m)
    {
        const gnm_mip_t& mip = mips[m];
        const int mw = max_int(texture->width >> m, 1);
        const int mh = max_int(texture->height >> m, 1);
        const int md = max_int(texture->depth >> m, 1);
        const int64_t surface = t7_gnm_pc_surface_size(image->dxgi, mw, mh, md);

        for (int i = 0; i < copies; ++i)
        {
            for (int face = 0; face < faces; ++face)
            {
                const int slice = texture_cube(texture) ? i * 6 + face : i;

                if (pc_offset + surface > (int64_t)pc_size)
                {
                    error_text(error, error_size, "image pixel data ends at %zu bytes; mip %d needs %lld", pc_size, m, (long long)(pc_offset + surface));
                    return false;
                }

                const int64_t at = base_offset + slice * mip.size_per_slice;

                if (at + mip.size_per_slice > size)
                {
                    error_text(error, error_size, "image slice %d of mip %d falls outside the converted image", slice, m);
                    return false;
                }

                uint8_t* const destination = output + at;
                const uint8_t* const source = pc + pc_offset;
                bool ok = false;

                if (is_bc(format))
                    ok = t7_gnm_tile_thin(source, (size_t)surface, (mw + 3) / 4, (mh + 3) / 4, md, mip.pitch, mip.height, element_bytes(format), destination,
                        (size_t)mip.size_per_slice);
                else
                    ok = t7_gnm_tile_linear(source, (size_t)surface, mw, mh, md, mip.pitch, mip.height, element_bytes(format), destination, (size_t)mip.size_per_slice);

                if (!ok)
                {
                    error_text(error, error_size, "image mip %d slice %d does not fit its Gnm surface", m, slice);
                    return false;
                }

                pc_offset += surface;
            }
        }

        base_offset += slices * mip.size_per_slice;
    }

    *consumed = pc_offset;
    return true;
}

int64_t t7_gnm_pc_size(const gnm_image_t* image, int first_mip, int end_mip, const gnm_texture_t* texture, bool whole_image)
{
    gnm_texture_t own;

    if (whole_image)
    {
        if (!t7_gnm_image_texture(image, &own, nullptr, 0))
            return -1;

        texture = &own;
    }

    const int faces = whole_image ? t7_gnm_image_faces(image) : 1;
    const int copies = whole_image && array_image(image) ? image->depth : 1;
    int64_t size = 0;

    for (int m = first_mip; m < end_mip; ++m)
        size += t7_gnm_pc_surface_size(image->dxgi, max_int(texture->width >> m, 1), max_int(texture->height >> m, 1), max_int(texture->depth >> m, 1)) * faces * copies;

    return size;
}
