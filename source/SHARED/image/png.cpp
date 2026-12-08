#include "includes.hpp"
#include "SHARED/memory/arena.hpp"

static constexpr int FAST_BITS = 9;
static constexpr int FAST_MASK = (1 << FAST_BITS) - 1;
static constexpr int SYMBOLS = 288;
static constexpr uint32_t WINDOW_SIZE = 1u << 16;
static constexpr uint32_t WINDOW_MASK = WINDOW_SIZE - 1;
static constexpr uint64_t FLUSH_AT = 1u << 15;
static constexpr int64_t SUM_LIMIT = 16000000;

static const int PASS_X[7] = { 0, 4, 0, 2, 0, 1, 0 };
static const int PASS_Y[7] = { 0, 0, 4, 0, 2, 0, 1 };
static const int PASS_STEP_X[7] = { 8, 8, 4, 4, 2, 2, 1 };
static const int PASS_STEP_Y[7] = { 8, 8, 8, 4, 4, 2, 2 };

static const uint16_t LENGTH_BASE[31] = { 3,  4,  5,  6,  7,  8,  9,  10, 11,  13,  15,  17,  19,  23, 27, 31,
                                          35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258, 0,  0 };
static const uint8_t LENGTH_EXTRA[31] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0, 0, 0 };
static const uint16_t DISTANCE_BASE[32] = { 1,    2,    3,    4,    5,    7,     9,     13,    17,  25,   33,   49,   65,   97,   129, 193,
                                            257,  385,  513,  769,  1025, 1537,  2049,  3073,  4097, 6145, 8193, 12289, 16385, 24577, 0, 0 };
static const uint8_t DISTANCE_EXTRA[32] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13, 0, 0 };

struct huffman_t
{
    uint16_t fast[1 << FAST_BITS];
    uint16_t first_code[16];
    int      max_code[17];
    uint16_t first_symbol[16];
    uint8_t  size[SYMBOLS];
    uint16_t value[SYMBOLS];
};

struct scaler_t
{
    int       source_width;
    int       source_height;
    int       width;
    int       height;
    uint8_t*  out;
    size_t    stride;
    int*      column_start;
    int*      column_end;
    uint32_t* sums;
    int       row;
    int*      first_column;
    int*      last_column;
    int*      first_row;
    int*      last_row;
};

struct rows_t
{
    const png_image_t* image;
    scaler_t*          scaler;
    int                pass;
    int                pass_width;
    int                pass_height;
    size_t             pass_bytes;
    int                y;
    size_t             filled;
    size_t             bpp;
    uint8_t*           line;
    uint8_t*           prior;
    uint8_t*           rgba;
    bool               started;
    bool               done;
    bool               bad_filter;
};

struct inflater_t
{
    const uint8_t* file;
    size_t         size;
    size_t         chunk;
    const uint8_t* in;
    const uint8_t* in_end;
    bool           dry;
    uint32_t       bits;
    int            bit_count;
    bool           padded_end;
    uint64_t       total;
    uint64_t       flushed;
    rows_t*        rows;
    huffman_t      literals;
    huffman_t      distances;
    uint8_t        window[WINDOW_SIZE];
};

static uint32_t big32(const uint8_t* p)
{
    return ((uint32_t)p[0] << 24) | ((uint32_t)p[1] << 16) | ((uint32_t)p[2] << 8) | p[3];
}

static int reverse16(int n)
{
    n = ((n & 0xAAAA) >> 1) | ((n & 0x5555) << 1);
    n = ((n & 0xCCCC) >> 2) | ((n & 0x3333) << 2);
    n = ((n & 0xF0F0) >> 4) | ((n & 0x0F0F) << 4);
    n = ((n & 0xFF00) >> 8) | ((n & 0x00FF) << 8);
    return n;
}

static int reverse_bits(int value, int bits)
{
    return reverse16(value) >> (16 - bits);
}

static bool build_huffman(huffman_t* h, const uint8_t* lengths, int count)
{
    int sizes[17] = {};
    int next_code[16] = {};

    memset(h->fast, 0, sizeof(h->fast));

    for (int i = 0; i < count; ++i)
        ++sizes[lengths[i]];

    sizes[0] = 0;

    for (int i = 1; i < 16; ++i)
        if (sizes[i] > (1 << i))
            return false;

    int code = 0;
    int symbol = 0;

    for (int i = 1; i < 16; ++i)
    {
        next_code[i] = code;
        h->first_code[i] = (uint16_t)code;
        h->first_symbol[i] = (uint16_t)symbol;
        code += sizes[i];

        if (sizes[i] && code - 1 >= (1 << i))
            return false;

        h->max_code[i] = code << (16 - i);
        code <<= 1;
        symbol += sizes[i];
    }

    h->max_code[16] = 0x10000;

    for (int i = 0; i < count; ++i)
    {
        const int length = lengths[i];

        if (!length)
            continue;

        const int slot = next_code[length] - h->first_code[length] + h->first_symbol[length];

        if (slot >= SYMBOLS)
            return false;

        h->size[slot] = (uint8_t)length;
        h->value[slot] = (uint16_t)i;

        if (length <= FAST_BITS)
        {
            const uint16_t entry = (uint16_t)((length << 9) | i);

            for (int j = reverse_bits(next_code[length], length); j < (1 << FAST_BITS); j += 1 << length)
                h->fast[j] = entry;
        }

        ++next_code[length];
    }

    return true;
}

static int row_start(const scaler_t* s, int row)
{
    return (int)((int64_t)row * s->source_height / s->height);
}

static int row_end(const scaler_t* s, int row)
{
    const int start = row_start(s, row);
    const int end = (int)((int64_t)(row + 1) * s->source_height / s->height);

    return end > start ? end : start + 1;
}

static void add_row(const scaler_t* s, uint32_t* sums, const uint8_t* rgba)
{
    for (int tx = 0; tx < s->width; ++tx)
    {
        uint32_t* sum = sums + (size_t)tx * 4;

        for (int x = s->column_start[tx]; x < s->column_end[tx]; ++x)
        {
            const uint8_t* pixel = rgba + (size_t)x * 4;

            sum[0] += pixel[0];
            sum[1] += pixel[1];
            sum[2] += pixel[2];
            sum[3] += pixel[3];
        }
    }
}

static void finish_row(const scaler_t* s, int row, uint32_t* sums)
{
    const uint32_t rows = (uint32_t)(row_end(s, row) - row_start(s, row));
    uint8_t* destination = s->out + (size_t)row * s->stride;

    for (int tx = 0; tx < s->width; ++tx)
    {
        const uint32_t count = (uint32_t)(s->column_end[tx] - s->column_start[tx]) * rows;
        uint32_t* sum = sums + (size_t)tx * 4;

        for (int c = 0; c < 4; ++c)
        {
            destination[(size_t)tx * 4 + (size_t)c] = (uint8_t)((sum[c] + count / 2) / count);
            sum[c] = 0;
        }
    }
}

static void scale_row(scaler_t* s, int y, const uint8_t* rgba)
{
    while (s->row < s->height)
    {
        if (y < row_start(s, s->row))
            return;

        add_row(s, s->sums, rgba);

        if (y + 1 < row_end(s, s->row))
            return;

        finish_row(s, s->row, s->sums);
        ++s->row;
    }
}

static void scale_pixel(scaler_t* s, int x, int y, const uint8_t* pixel)
{
    if (s->first_column[x] < 0 || s->first_row[y] < 0)
        return;

    for (int ty = s->first_row[y]; ty <= s->last_row[y]; ++ty)
    {
        uint32_t* row = s->sums + (size_t)ty * (size_t)s->width * 4;

        for (int tx = s->first_column[x]; tx <= s->last_column[x]; ++tx)
        {
            uint32_t* sum = row + (size_t)tx * 4;

            sum[0] += pixel[0];
            sum[1] += pixel[1];
            sum[2] += pixel[2];
            sum[3] += pixel[3];
        }
    }
}

static void cover(int* first, int* last, int length, int from, int to, int target)
{
    for (int i = from; i < to && i < length; ++i)
    {
        if (first[i] < 0)
            first[i] = target;

        last[i] = target;
    }
}

static void free_scaler(scaler_t* s)
{
    codx_free(s->column_start);
    codx_free(s->column_end);
    codx_free(s->sums);
    codx_free(s->first_column);
    codx_free(s->last_column);
    codx_free(s->first_row);
    codx_free(s->last_row);
}

static bool make_scaler(scaler_t* s, const png_image_t& image, uint8_t* out, int width, int height, size_t stride)
{
    memset(s, 0, sizeof(*s));

    s->source_width = image.width;
    s->source_height = image.height;
    s->width = width;
    s->height = height;
    s->out = out;
    s->stride = stride;
    s->column_start = (int*)codx_malloc(sizeof(int) * (size_t)width);
    s->column_end = (int*)codx_malloc(sizeof(int) * (size_t)width);
    s->sums = (uint32_t*)codx_calloc((size_t)width * (image.interlaced ? (size_t)height : 1) * 4, sizeof(uint32_t));

    if (!s->column_start || !s->column_end || !s->sums)
        return false;

    for (int tx = 0; tx < width; ++tx)
    {
        const int start = (int)((int64_t)tx * image.width / width);
        const int end = (int)((int64_t)(tx + 1) * image.width / width);

        s->column_start[tx] = start;
        s->column_end[tx] = end > start ? end : start + 1;
    }

    if (!image.interlaced)
        return true;

    s->first_column = (int*)codx_malloc(sizeof(int) * (size_t)image.width);
    s->last_column = (int*)codx_malloc(sizeof(int) * (size_t)image.width);
    s->first_row = (int*)codx_malloc(sizeof(int) * (size_t)image.height);
    s->last_row = (int*)codx_malloc(sizeof(int) * (size_t)image.height);

    if (!s->first_column || !s->last_column || !s->first_row || !s->last_row)
        return false;

    memset(s->first_column, 0xFF, sizeof(int) * (size_t)image.width);
    memset(s->first_row, 0xFF, sizeof(int) * (size_t)image.height);

    for (int tx = 0; tx < width; ++tx)
        cover(s->first_column, s->last_column, image.width, s->column_start[tx], s->column_end[tx], tx);

    for (int ty = 0; ty < height; ++ty)
        cover(s->first_row, s->last_row, image.height, row_start(s, ty), row_end(s, ty), ty);

    return true;
}

static unsigned sample_at(const png_image_t& image, const uint8_t* row, int x, int c)
{
    switch (image.bit_depth)
    {
    case 16:
    {
        const size_t at = ((size_t)x * (size_t)image.channels + (size_t)c) * 2;

        return ((unsigned)row[at] << 8) | row[at + 1];
    }
    case 8:
        return row[(size_t)x * (size_t)image.channels + (size_t)c];
    default:
    {
        const size_t bit = (size_t)x * (size_t)image.bit_depth;

        return (unsigned)(row[bit >> 3] >> (8 - image.bit_depth - (int)(bit & 7))) & ((1u << image.bit_depth) - 1);
    }
    }
}

static uint8_t to_eight(const png_image_t& image, unsigned sample)
{
    switch (image.bit_depth)
    {
    case 16:
        return (uint8_t)(sample >> 8);
    case 4:
        return (uint8_t)(sample * 17);
    case 2:
        return (uint8_t)(sample * 85);
    case 1:
        return (uint8_t)(sample * 255);
    default:
        return (uint8_t)sample;
    }
}

static void decode_pixel(const png_image_t& image, const uint8_t* row, int x, uint8_t* rgba)
{
    switch (image.color_type)
    {
    case 0:
    {
        const unsigned g = sample_at(image, row, x, 0);

        rgba[0] = rgba[1] = rgba[2] = to_eight(image, g);
        rgba[3] = image.has_key && g == image.key[0] ? 0 : 255;
        break;
    }
    case 2:
    {
        const unsigned r = sample_at(image, row, x, 0);
        const unsigned g = sample_at(image, row, x, 1);
        const unsigned b = sample_at(image, row, x, 2);

        rgba[0] = to_eight(image, r);
        rgba[1] = to_eight(image, g);
        rgba[2] = to_eight(image, b);
        rgba[3] = image.has_key && r == image.key[0] && g == image.key[1] && b == image.key[2] ? 0 : 255;
        break;
    }
    case 3:
        memcpy(rgba, image.palette + (size_t)sample_at(image, row, x, 0) * 4, 4);
        break;
    case 4:
        rgba[0] = rgba[1] = rgba[2] = to_eight(image, sample_at(image, row, x, 0));
        rgba[3] = to_eight(image, sample_at(image, row, x, 1));
        break;
    default:
        rgba[0] = to_eight(image, sample_at(image, row, x, 0));
        rgba[1] = to_eight(image, sample_at(image, row, x, 1));
        rgba[2] = to_eight(image, sample_at(image, row, x, 2));
        rgba[3] = to_eight(image, sample_at(image, row, x, 3));
        break;
    }
}

static int paeth(int a, int b, int c)
{
    const int p = a + b - c;
    const int pa = p > a ? p - a : a - p;
    const int pb = p > b ? p - b : b - p;
    const int pc = p > c ? p - c : c - p;

    if (pa <= pb && pa <= pc)
        return a;

    return pb <= pc ? b : c;
}

static bool unfilter(uint8_t filter, uint8_t* row, const uint8_t* prior, size_t bytes, size_t bpp)
{
    switch (filter)
    {
    case 0:
        break;
    case 1:
        for (size_t i = bpp; i < bytes; ++i)
            row[i] = (uint8_t)(row[i] + row[i - bpp]);
        break;
    case 2:
        if (prior)
            for (size_t i = 0; i < bytes; ++i)
                row[i] = (uint8_t)(row[i] + prior[i]);
        break;
    case 3:
        for (size_t i = 0; i < bytes; ++i)
        {
            const int left = i >= bpp ? row[i - bpp] : 0;
            const int up = prior ? prior[i] : 0;

            row[i] = (uint8_t)(row[i] + ((left + up) >> 1));
        }
        break;
    case 4:
        for (size_t i = 0; i < bytes; ++i)
        {
            const int left = i >= bpp ? row[i - bpp] : 0;
            const int up = prior ? prior[i] : 0;
            const int up_left = prior && i >= bpp ? prior[i - bpp] : 0;

            row[i] = (uint8_t)(row[i] + paeth(left, up, up_left));
        }
        break;
    default:
        return false;
    }

    return true;
}

static bool start_pass(rows_t* r, int pass)
{
    const png_image_t& image = *r->image;

    for (; pass < (image.interlaced ? 7 : 1); ++pass)
    {
        int width = image.width;
        int height = image.height;

        if (image.interlaced)
        {
            width = image.width > PASS_X[pass] ? (image.width - PASS_X[pass] + PASS_STEP_X[pass] - 1) / PASS_STEP_X[pass] : 0;
            height = image.height > PASS_Y[pass] ? (image.height - PASS_Y[pass] + PASS_STEP_Y[pass] - 1) / PASS_STEP_Y[pass] : 0;
        }

        if (width > 0 && height > 0)
        {
            r->pass = pass;
            r->pass_width = width;
            r->pass_height = height;
            r->pass_bytes = ((size_t)width * (size_t)image.channels * (size_t)image.bit_depth + 7) / 8;
            r->y = 0;
            r->filled = 0;
            r->started = false;
            return true;
        }
    }

    r->done = true;
    return false;
}

static bool finish_line(rows_t* r)
{
    const png_image_t& image = *r->image;
    uint8_t* row = r->line + 1;

    if (!unfilter(r->line[0], row, r->started ? r->prior + 1 : nullptr, r->pass_bytes, r->bpp))
    {
        r->bad_filter = true;
        return false;
    }

    for (int i = 0; i < r->pass_width; ++i)
        decode_pixel(image, row, i, r->rgba + (size_t)i * 4);

    if (!image.interlaced)
    {
        scale_row(r->scaler, r->y, r->rgba);
    }
    else
    {
        const int y = PASS_Y[r->pass] + r->y * PASS_STEP_Y[r->pass];

        for (int i = 0; i < r->pass_width; ++i)
            scale_pixel(r->scaler, PASS_X[r->pass] + i * PASS_STEP_X[r->pass], y, r->rgba + (size_t)i * 4);
    }

    uint8_t* swap = r->prior;

    r->prior = r->line;
    r->line = swap;
    r->started = true;
    r->filled = 0;

    if (++r->y == r->pass_height)
        start_pass(r, r->pass + 1);

    return true;
}

static bool take_bytes(rows_t* r, const uint8_t* data, size_t count)
{
    while (count)
    {
        if (r->done)
            return false;

        const size_t need = r->pass_bytes + 1 - r->filled;
        const size_t take = count < need ? count : need;

        memcpy(r->line + r->filled, data, take);
        r->filled += take;
        data += take;
        count -= take;

        if (r->filled == r->pass_bytes + 1 && !finish_line(r))
            return false;
    }

    return true;
}

static bool next_data(inflater_t* z)
{
    while (z->chunk + 12 <= z->size)
    {
        const size_t at = z->chunk;
        const uint32_t length = big32(z->file + at);

        if (length > z->size - at - 12)
            break;

        z->chunk = at + 12 + (size_t)length;

        if (!memcmp(z->file + at + 4, "IEND", 4))
            break;

        if (!memcmp(z->file + at + 4, "IDAT", 4) && length)
        {
            z->in = z->file + at + 8;
            z->in_end = z->in + length;
            return true;
        }
    }

    z->chunk = z->size;
    z->dry = true;
    return false;
}

static bool has_input(inflater_t* z)
{
    return z->in < z->in_end || (!z->dry && next_data(z));
}

static uint8_t next_byte(inflater_t* z)
{
    return has_input(z) ? *z->in++ : 0;
}

static void bits_fill(inflater_t* z)
{
    do
    {
        if (z->bits >= (1u << z->bit_count))
        {
            z->in = z->in_end;
            z->dry = true;
            return;
        }

        z->bits |= (uint32_t)next_byte(z) << z->bit_count;
        z->bit_count += 8;
    } while (z->bit_count <= 24);
}

static uint32_t bits_take(inflater_t* z, int count)
{
    if (z->bit_count < count)
        bits_fill(z);

    const uint32_t value = z->bits & ((1u << count) - 1);

    z->bits >>= count;
    z->bit_count -= count;
    return value;
}

static int huffman_decode_slow(inflater_t* z, const huffman_t* h)
{
    const int k = reverse_bits((int)z->bits, 16);
    int length = FAST_BITS + 1;

    while (length < 16 && k >= h->max_code[length])
        ++length;

    if (length >= 16)
        return -1;

    const int slot = (k >> (16 - length)) - h->first_code[length] + h->first_symbol[length];

    if (slot < 0 || slot >= SYMBOLS || h->size[slot] != length)
        return -1;

    z->bits >>= length;
    z->bit_count -= length;
    return h->value[slot];
}

static int huffman_decode(inflater_t* z, const huffman_t* h)
{
    if (z->bit_count < 16)
    {
        if (!has_input(z))
        {
            if (z->padded_end)
                return -1;

            z->padded_end = true;
            z->bit_count += 16;
        }
        else
        {
            bits_fill(z);
        }
    }

    const int entry = h->fast[z->bits & FAST_MASK];

    if (entry)
    {
        const int length = entry >> 9;

        z->bits >>= length;
        z->bit_count -= length;
        return entry & 511;
    }

    return huffman_decode_slow(z, h);
}

static void window_put(inflater_t* z, uint8_t value)
{
    z->window[(uint32_t)z->total & WINDOW_MASK] = value;
    ++z->total;
}

static bool window_flush(inflater_t* z)
{
    while (z->flushed < z->total)
    {
        const uint32_t from = (uint32_t)z->flushed & WINDOW_MASK;
        uint64_t count = z->total - z->flushed;

        if (count > WINDOW_SIZE - from)
            count = WINDOW_SIZE - from;

        if (!take_bytes(z->rows, z->window + from, (size_t)count))
            return false;

        z->flushed += count;
    }

    return true;
}

static bool huffman_block(inflater_t* z)
{
    for (;;)
    {
        if (z->total - z->flushed >= FLUSH_AT && !window_flush(z))
            return false;

        int symbol = huffman_decode(z, &z->literals);

        if (symbol < 0)
            return false;

        if (symbol < 256)
        {
            window_put(z, (uint8_t)symbol);
            continue;
        }

        if (symbol == 256)
            return !(z->padded_end && z->bit_count < 16);

        symbol -= 257;

        if (symbol >= 29)
            return false;

        int length = LENGTH_BASE[symbol];

        if (LENGTH_EXTRA[symbol])
            length += (int)bits_take(z, LENGTH_EXTRA[symbol]);

        symbol = huffman_decode(z, &z->distances);

        if (symbol < 0 || symbol >= 30)
            return false;

        int distance = DISTANCE_BASE[symbol];

        if (DISTANCE_EXTRA[symbol])
            distance += (int)bits_take(z, DISTANCE_EXTRA[symbol]);

        if ((uint64_t)distance > z->total)
            return false;

        uint32_t from = (uint32_t)(z->total - (uint64_t)distance);

        while (length--)
            window_put(z, z->window[from++ & WINDOW_MASK]);
    }
}

static bool dynamic_tables(inflater_t* z)
{
    static const uint8_t ORDER[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

    const int literal_count = (int)bits_take(z, 5) + 257;
    const int distance_count = (int)bits_take(z, 5) + 1;
    const int code_length_count = (int)bits_take(z, 4) + 4;
    const int total = literal_count + distance_count;

    uint8_t code_length_sizes[19] = {};

    for (int i = 0; i < code_length_count; ++i)
        code_length_sizes[ORDER[i]] = (uint8_t)bits_take(z, 3);

    huffman_t code_lengths;

    if (!build_huffman(&code_lengths, code_length_sizes, 19))
        return false;

    uint8_t lengths[286 + 32 + 138];
    int n = 0;

    while (n < total)
    {
        const int c = huffman_decode(z, &code_lengths);

        if (c < 0 || c >= 19)
            return false;

        if (c < 16)
        {
            lengths[n++] = (uint8_t)c;
            continue;
        }

        uint8_t fill = 0;
        int repeat;

        if (c == 16)
        {
            if (n == 0)
                return false;

            repeat = (int)bits_take(z, 2) + 3;
            fill = lengths[n - 1];
        }
        else if (c == 17)
        {
            repeat = (int)bits_take(z, 3) + 3;
        }
        else
        {
            repeat = (int)bits_take(z, 7) + 11;
        }

        if (total - n < repeat)
            return false;

        memset(lengths + n, fill, (size_t)repeat);
        n += repeat;
    }

    return build_huffman(&z->literals, lengths, literal_count) && build_huffman(&z->distances, lengths + literal_count, distance_count);
}

static bool stored_block(inflater_t* z)
{
    if (z->bit_count & 7)
        bits_take(z, z->bit_count & 7);

    uint8_t header[4];
    int k = 0;

    while (z->bit_count > 0 && k < 4)
    {
        header[k++] = (uint8_t)(z->bits & 0xFF);
        z->bits >>= 8;
        z->bit_count -= 8;
    }

    if (z->bit_count < 0)
        return false;

    while (k < 4)
    {
        if (!has_input(z))
            return false;

        header[k++] = *z->in++;
    }

    const int length = header[0] | (header[1] << 8);
    const int inverse = header[2] | (header[3] << 8);

    if (inverse != (length ^ 0xFFFF))
        return false;

    for (int i = 0; i < length; ++i)
    {
        if (!has_input(z))
            return false;

        window_put(z, *z->in++);

        if (z->total - z->flushed >= FLUSH_AT && !window_flush(z))
            return false;
    }

    return true;
}

static bool inflate(inflater_t* z)
{
    const int cmf = next_byte(z);
    const int flags = next_byte(z);
    bool ok = (cmf & 15) == 8 && (cmf * 256 + flags) % 31 == 0 && !(flags & 32);

    for (bool last = false; ok && !last;)
    {
        last = bits_take(z, 1) != 0;

        switch (bits_take(z, 2))
        {
        case 0:
            ok = stored_block(z);
            break;
        case 1:
        {
            uint8_t lengths[288];
            uint8_t distances[32];

            memset(lengths, 8, 144);
            memset(lengths + 144, 9, 112);
            memset(lengths + 256, 7, 24);
            memset(lengths + 280, 8, 8);
            memset(distances, 5, sizeof(distances));
            ok = build_huffman(&z->literals, lengths, 288) && build_huffman(&z->distances, distances, 32) && huffman_block(z);
            break;
        }
        case 2:
            ok = dynamic_tables(z) && huffman_block(z);
            break;
        default:
            ok = false;
            break;
        }
    }

    return ok && window_flush(z);
}

static bool depth_allowed(int color_type, int bit_depth)
{
    switch (color_type)
    {
    case 0:
        return bit_depth == 1 || bit_depth == 2 || bit_depth == 4 || bit_depth == 8 || bit_depth == 16;
    case 3:
        return bit_depth == 1 || bit_depth == 2 || bit_depth == 4 || bit_depth == 8;
    case 2:
    case 4:
    case 6:
        return bit_depth == 8 || bit_depth == 16;
    default:
        return false;
    }
}

static int channels_of(int color_type)
{
    switch (color_type)
    {
    case 0:
    case 3:
        return 1;
    case 2:
        return 3;
    case 4:
        return 2;
    case 6:
        return 4;
    default:
        return 0;
    }
}

static bool image_valid(const png_image_t& image)
{
    return image.file && image.width > 0 && image.height > 0 && image.width <= PNG_MAX_SIDE && image.height <= PNG_MAX_SIDE && depth_allowed(image.color_type, image.bit_depth) &&
        image.channels == channels_of(image.color_type);
}

static bool scale_fits(const png_image_t& image, int width, int height)
{
    const int64_t columns = (image.width + width - 1) / width + 1;
    const int64_t rows = (image.height + height - 1) / height + 1;

    return columns * rows <= SUM_LIMIT;
}

bool png_open(const uint8_t* file, size_t size, png_image_t* image, const char** error)
{
    static const uint8_t SIGNATURE[8] = { 0x89, 'P', 'N', 'G', '\r', '\n', 0x1A, '\n' };

    const char* failure = nullptr;
    const char*& why = error ? *error : failure;

    if (!image)
    {
        why = "nowhere to put the header";
        return false;
    }

    memset(image, 0, sizeof(*image));

    if (!file || size < 8 + 25 || memcmp(file, SIGNATURE, 8) != 0)
    {
        why = "not a PNG file";
        return false;
    }

    for (int i = 0; i < 256; ++i)
        image->palette[i * 4 + 3] = 255;

    bool header = false;
    bool data = false;
    bool palette = false;

    for (size_t at = 8; at + 12 <= size;)
    {
        const uint32_t length = big32(file + at);
        const uint8_t* type = file + at + 4;
        const uint8_t* body = file + at + 8;

        if (length > size - at - 12)
        {
            why = "a chunk runs past the end of the file";
            return false;
        }

        if (!memcmp(type, "IHDR", 4) && length >= 13)
        {
            image->width = (int)big32(body);
            image->height = (int)big32(body + 4);
            image->bit_depth = body[8];
            image->color_type = body[9];

            if (body[10] != 0 || body[11] != 0)
            {
                why = "unknown compression or filter method";
                return false;
            }

            if (body[12] > 1)
            {
                why = "unknown interlace method";
                return false;
            }

            image->interlaced = body[12] == 1;
            header = true;
        }
        else if (!memcmp(type, "PLTE", 4))
        {
            for (uint32_t i = 0; i < length / 3 && i < 256; ++i)
                memcpy(image->palette + i * 4, body + i * 3, 3);

            palette = palette || length >= 3;
        }
        else if (!memcmp(type, "tRNS", 4))
        {
            if (image->color_type == 3)
            {
                for (uint32_t i = 0; i < length && i < 256; ++i)
                    image->palette[i * 4 + 3] = body[i];
            }
            else if (image->color_type == 0 && length >= 2)
            {
                image->has_key = true;
                image->key[0] = (uint16_t)((body[0] << 8) | body[1]);
            }
            else if (image->color_type == 2 && length >= 6)
            {
                image->has_key = true;

                for (int c = 0; c < 3; ++c)
                    image->key[c] = (uint16_t)((body[c * 2] << 8) | body[c * 2 + 1]);
            }
        }
        else if (!memcmp(type, "IDAT", 4))
        {
            data = data || length > 0;
        }
        else if (!memcmp(type, "IEND", 4))
        {
            break;
        }

        at += 12 + (size_t)length;
    }

    if (!header)
    {
        why = "no IHDR chunk";
        return false;
    }

    image->channels = channels_of(image->color_type);

    if (!image->channels)
    {
        why = "unknown color type";
        return false;
    }

    if (!depth_allowed(image->color_type, image->bit_depth))
    {
        why = "a bit depth PNG does not allow for its color type";
        return false;
    }

    if (image->width <= 0 || image->height <= 0 || image->width > PNG_MAX_SIDE || image->height > PNG_MAX_SIDE)
    {
        why = "the picture is larger than 8192x8192";
        return false;
    }

    if (image->color_type == 3 && !palette)
    {
        why = "a palette picture without a palette";
        return false;
    }

    if (!data)
    {
        why = "no IDAT chunk";
        return false;
    }

    image->file = file;
    image->size = size;
    return true;
}

bool png_scale(const png_image_t& image, uint8_t* out, int width, int height, size_t stride, const char** error)
{
    const char* failure = nullptr;
    const char*& why = error ? *error : failure;

    if (!image_valid(image) || !out || width <= 0 || height <= 0 || width > PNG_MAX_SIDE || height > PNG_MAX_SIDE || stride < (size_t)width * 4)
    {
        why = "nothing to scale";
        return false;
    }

    if (!scale_fits(image, width, height))
    {
        why = "that much of a reduction is not supported";
        return false;
    }

    const size_t row_bytes = ((size_t)image.width * (size_t)image.channels * (size_t)image.bit_depth + 7) / 8;
    const size_t pixel_bytes = ((size_t)image.channels * (size_t)image.bit_depth + 7) / 8;

    scaler_t scaler;
    rows_t rows;

    memset(&rows, 0, sizeof(rows));
    rows.image = &image;
    rows.scaler = &scaler;
    rows.bpp = pixel_bytes ? pixel_bytes : 1;
    rows.line = (uint8_t*)codx_malloc(row_bytes + 1);
    rows.prior = (uint8_t*)codx_malloc(row_bytes + 1);
    rows.rgba = (uint8_t*)codx_malloc((size_t)image.width * 4);

    inflater_t* z = (inflater_t*)codx_malloc(sizeof(inflater_t));
    const bool scaling = make_scaler(&scaler, image, out, width, height, stride);
    bool ok = scaling && rows.line && rows.prior && rows.rgba && z;

    if (!ok)
    {
        why = "out of memory";
    }
    else
    {
        start_pass(&rows, 0);
        memset(z, 0, offsetof(inflater_t, window));
        z->file = image.file;
        z->size = image.size;
        z->chunk = 8;
        z->rows = &rows;
        ok = inflate(z) && rows.done;

        if (!ok)
        {
            why = rows.bad_filter ? "a scanline has an unknown filter" : "the image data is corrupt";
        }
        else if (image.interlaced)
        {
            for (int ty = 0; ty < height; ++ty)
                finish_row(&scaler, ty, scaler.sums + (size_t)ty * (size_t)width * 4);
        }
        else if (scaler.row != height)
        {
            why = "the image data is corrupt";
            ok = false;
        }
    }

    codx_free(z);
    codx_free(rows.line);
    codx_free(rows.prior);
    codx_free(rows.rgba);
    free_scaler(&scaler);
    return ok;
}
