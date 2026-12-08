#include "SHARED/image/bc.hpp"

#include <string.h>

struct bc7_mode_t
{
    int subsets;
    int partition_bits;
    int rotation_bits;
    int selector_bits;
    int color_bits;
    int alpha_bits;
    int endpoint_pbits;
    int shared_pbits;
    int index_bits;
    int index2_bits;
};

static const bc7_mode_t BC7_MODES[8] = {
    { 3, 4, 0, 0, 4, 0, 1, 0, 3, 0 },
    { 2, 6, 0, 0, 6, 0, 0, 1, 3, 0 },
    { 3, 6, 0, 0, 5, 0, 0, 0, 2, 0 },
    { 2, 6, 0, 0, 7, 0, 1, 0, 2, 0 },
    { 1, 0, 2, 1, 5, 6, 0, 0, 2, 3 },
    { 1, 0, 2, 0, 7, 8, 0, 0, 2, 2 },
    { 1, 0, 0, 0, 7, 7, 1, 0, 4, 0 },
    { 2, 6, 0, 0, 5, 5, 1, 0, 2, 0 },
};

static const uint8_t WEIGHTS_2[4] = { 0, 21, 43, 64 };
static const uint8_t WEIGHTS_3[8] = { 0, 9, 18, 27, 37, 46, 55, 64 };
static const uint8_t WEIGHTS_4[16] = { 0, 4, 9, 13, 17, 21, 26, 30, 34, 38, 43, 47, 51, 55, 60, 64 };

static const uint32_t PARTITIONS_2[64] = {
    0x50505050, 0x40404040, 0x54545454, 0x54505040, 0x50404000, 0x55545450, 0x55545040, 0x54504000,
    0x50400000, 0x55555450, 0x55544000, 0x54400000, 0x55555440, 0x55550000, 0x55555500, 0x55000000,
    0x55150100, 0x00004054, 0x15010000, 0x00405054, 0x00004050, 0x15050100, 0x05010000, 0x40505054,
    0x00404050, 0x05010100, 0x14141414, 0x05141450, 0x01155440, 0x00555500, 0x15014054, 0x05414150,
    0x44444444, 0x55005500, 0x11441144, 0x05055050, 0x05500550, 0x11114444, 0x41144114, 0x44111144,
    0x15055054, 0x01055040, 0x05041050, 0x05455150, 0x14414114, 0x50050550, 0x41411414, 0x00141400,
    0x00041504, 0x00105410, 0x10541000, 0x04150400, 0x50410514, 0x41051450, 0x05415014, 0x14054150,
    0x41050514, 0x41505014, 0x40011554, 0x54150140, 0x50505500, 0x00555050, 0x15151010, 0x54540404,
};

static const uint32_t PARTITIONS_3[64] = {
    0xAA685050, 0x6A5A5040, 0x5A5A4200, 0x5450A0A8, 0xA5A50000, 0xA0A05050, 0x5555A0A0, 0x5A5A5050,
    0xAA550000, 0xAA555500, 0xAAAA5500, 0x90909090, 0x94949494, 0xA4A4A4A4, 0xA9A59450, 0x2A0A4250,
    0xA5945040, 0x0A425054, 0xA5A5A500, 0x55A0A0A0, 0xA8A85454, 0x6A6A4040, 0xA4A45000, 0x1A1A0500,
    0x0050A4A4, 0xAAA59090, 0x14696914, 0x69691400, 0xA08585A0, 0xAA821414, 0x50A4A450, 0x6A5A0200,
    0xA9A58000, 0x5090A0A8, 0xA8A09050, 0x24242424, 0x00AA5500, 0x24924924, 0x24499224, 0x50A50A50,
    0x500AA550, 0xAAAA4444, 0x66660000, 0xA5A0A5A0, 0x50A050A0, 0x69286928, 0x44AAAA44, 0x66666600,
    0xAA444444, 0x54A854A8, 0x95809580, 0x96969600, 0xA85454A8, 0x80959580, 0xAA141414, 0x96960000,
    0xAAAA1414, 0xA05050A0, 0xA0A5A5A0, 0x96000000, 0x40804080, 0xA9A8A9A8, 0xAAAAAA44, 0x2A4A5254,
};

static const uint8_t ANCHOR_2[64] = {
    15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15,
    15, 2, 8, 2, 2, 8, 8, 15, 2, 8, 2, 2, 8, 8, 2, 2,
    15, 15, 6, 8, 2, 8, 15, 15, 2, 8, 2, 2, 2, 15, 15, 6,
    6, 2, 6, 8, 15, 15, 2, 2, 15, 15, 15, 15, 15, 2, 2, 15,
};

static const uint8_t ANCHOR_3A[64] = {
    3, 3, 15, 15, 8, 3, 15, 15, 8, 8, 6, 6, 6, 5, 3, 3,
    3, 3, 8, 15, 3, 3, 6, 10, 5, 8, 8, 6, 8, 5, 15, 15,
    8, 15, 3, 5, 6, 10, 8, 15, 15, 3, 15, 5, 15, 15, 15, 15,
    3, 15, 5, 5, 5, 8, 5, 10, 5, 10, 8, 13, 15, 12, 3, 3,
};

static const uint8_t ANCHOR_3B[64] = {
    15, 8, 8, 3, 15, 15, 3, 8, 15, 15, 15, 15, 15, 15, 15, 8,
    15, 8, 15, 3, 15, 8, 15, 8, 3, 15, 6, 10, 15, 15, 10, 8,
    15, 3, 15, 10, 10, 8, 9, 10, 6, 15, 8, 15, 3, 6, 6, 8,
    15, 3, 15, 15, 15, 15, 15, 15, 15, 15, 15, 15, 3, 15, 15, 8,
};

struct bit_reader_t
{
    uint64_t low;
    uint64_t high;
    int      at;
};

static uint32_t take_bits(bit_reader_t* reader, int count)
{
    uint32_t value = 0;

    for (int i = 0; i < count; ++i, ++reader->at)
    {
        const uint64_t word = reader->at < 64 ? reader->low : reader->high;
        value |= (uint32_t)((word >> (reader->at & 63)) & 1) << i;
    }

    return value;
}

static const uint8_t* weight_table(int bits)
{
    return bits == 2 ? WEIGHTS_2 : bits == 3 ? WEIGHTS_3 : WEIGHTS_4;
}

static uint8_t interpolate(int a, int b, int weight)
{
    return (uint8_t)(((64 - weight) * a + weight * b + 32) >> 6);
}

static uint64_t read_le64(const uint8_t* at)
{
    uint64_t value = 0;

    for (int i = 7; i >= 0; --i)
        value = (value << 8) | at[i];

    return value;
}

static void add_pbit(int ends[3][2][4], int subset, int endpoint, int pbit)
{
    for (int c = 0; c < 4; ++c)
        ends[subset][endpoint][c] = (ends[subset][endpoint][c] << 1) | pbit;
}

static void decode_bc7(const uint8_t* block, uint8_t* out)
{
    bit_reader_t reader = { read_le64(block), read_le64(block + 8), 0 };
    int mode = 0;

    while (mode < 8 && !take_bits(&reader, 1))
        ++mode;

    if (mode == 8)
    {
        memset(out, 0, IMAGE_BC_PIXELS * 4);
        return;
    }

    const bc7_mode_t& m = BC7_MODES[mode];
    const int partition = (int)take_bits(&reader, m.partition_bits);
    const int rotation = (int)take_bits(&reader, m.rotation_bits);
    const int selector = (int)take_bits(&reader, m.selector_bits);
    int ends[3][2][4] = {};

    for (int c = 0; c < 3; ++c)
        for (int s = 0; s < m.subsets; ++s)
            for (int e = 0; e < 2; ++e)
                ends[s][e][c] = (int)take_bits(&reader, m.color_bits);

    if (m.alpha_bits)
        for (int s = 0; s < m.subsets; ++s)
            for (int e = 0; e < 2; ++e)
                ends[s][e][3] = (int)take_bits(&reader, m.alpha_bits);

    int color_bits = m.color_bits;
    int alpha_bits = m.alpha_bits;

    if (m.endpoint_pbits || m.shared_pbits)
    {
        for (int s = 0; s < m.subsets; ++s)
        {
            if (m.endpoint_pbits)
            {
                add_pbit(ends, s, 0, (int)take_bits(&reader, 1));
                add_pbit(ends, s, 1, (int)take_bits(&reader, 1));
            }
            else
            {
                const int pbit = (int)take_bits(&reader, 1);

                add_pbit(ends, s, 0, pbit);
                add_pbit(ends, s, 1, pbit);
            }
        }

        ++color_bits;
        alpha_bits += m.alpha_bits ? 1 : 0;
    }

    for (int s = 0; s < m.subsets; ++s)
    {
        for (int e = 0; e < 2; ++e)
        {
            for (int c = 0; c < 4; ++c)
            {
                if (c == 3 && !m.alpha_bits)
                {
                    ends[s][e][c] = 255;
                    continue;
                }

                const int bits = c < 3 ? color_bits : alpha_bits;
                const int value = ends[s][e][c] << (8 - bits);

                ends[s][e][c] = value | (value >> bits);
            }
        }
    }

    uint32_t subsets = 0;
    int anchor_1 = -1;
    int anchor_2 = -1;

    if (m.subsets == 2)
    {
        subsets = PARTITIONS_2[partition];
        anchor_1 = ANCHOR_2[partition];
    }
    else if (m.subsets == 3)
    {
        subsets = PARTITIONS_3[partition];
        anchor_1 = ANCHOR_3A[partition];
        anchor_2 = ANCHOR_3B[partition];
    }

    int primary[IMAGE_BC_PIXELS];
    int secondary[IMAGE_BC_PIXELS] = {};

    for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
    {
        const bool anchor = i == 0 || i == anchor_1 || i == anchor_2;
        primary[i] = (int)take_bits(&reader, anchor ? m.index_bits - 1 : m.index_bits);
    }

    if (m.index2_bits)
        for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
            secondary[i] = (int)take_bits(&reader, i == 0 ? m.index2_bits - 1 : m.index2_bits);

    for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
    {
        const int s = (int)((subsets >> (2 * i)) & 3);
        const int* const e0 = ends[s][0];
        const int* const e1 = ends[s][1];
        int color_weight;
        int alpha_weight;

        if (m.index2_bits)
        {
            const int color_index = selector ? secondary[i] : primary[i];
            const int alpha_index = selector ? primary[i] : secondary[i];

            color_weight = weight_table(selector ? m.index2_bits : m.index_bits)[color_index];
            alpha_weight = weight_table(selector ? m.index_bits : m.index2_bits)[alpha_index];
        }
        else
        {
            color_weight = weight_table(m.index_bits)[primary[i]];
            alpha_weight = color_weight;
        }

        uint8_t* const pixel = out + i * 4;

        pixel[0] = interpolate(e0[0], e1[0], color_weight);
        pixel[1] = interpolate(e0[1], e1[1], color_weight);
        pixel[2] = interpolate(e0[2], e1[2], color_weight);
        pixel[3] = interpolate(e0[3], e1[3], alpha_weight);

        if (rotation)
        {
            const uint8_t swap = pixel[3];

            pixel[3] = pixel[rotation - 1];
            pixel[rotation - 1] = swap;
        }
    }
}

static void expand_565(uint32_t value, int out[3])
{
    const int r = (int)((value >> 11) & 31);
    const int g = (int)((value >> 5) & 63);
    const int b = (int)(value & 31);

    out[0] = (r << 3) | (r >> 2);
    out[1] = (g << 2) | (g >> 4);
    out[2] = (b << 3) | (b >> 2);
}

static void decode_colors(const uint8_t* block, bool four, uint8_t* out)
{
    const uint32_t c0 = (uint32_t)(block[0] | (block[1] << 8));
    const uint32_t c1 = (uint32_t)(block[2] | (block[3] << 8));
    const bool opaque = c0 > c1 || four;
    int a[3];
    int b[3];
    uint8_t table[4][4];

    expand_565(c0, a);
    expand_565(c1, b);

    for (int c = 0; c < 3; ++c)
    {
        table[0][c] = (uint8_t)a[c];
        table[1][c] = (uint8_t)b[c];
        table[2][c] = (uint8_t)(opaque ? (2 * a[c] + b[c] + 1) / 3 : (a[c] + b[c]) / 2);
        table[3][c] = (uint8_t)(opaque ? (a[c] + 2 * b[c] + 1) / 3 : 0);
    }

    table[0][3] = 255;
    table[1][3] = 255;
    table[2][3] = 255;
    table[3][3] = opaque ? 255 : 0;

    const uint32_t indices = (uint32_t)block[4] | ((uint32_t)block[5] << 8) | ((uint32_t)block[6] << 16) | ((uint32_t)block[7] << 24);

    for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
        memcpy(out + i * 4, table[(indices >> (2 * i)) & 3], 4);
}

static void decode_channel(const uint8_t* block, uint8_t* out)
{
    const int a0 = block[0];
    const int a1 = block[1];
    uint8_t table[8];

    table[0] = (uint8_t)a0;
    table[1] = (uint8_t)a1;

    if (a0 > a1)
    {
        for (int k = 1; k < 7; ++k)
            table[k + 1] = (uint8_t)(((7 - k) * a0 + k * a1 + 3) / 7);
    }
    else
    {
        for (int k = 1; k < 5; ++k)
            table[k + 1] = (uint8_t)(((5 - k) * a0 + k * a1 + 2) / 5);

        table[6] = 0;
        table[7] = 255;
    }

    uint64_t indices = 0;

    for (int i = 7; i >= 2; --i)
        indices = (indices << 8) | block[i];

    for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
        out[i * 4] = table[(indices >> (3 * i)) & 7];
}

int image_bc_block_bytes(int kind)
{
    switch (kind)
    {
        case 1:
        case 4:
            return 8;
        case 2:
        case 3:
        case 5:
        case 7:
            return 16;
        default:
            return 0;
    }
}

bool image_bc_block(int kind, const uint8_t* block, uint8_t out[IMAGE_BC_PIXELS * 4])
{
    switch (kind)
    {
        case 1:
            decode_colors(block, false, out);
            return true;
        case 2:
            decode_colors(block + 8, true, out);

            for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
                out[i * 4 + 3] = (uint8_t)(((block[i / 2] >> (4 * (i & 1))) & 15) * 17);

            return true;
        case 3:
            decode_colors(block + 8, true, out);
            decode_channel(block, out + 3);
            return true;
        case 4:
            decode_channel(block, out);

            for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
            {
                out[i * 4 + 1] = 0;
                out[i * 4 + 2] = 0;
                out[i * 4 + 3] = 255;
            }

            return true;
        case 5:
            decode_channel(block, out);
            decode_channel(block + 8, out + 1);

            for (int i = 0; i < IMAGE_BC_PIXELS; ++i)
            {
                out[i * 4 + 2] = 0;
                out[i * 4 + 3] = 255;
            }

            return true;
        case 7:
            decode_bc7(block, out);
            return true;
        default:
            return false;
    }
}
