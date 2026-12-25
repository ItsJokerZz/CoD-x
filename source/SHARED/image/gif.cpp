#include "includes.hpp"
#include "SHARED/image/gif.hpp"

static constexpr int CODES_MAX = 4096;
static constexpr int CODE_BITS_MAX = 12;
static constexpr uint32_t OPAQUE = 0xFF000000u;

struct gif_reader_t
{
    const uint8_t* at;
    const uint8_t* end;
    uint32_t       bits;
    int            bit_count;
    int            block_left;
};

struct gif_codes_t
{
    uint16_t before[CODES_MAX];
    uint8_t  last[CODES_MAX];
    uint8_t  stack[CODES_MAX + 1];
};

static uint32_t pair_at(const uint8_t* p)
{
    return (uint32_t)p[0] | (uint32_t)p[1] << 8;
}

static bool skip_blocks(gif_reader_t* reader)
{
    while (reader->at < reader->end)
    {
        const size_t length = *reader->at++;

        if (!length)
            return true;

        if (length > (size_t)(reader->end - reader->at))
            return false;

        reader->at += length;
    }

    return false;
}

static int next_code(gif_reader_t* reader, int width)
{
    while (reader->bit_count < width)
    {
        if (!reader->block_left)
        {
            if (reader->at >= reader->end || !*reader->at)
                return -1;

            reader->block_left = *reader->at++;
        }

        if (reader->at >= reader->end)
            return -1;

        reader->bits |= (uint32_t)*reader->at++ << reader->bit_count;
        reader->bit_count += 8;
        --reader->block_left;
    }

    const int code = (int)(reader->bits & ((1u << width) - 1));

    reader->bits >>= width;
    reader->bit_count -= width;

    return code;
}

static size_t read_codes(gif_reader_t* reader, gif_codes_t* codes, uint8_t* out, size_t count, int root)
{
    const int clear = 1 << root;
    const int stop = clear + 1;
    int width = root + 1;
    int next = clear + 2;
    int previous = -1;
    uint8_t first = 0;
    size_t used = 0;

    for (int i = 0; i < clear; ++i)
        codes->last[i] = (uint8_t)i;

    while (used < count)
    {
        const int code = next_code(reader, width);

        if (code < 0 || code == stop)
            break;

        if (code == clear)
        {
            width = root + 1;
            next = clear + 2;
            previous = -1;
            continue;
        }

        if (code > next || (code == next && previous < 0) || (previous < 0 && code >= clear))
            break;

        int depth = 0;
        int walk = code;

        if (code == next)
        {
            codes->stack[depth++] = first;
            walk = previous;
        }

        while (walk >= clear && depth < CODES_MAX)
        {
            codes->stack[depth++] = codes->last[walk];
            walk = codes->before[walk];
        }

        first = codes->last[walk];
        codes->stack[depth++] = first;

        while (depth && used < count)
            out[used++] = codes->stack[--depth];

        if (previous >= 0 && next < CODES_MAX)
        {
            codes->before[next] = (uint16_t)previous;
            codes->last[next] = first;
            ++next;

            if (next == 1 << width && width < CODE_BITS_MAX)
                ++width;
        }

        previous = code;
    }

    return used;
}

static int row_of(int index, int height, bool woven)
{
    if (!woven)
        return index;

    static constexpr int starts[4] = { 0, 4, 2, 1 };
    static constexpr int steps[4] = { 8, 8, 4, 2 };

    for (int pass = 0; pass < 4; ++pass)
    {
        const int rows = height > starts[pass] ? (height - starts[pass] + steps[pass] - 1) / steps[pass] : 0;

        if (index < rows)
            return starts[pass] + index * steps[pass];

        index -= rows;
    }

    return height - 1;
}

static bool read_frame(gif_reader_t* reader, const uint8_t* colors, int color_count, int clear_color, jpeg_image_t* image, const char** error)
{
    if (reader->end - reader->at < 10)
    {
        *error = "it is cut short";
        return false;
    }

    const int left = (int)pair_at(reader->at);
    const int top = (int)pair_at(reader->at + 2);
    const int width = (int)pair_at(reader->at + 4);
    const int height = (int)pair_at(reader->at + 6);
    const uint8_t flags = reader->at[8];

    reader->at += 9;

    if (flags & 0x80)
    {
        color_count = 2 << (flags & 7);
        colors = reader->at;

        if (reader->end - reader->at <= color_count * 3)
        {
            *error = "it is cut short";
            return false;
        }

        reader->at += color_count * 3;
    }

    const int root = *reader->at++;

    if (!colors || !width || !height || left + width > image->width || top + height > image->height || root < 2 || root > 8)
    {
        *error = "it is damaged";
        return false;
    }

    const size_t count = (size_t)width * (size_t)height;
    gif_codes_t* const codes = (gif_codes_t*)codx_calloc(1, sizeof(gif_codes_t));
    uint8_t* const indexes = (uint8_t*)codx_calloc(count, 1);
    const size_t filled = codes && indexes ? read_codes(reader, codes, indexes, count, root) : 0;

    for (size_t i = 0; i < filled; ++i)
    {
        const int index = indexes[i];
        const int row = row_of((int)(i / (size_t)width), height, (flags & 0x40) != 0);

        if (index == clear_color || index >= color_count)
            continue;

        image->pixels[(size_t)(top + row) * (size_t)image->width + (size_t)left + i % (size_t)width] = OPAQUE | colors[index * 3] | (uint32_t)colors[index * 3 + 1] << 8 | (uint32_t)colors[index * 3 + 2] << 16;
    }

    codx_free(codes);
    codx_free(indexes);

    if (!filled)
        *error = "it has no picture";

    return filled != 0;
}

bool gif_read(const uint8_t* file, size_t size, int max_side, jpeg_image_t* image, const char** error)
{
    static constexpr size_t HEADER = 13;

    *image = {};

    if (size < HEADER || (memcmp(file, "GIF87a", 6) && memcmp(file, "GIF89a", 6)))
    {
        *error = "it is not a GIF";
        return false;
    }

    gif_reader_t reader = { file + HEADER, file + size, 0, 0, 0 };
    const uint8_t* colors = nullptr;
    const int color_count = file[10] & 0x80 ? 2 << (file[10] & 7) : 0;
    int clear_color = -1;

    image->width = (int)pair_at(file + 6);
    image->height = (int)pair_at(file + 8);

    if (!image->width || !image->height || image->width > max_side || image->height > max_side || (size_t)color_count * 3 > size - HEADER)
    {
        *error = "its size is not supported";
        return false;
    }

    if (color_count)
    {
        colors = reader.at;
        reader.at += color_count * 3;
    }

    *error = "it has no picture";

    while (reader.at < reader.end)
    {
        const uint8_t kind = *reader.at++;

        if (kind == 0x21)
        {
            if (reader.end - reader.at > 6 && reader.at[0] == 0xF9 && reader.at[1] == 4)
                clear_color = reader.at[2] & 1 ? reader.at[5] : -1;

            if (reader.at >= reader.end)
                return false;

            ++reader.at;

            if (!skip_blocks(&reader))
                return false;

            continue;
        }

        if (kind != 0x2C)
            return false;

        const size_t count = (size_t)image->width * (size_t)image->height;

        image->pixels = (uint32_t*)codx_malloc(count * sizeof(uint32_t));

        if (!image->pixels)
        {
            *error = "there is not enough memory";
            return false;
        }

        for (size_t i = 0; i < count; ++i)
            image->pixels[i] = OPAQUE;

        if (read_frame(&reader, colors, color_count, clear_color, image, error))
            return true;

        jpeg_free(image);

        return false;
    }

    return false;
}
