#include "includes.hpp"
#include "SHARED/image/jpeg.hpp"
#include <math.h>

static constexpr int COMPONENTS_MAX = 3;
static constexpr int TABLES_MAX = 4;
static constexpr int SAMPLING_MAX = 4;
static constexpr int BLOCK_SIDE = 8;
static constexpr int BLOCK_SIZE = 64;
static constexpr int CODE_BITS = 16;
static constexpr int FAST_BITS = 9;
static constexpr int FAST_SIZE = 1 << FAST_BITS;
static constexpr int SYMBOLS_MAX = 256;
static constexpr int MARKER_NONE = 0;
static constexpr int SCANS_MAX = 256;

static constexpr uint8_t ZIGZAG[BLOCK_SIZE] = {
    0, 1, 8, 16, 9, 2, 3, 10, 17, 24, 32, 25, 18, 11, 4, 5,
    12, 19, 26, 33, 40, 48, 41, 34, 27, 20, 13, 6, 7, 14, 21, 28,
    35, 42, 49, 56, 57, 50, 43, 36, 29, 22, 15, 23, 30, 37, 44, 51,
    58, 59, 52, 45, 38, 31, 39, 46, 53, 60, 61, 54, 47, 55, 62, 63
};

struct huffman_t
{
    bool     ready;
    uint8_t  symbols[SYMBOLS_MAX];
    int32_t  last[CODE_BITS + 1];
    int32_t  offset[CODE_BITS + 1];
    uint16_t fast[FAST_SIZE];
};

struct component_t
{
    int      id;
    int      across;
    int      down;
    int      quant;
    int      dc_table;
    int      ac_table;
    int      previous;
    int      blocks_wide;
    int      blocks_high;
    int      stored_wide;
    int      stored_high;
    int16_t* values;
    uint8_t* samples;
};

struct scan_t
{
    int from;
    int to;
    int high;
    int low;
    int count;
    int parts[COMPONENTS_MAX];
};

struct reader_t
{
    const uint8_t* at;
    const uint8_t* end;
    uint32_t       bits;
    int            bit_count;
    int            marker;
    bool           frame;
    bool           progressive;
    bool           rgb;
    int            width;
    int            height;
    int            component_count;
    int            across_max;
    int            down_max;
    int            restart;
    int            skip;
    const char*    error;
    uint16_t       quant[TABLES_MAX][BLOCK_SIZE];
    huffman_t      dc[TABLES_MAX];
    huffman_t      ac[TABLES_MAX];
    component_t    components[COMPONENTS_MAX];
};

static bool fail(reader_t* reader, const char* error)
{
    if (!reader->error)
        reader->error = error;

    return false;
}

static int read_big16(const uint8_t* data)
{
    return data[0] << 8 | data[1];
}

static void fill_bits(reader_t* reader)
{
    while (reader->bit_count <= 24)
    {
        uint32_t next = 0;

        if (!reader->marker && reader->at < reader->end)
        {
            next = *reader->at++;

            if (next == 0xFF)
            {
                while (reader->at < reader->end && *reader->at == 0xFF)
                    ++reader->at;

                const int code = reader->at < reader->end ? *reader->at++ : 0xD9;

                if (code)
                {
                    reader->marker = code;
                    next = 0;
                }
            }
        }

        reader->bits |= next << (24 - reader->bit_count);
        reader->bit_count += 8;
    }
}

static int take_bits(reader_t* reader, int count)
{
    if (!count)
        return 0;

    if (reader->bit_count < count)
        fill_bits(reader);

    const int value = (int)(reader->bits >> (32 - count));

    reader->bits <<= count;
    reader->bit_count -= count;

    return value;
}

static int extend(int value, int count)
{
    return count && value < 1 << (count - 1) ? value - (1 << count) + 1 : value;
}

static int take_symbol(reader_t* reader, const huffman_t& table)
{
    if (reader->bit_count < CODE_BITS)
        fill_bits(reader);

    const uint16_t fast = table.fast[reader->bits >> (32 - FAST_BITS)];

    if (fast)
    {
        const int length = fast >> 8;

        reader->bits <<= length;
        reader->bit_count -= length;

        return fast & 0xFF;
    }

    for (int length = FAST_BITS + 1; length <= CODE_BITS; ++length)
    {
        const int32_t code = (int32_t)(reader->bits >> (32 - length));

        if (code > table.last[length])
            continue;

        reader->bits <<= length;
        reader->bit_count -= length;

        return table.symbols[(code + table.offset[length]) & 0xFF];
    }

    fail(reader, "a code is damaged");

    return 0;
}

static bool read_huffman(reader_t* reader, const uint8_t* data, size_t size)
{
    while (size >= 1 + CODE_BITS)
    {
        const int kind = data[0] >> 4;
        const int slot = data[0] & 15;
        const uint8_t* const counts = data + 1;
        int total = 0;

        for (int i = 0; i < CODE_BITS; ++i)
            total += counts[i];

        if (kind > 1 || slot >= TABLES_MAX || total > SYMBOLS_MAX || size < (size_t)(1 + CODE_BITS + total))
            return fail(reader, "a code table is damaged");

        huffman_t& table = kind ? reader->ac[slot] : reader->dc[slot];
        int32_t code = 0;
        int index = 0;

        memset(&table, 0, sizeof(table));
        memcpy(table.symbols, data + 1 + CODE_BITS, (size_t)total);

        for (int length = 1; length <= CODE_BITS; ++length)
        {
            const int count = counts[length - 1];

            table.offset[length] = index - code;

            if (code + count > 1 << length)
                return fail(reader, "a code table is damaged");

            for (int i = 0; i < count && length <= FAST_BITS; ++i)
            {
                const int first = (code + i) << (FAST_BITS - length);

                for (int j = 0; j < 1 << (FAST_BITS - length); ++j)
                    table.fast[first + j] = (uint16_t)(length << 8 | table.symbols[index + i]);
            }

            index += count;
            code += count;
            table.last[length] = code - 1;
            code <<= 1;
        }

        table.ready = true;
        data += 1 + CODE_BITS + total;
        size -= (size_t)(1 + CODE_BITS + total);
    }

    return true;
}

static bool read_quant(reader_t* reader, const uint8_t* data, size_t size)
{
    while (size)
    {
        const bool wide = data[0] >> 4;
        const int slot = data[0] & 15;
        const size_t length = 1 + (size_t)BLOCK_SIZE * (wide ? 2 : 1);

        if (slot >= TABLES_MAX || size < length)
            return fail(reader, "a quality table is damaged");

        for (int i = 0; i < BLOCK_SIZE; ++i)
            reader->quant[slot][ZIGZAG[i]] = (uint16_t)(wide ? read_big16(data + 1 + i * 2) : data[1 + i]);

        data += length;
        size -= length;
    }

    return true;
}

static bool read_frame(reader_t* reader, const uint8_t* data, size_t size, int max_side)
{
    if (reader->frame || size < 6 || data[0] != 8)
        return fail(reader, "its colors are stored in an unusual way");

    reader->height = read_big16(data + 1);
    reader->width = read_big16(data + 3);
    reader->component_count = data[5];

    if (reader->width < 1 || reader->height < 1 || reader->width > max_side || reader->height > max_side)
        return fail(reader, "it is too large");

    if ((reader->component_count != 1 && reader->component_count != 3) || size < (size_t)(6 + reader->component_count * 3))
        return fail(reader, "its colors are stored in an unusual way");

    for (int i = 0; i < reader->component_count; ++i)
    {
        component_t& part = reader->components[i];
        const uint8_t* const from = data + 6 + i * 3;

        part.id = from[0];
        part.across = from[1] >> 4;
        part.down = from[1] & 15;
        part.quant = from[2];

        if (part.across < 1 || part.across > SAMPLING_MAX || part.down < 1 || part.down > SAMPLING_MAX || part.quant >= TABLES_MAX)
            return fail(reader, "its header is damaged");

        reader->across_max = part.across > reader->across_max ? part.across : reader->across_max;
        reader->down_max = part.down > reader->down_max ? part.down : reader->down_max;
    }

    const int units_wide = (reader->width + reader->across_max * BLOCK_SIDE - 1) / (reader->across_max * BLOCK_SIDE);
    const int units_high = (reader->height + reader->down_max * BLOCK_SIDE - 1) / (reader->down_max * BLOCK_SIDE);

    for (int i = 0; i < reader->component_count; ++i)
    {
        component_t& part = reader->components[i];
        const int wide = (reader->width * part.across + reader->across_max - 1) / reader->across_max;
        const int high = (reader->height * part.down + reader->down_max - 1) / reader->down_max;

        part.blocks_wide = (wide + BLOCK_SIDE - 1) / BLOCK_SIDE;
        part.blocks_high = (high + BLOCK_SIDE - 1) / BLOCK_SIDE;
        part.stored_wide = units_wide * part.across;
        part.stored_high = units_high * part.down;

        const size_t count = (size_t)part.stored_wide * (size_t)part.stored_high * BLOCK_SIZE;

        part.values = (int16_t*)codx_calloc(count, sizeof(int16_t));
        part.samples = (uint8_t*)codx_malloc(count);

        if (!part.values || !part.samples)
            return fail(reader, "out of memory");
    }

    reader->frame = true;

    return true;
}

static void first_dc(reader_t* reader, component_t& part, const scan_t& scan, int16_t* block)
{
    const int size = take_symbol(reader, reader->dc[part.dc_table]);

    if (size > CODE_BITS)
    {
        fail(reader, "a code is damaged");
        return;
    }

    part.previous += extend(take_bits(reader, size), size);
    block[0] = (int16_t)(part.previous * (1 << scan.low));
}

static void first_ac(reader_t* reader, component_t& part, const scan_t& scan, int from, int16_t* block)
{
    if (reader->skip)
    {
        --reader->skip;
        return;
    }

    const huffman_t& table = reader->ac[part.ac_table];

    for (int i = from; i <= scan.to; ++i)
    {
        const int symbol = take_symbol(reader, table);
        const int run = symbol >> 4;
        const int size = symbol & 15;

        if (!size)
        {
            if (run == 15)
            {
                i += 15;
                continue;
            }

            reader->skip = (1 << run) - 1 + take_bits(reader, run);
            return;
        }

        i += run;

        if (i >= BLOCK_SIZE)
        {
            fail(reader, "a code is damaged");
            return;
        }

        block[ZIGZAG[i]] = (int16_t)(extend(take_bits(reader, size), size) * (1 << scan.low));
    }
}

static void refine_value(reader_t* reader, int16_t* value, int step)
{
    if (take_bits(reader, 1) && !(*value & step))
        *value = (int16_t)(*value + (*value > 0 ? step : -step));
}

static void refine_ac(reader_t* reader, component_t& part, const scan_t& scan, int16_t* block)
{
    const huffman_t& table = reader->ac[part.ac_table];
    const int step = 1 << scan.low;
    int i = scan.from;

    while (!reader->skip && i <= scan.to && !reader->error)
    {
        const int symbol = take_symbol(reader, table);
        int run = symbol >> 4;
        int fresh = 0;

        if (symbol & 15)
        {
            fresh = take_bits(reader, 1) ? step : -step;
        }
        else if (run < 15)
        {
            reader->skip = (1 << run) + take_bits(reader, run);
            break;
        }

        for (; i <= scan.to; ++i)
        {
            int16_t* const value = &block[ZIGZAG[i]];

            if (*value)
            {
                refine_value(reader, value, step);
                continue;
            }

            if (!run--)
            {
                *value = (int16_t)fresh;
                ++i;
                break;
            }
        }
    }

    if (!reader->skip)
        return;

    for (; i <= scan.to; ++i)
        if (block[ZIGZAG[i]])
            refine_value(reader, &block[ZIGZAG[i]], step);

    --reader->skip;
}

static void read_block(reader_t* reader, component_t& part, const scan_t& scan, int16_t* block)
{
    if (!reader->progressive)
    {
        first_dc(reader, part, scan, block);
        first_ac(reader, part, scan, 1, block);
    }
    else if (!scan.from)
    {
        if (!scan.high)
            first_dc(reader, part, scan, block);
        else if (take_bits(reader, 1))
            block[0] = (int16_t)(block[0] | 1 << scan.low);
    }
    else if (!scan.high)
    {
        first_ac(reader, part, scan, scan.from, block);
    }
    else
    {
        refine_ac(reader, part, scan, block);
    }
}

static void start_over(reader_t* reader)
{
    reader->bits = 0;
    reader->bit_count = 0;
    reader->skip = 0;

    for (component_t& part : reader->components)
        part.previous = 0;
}

static bool take_restart(reader_t* reader)
{
    if (!reader->marker)
    {
        while (reader->at + 1 < reader->end && !(reader->at[0] == 0xFF && reader->at[1] && reader->at[1] != 0xFF))
            ++reader->at;

        if (reader->at + 1 >= reader->end)
            return fail(reader, "it ends too early");

        reader->marker = reader->at[1];
        reader->at += 2;
    }

    if (reader->marker < 0xD0 || reader->marker > 0xD7)
        return fail(reader, "it ends too early");

    reader->marker = MARKER_NONE;
    start_over(reader);

    return true;
}

static int16_t* block_at(const component_t& part, int x, int y)
{
    return part.values + ((size_t)y * (size_t)part.stored_wide + (size_t)x) * BLOCK_SIZE;
}

static bool read_scan(reader_t* reader, const uint8_t* data, size_t size)
{
    scan_t scan = {};

    if (!reader->frame || size < 1)
        return fail(reader, "its header is damaged");

    scan.count = data[0];

    if (scan.count < 1 || scan.count > reader->component_count || size < (size_t)(4 + scan.count * 2))
        return fail(reader, "its header is damaged");

    const uint8_t* const range = data + 1 + scan.count * 2;

    scan.from = reader->progressive ? range[0] : 0;
    scan.to = reader->progressive ? range[1] : BLOCK_SIZE - 1;
    scan.high = reader->progressive ? range[2] >> 4 : 0;
    scan.low = reader->progressive ? range[2] & 15 : 0;

    if (scan.to >= BLOCK_SIZE || scan.from > scan.to || scan.low > 13 || (scan.from && scan.count > 1))
        return fail(reader, "its header is damaged");

    for (int i = 0; i < scan.count; ++i)
    {
        int found = -1;

        for (int j = 0; j < reader->component_count; ++j)
            if (reader->components[j].id == data[1 + i * 2])
                found = j;

        if (found < 0)
            return fail(reader, "its header is damaged");

        component_t& part = reader->components[found];

        scan.parts[i] = found;
        part.dc_table = data[2 + i * 2] >> 4;
        part.ac_table = data[2 + i * 2] & 15;

        if (part.dc_table >= TABLES_MAX || part.ac_table >= TABLES_MAX)
            return fail(reader, "its header is damaged");

        if ((!scan.from && !scan.high && !reader->dc[part.dc_table].ready) || ((scan.from || !reader->progressive) && !reader->ac[part.ac_table].ready))
            return fail(reader, "a code table is missing");
    }

    reader->marker = MARKER_NONE;
    start_over(reader);

    const component_t& only = reader->components[scan.parts[0]];
    const int wide = scan.count == 1 ? only.blocks_wide : reader->components[0].stored_wide / reader->components[0].across;
    const int high = scan.count == 1 ? only.blocks_high : reader->components[0].stored_high / reader->components[0].down;
    int left = reader->restart;

    for (int unit = 0; unit < wide * high && !reader->error; ++unit)
    {
        if (reader->restart && !left)
        {
            if (!take_restart(reader))
                break;

            left = reader->restart;
        }

        --left;

        if (scan.count == 1)
        {
            component_t& part = reader->components[scan.parts[0]];

            read_block(reader, part, scan, block_at(part, unit % wide, unit / wide));
            continue;
        }

        for (int i = 0; i < scan.count; ++i)
        {
            component_t& part = reader->components[scan.parts[i]];

            for (int y = 0; y < part.down; ++y)
                for (int x = 0; x < part.across; ++x)
                    read_block(reader, part, scan, block_at(part, unit % wide * part.across + x, unit / wide * part.down + y));
        }
    }

    return !reader->error;
}

static void cosine_table(float out[BLOCK_SIDE][BLOCK_SIDE])
{
    static constexpr double PI = 3.14159265358979323846;

    for (int x = 0; x < BLOCK_SIDE; ++x)
        for (int u = 0; u < BLOCK_SIDE; ++u)
            out[x][u] = (float)(cos((2 * x + 1) * u * PI / 16) * (u ? 0.5 : 0.35355339059327376220));
}

static void show_block(const int16_t* values, const uint16_t* quant, const float cosines[BLOCK_SIDE][BLOCK_SIDE], uint8_t* out, size_t stride)
{
    float rows[BLOCK_SIDE][BLOCK_SIDE];

    for (int v = 0; v < BLOCK_SIDE; ++v)
    {
        float line[BLOCK_SIDE];
        bool any = false;

        for (int u = 0; u < BLOCK_SIDE; ++u)
        {
            line[u] = (float)(values[v * BLOCK_SIDE + u] * quant[v * BLOCK_SIDE + u]);
            any = any || values[v * BLOCK_SIDE + u];
        }

        for (int x = 0; x < BLOCK_SIDE; ++x)
        {
            float sum = 0;

            for (int u = 0; any && u < BLOCK_SIDE; ++u)
                sum += line[u] * cosines[x][u];

            rows[v][x] = sum;
        }
    }

    for (int y = 0; y < BLOCK_SIDE; ++y)
    {
        for (int x = 0; x < BLOCK_SIDE; ++x)
        {
            float sum = 128.5f;

            for (int v = 0; v < BLOCK_SIDE; ++v)
                sum += rows[v][x] * cosines[y][v];

            out[(size_t)y * stride + (size_t)x] = sum <= 0 ? 0 : sum >= 255 ? 255 : (uint8_t)sum;
        }
    }
}

static void show_component(const reader_t* reader, const component_t& part, const float cosines[BLOCK_SIDE][BLOCK_SIDE])
{
    const size_t stride = (size_t)part.stored_wide * BLOCK_SIDE;

    for (int y = 0; y < part.stored_high; ++y)
        for (int x = 0; x < part.stored_wide; ++x)
            show_block(block_at(part, x, y), reader->quant[part.quant], cosines, part.samples + (size_t)y * BLOCK_SIDE * stride + (size_t)x * BLOCK_SIDE, stride);
}

static float sample_at(const reader_t* reader, const component_t& part, int x, int y)
{
    const int stride = part.stored_wide * BLOCK_SIDE;

    if (part.across == reader->across_max && part.down == reader->down_max)
        return part.samples[y * stride + x];

    const int last_x = part.blocks_wide * BLOCK_SIDE - 1;
    const int last_y = part.blocks_high * BLOCK_SIDE - 1;
    const float fx = ((float)x + 0.5f) * (float)part.across / (float)reader->across_max - 0.5f;
    const float fy = ((float)y + 0.5f) * (float)part.down / (float)reader->down_max - 0.5f;
    const float cx = fx < 0 ? 0 : fx;
    const float cy = fy < 0 ? 0 : fy;
    const int x0 = (int)cx;
    const int y0 = (int)cy;
    const int x1 = x0 < last_x ? x0 + 1 : last_x;
    const int y1 = y0 < last_y ? y0 + 1 : last_y;
    const float ax = cx - (float)x0;
    const float ay = cy - (float)y0;
    const float top = part.samples[y0 * stride + x0] * (1 - ax) + part.samples[y0 * stride + x1] * ax;
    const float bottom = part.samples[y1 * stride + x0] * (1 - ax) + part.samples[y1 * stride + x1] * ax;

    return top * (1 - ay) + bottom * ay;
}

static uint32_t to_byte(float value)
{
    return value <= 0 ? 0 : value >= 254.5f ? 255 : (uint32_t)(value + 0.5f);
}

static bool make_pixels(reader_t* reader, jpeg_image_t* image)
{
    float cosines[BLOCK_SIDE][BLOCK_SIDE];

    if (!reader->frame)
        return fail(reader, "it has no picture in it");

    cosine_table(cosines);

    for (int i = 0; i < reader->component_count; ++i)
        show_component(reader, reader->components[i], cosines);

    image->pixels = (uint32_t*)codx_malloc((size_t)reader->width * (size_t)reader->height * sizeof(uint32_t));

    if (!image->pixels)
        return fail(reader, "out of memory");

    image->width = reader->width;
    image->height = reader->height;

    for (int y = 0; y < reader->height; ++y)
    {
        uint32_t* const line = image->pixels + (size_t)y * (size_t)reader->width;

        for (int x = 0; x < reader->width; ++x)
        {
            const float first = sample_at(reader, reader->components[0], x, y);
            float red = first;
            float green = first;
            float blue = first;

            if (reader->component_count == 3)
            {
                const float second = sample_at(reader, reader->components[1], x, y);
                const float third = sample_at(reader, reader->components[2], x, y);

                if (reader->rgb)
                {
                    green = second;
                    blue = third;
                }
                else
                {
                    red = first + 1.402f * (third - 128);
                    green = first - 0.344136f * (second - 128) - 0.714136f * (third - 128);
                    blue = first + 1.772f * (second - 128);
                }
            }

            line[x] = 0xFF000000u | to_byte(blue) << 16 | to_byte(green) << 8 | to_byte(red);
        }
    }

    return true;
}

static int next_marker(reader_t* reader)
{
    if (reader->marker)
    {
        const int marker = reader->marker;

        reader->marker = MARKER_NONE;
        return marker;
    }

    while (reader->at + 1 < reader->end)
    {
        if (reader->at[0] != 0xFF || !reader->at[1] || reader->at[1] == 0xFF)
        {
            ++reader->at;
            continue;
        }

        reader->at += 2;
        return reader->at[-1];
    }

    return MARKER_NONE;
}

static bool read_parts(reader_t* reader, int max_side)
{
    int scans = 0;

    for (;;)
    {
        const int marker = next_marker(reader);

        if (marker == 0xD9 || marker == MARKER_NONE)
            return scans > 0 || fail(reader, "it ends too early");

        if (marker == 0xD8 || marker == 0x01 || (marker >= 0xD0 && marker <= 0xD7))
            continue;

        if (reader->end - reader->at < 2)
            return scans > 0 || fail(reader, "it ends too early");

        const size_t length = (size_t)read_big16(reader->at);

        if (length < 2 || length > (size_t)(reader->end - reader->at))
            return fail(reader, "its header is damaged");

        const uint8_t* const data = reader->at + 2;
        const size_t size = length - 2;
        bool read = true;

        reader->at += length;

        if (marker == 0xC0 || marker == 0xC1 || marker == 0xC2)
        {
            reader->progressive = marker == 0xC2;
            read = read_frame(reader, data, size, max_side);
        }
        else if (marker == 0xC4)
        {
            read = read_huffman(reader, data, size);
        }
        else if (marker == 0xDB)
        {
            read = read_quant(reader, data, size);
        }
        else if (marker == 0xDD)
        {
            reader->restart = size >= 2 ? read_big16(data) : 0;
        }
        else if (marker == 0xDA)
        {
            read = ++scans <= SCANS_MAX && read_scan(reader, data, size);
        }
        else if (marker == 0xEE && size >= 12 && !memcmp(data, "Adobe", 5))
        {
            reader->rgb = !data[11];
        }
        else if (marker >= 0xC3 && marker <= 0xCF && marker != 0xC8 && marker != 0xCC)
        {
            read = fail(reader, "it is stored in an unusual way");
        }

        if (!read)
            return false;
    }
}

bool jpeg_read(const uint8_t* file, size_t size, int max_side, jpeg_image_t* image, const char** error)
{
    memset(image, 0, sizeof(*image));

    if (size < 4 || file[0] != 0xFF || file[1] != 0xD8)
    {
        if (error)
            *error = "it is not a JPEG";

        return false;
    }

    reader_t* const reader = (reader_t*)codx_calloc(1, sizeof(reader_t));

    if (!reader)
    {
        if (error)
            *error = "out of memory";

        return false;
    }

    reader->at = file + 2;
    reader->end = file + size;

    const bool read = read_parts(reader, max_side) && make_pixels(reader, image);

    if (error)
        *error = reader->error;

    for (component_t& part : reader->components)
    {
        codx_free(part.values);
        codx_free(part.samples);
    }

    codx_free(reader);

    return read;
}

void jpeg_free(jpeg_image_t* image)
{
    codx_free(image->pixels);
    memset(image, 0, sizeof(*image));
}
