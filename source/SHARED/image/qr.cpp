#include "includes.hpp"
#include "SHARED/image/qr.hpp"

static constexpr int BYTE_MODE = 4;
static constexpr int CODEWORDS_MAX = 172;
static constexpr int CORRECTION_MAX = 26;
static constexpr int BLOCKS_MAX = 4;
static constexpr int MASKS = 8;
static constexpr int FORMAT_KEY = 0x5412;
static constexpr int FORMAT_DIVISOR = 0x537;

struct qr_size_t
{
    int total;
    int data;
    int blocks;
    int correction;
};

static constexpr qr_size_t SIZES[] = {
    { 26, 16, 1, 10 },
    { 44, 28, 1, 16 },
    { 70, 44, 1, 26 },
    { 100, 64, 2, 18 },
    { 134, 86, 2, 24 },
    { 172, 108, 4, 16 },
};

struct drawing_t
{
    qr_code_t code;
    bool      fixed[QR_SIDE_MAX][QR_SIDE_MAX];
};

static uint8_t field_multiply(uint8_t a, uint8_t b)
{
    int out = 0;

    for (int i = 7; i >= 0; --i)
    {
        out = (out << 1) ^ ((out >> 7) * 0x11D);
        out ^= ((b >> i) & 1) * a;
    }

    return (uint8_t)out;
}

static void correct(const uint8_t* data, int size, uint8_t* out, int count)
{
    uint8_t divisor[CORRECTION_MAX] = {};
    uint8_t root = 1;

    divisor[count - 1] = 1;

    for (int i = 0; i < count; ++i)
    {
        for (int j = 0; j < count; ++j)
        {
            divisor[j] = field_multiply(divisor[j], root);

            if (j + 1 < count)
                divisor[j] ^= divisor[j + 1];
        }

        root = field_multiply(root, 2);
    }

    memset(out, 0, (size_t)count);

    for (int i = 0; i < size; ++i)
    {
        const uint8_t factor = data[i] ^ out[0];

        memmove(out, out + 1, (size_t)count - 1);
        out[count - 1] = 0;

        for (int j = 0; j < count; ++j)
            out[j] ^= field_multiply(divisor[j], factor);
    }
}

static void put_bits(uint8_t* out, int* at, int value, int count)
{
    for (int i = count - 1; i >= 0; --i, ++*at)
        out[*at / 8] |= (uint8_t)((value >> i & 1) << (7 - *at % 8));
}

static void make_codewords(const char* text, int length, const qr_size_t& size, uint8_t* out)
{
    uint8_t data[CODEWORDS_MAX] = {};
    uint8_t correction[BLOCKS_MAX][CORRECTION_MAX];
    const int block = size.data / size.blocks;
    int at = 0;

    put_bits(data, &at, BYTE_MODE, 4);
    put_bits(data, &at, length, 8);

    for (int i = 0; i < length; ++i)
        put_bits(data, &at, (uint8_t)text[i], 8);

    for (int i = (at + 4 + 7) / 8, pad = 0xEC; i < size.data; ++i, pad ^= 0xEC ^ 0x11)
        data[i] = (uint8_t)pad;

    for (int i = 0; i < size.blocks; ++i)
        correct(data + i * block, block, correction[i], size.correction);

    for (int i = 0; i < block; ++i)
        for (int j = 0; j < size.blocks; ++j)
            *out++ = data[j * block + i];

    for (int i = 0; i < size.correction; ++i)
        for (int j = 0; j < size.blocks; ++j)
            *out++ = correction[j][i];
}

static void set_fixed(drawing_t* drawing, int x, int y, bool dark)
{
    if (x < 0 || y < 0 || x >= drawing->code.side || y >= drawing->code.side)
        return;

    drawing->code.dark[y][x] = dark;
    drawing->fixed[y][x] = true;
}

static int ring(int x, int y)
{
    const int across = x < 0 ? -x : x;
    const int down = y < 0 ? -y : y;

    return across > down ? across : down;
}

static void draw_format(drawing_t* drawing, int mask)
{
    const int side = drawing->code.side;
    int rest = mask;

    for (int i = 0; i < 10; ++i)
        rest = (rest << 1) ^ ((rest >> 9) * FORMAT_DIVISOR);

    const int bits = (mask << 10 | rest) ^ FORMAT_KEY;

    for (int i = 0; i < 15; ++i)
    {
        const bool dark = bits >> i & 1;

        if (i < 8)
            set_fixed(drawing, 8, i < 6 ? i : i + 1, dark);
        else
            set_fixed(drawing, i == 8 ? 7 : 14 - i, 8, dark);

        if (i < 8)
            set_fixed(drawing, side - 1 - i, 8, dark);
        else
            set_fixed(drawing, 8, side - 15 + i, dark);
    }

    set_fixed(drawing, 8, side - 8, true);
}

static void draw_patterns(drawing_t* drawing, int version)
{
    const int side = drawing->code.side;

    for (int i = 0; i < side; ++i)
    {
        set_fixed(drawing, 6, i, i % 2 == 0);
        set_fixed(drawing, i, 6, i % 2 == 0);
    }

    for (int y = -4; y <= 4; ++y)
    {
        for (int x = -4; x <= 4; ++x)
        {
            const bool dark = ring(x, y) != 2 && ring(x, y) != 4;

            set_fixed(drawing, 3 + x, 3 + y, dark);
            set_fixed(drawing, side - 4 + x, 3 + y, dark);
            set_fixed(drawing, 3 + x, side - 4 + y, dark);
        }
    }

    for (int y = -2; version > 1 && y <= 2; ++y)
        for (int x = -2; x <= 2; ++x)
            set_fixed(drawing, side - 7 + x, side - 7 + y, ring(x, y) != 1);

    draw_format(drawing, 0);
}

static void draw_codewords(drawing_t* drawing, const uint8_t* codewords, int count)
{
    const int side = drawing->code.side;
    int at = 0;

    for (int right = side - 1; right >= 1; right -= 2)
    {
        if (right == 6)
            right = 5;

        for (int step = 0; step < side; ++step)
        {
            for (int i = 0; i < 2; ++i)
            {
                const int x = right - i;
                const int y = ((right + 1) & 2) == 0 ? side - 1 - step : step;

                if (drawing->fixed[y][x] || at >= count * 8)
                    continue;

                drawing->code.dark[y][x] = codewords[at / 8] >> (7 - at % 8) & 1;
                ++at;
            }
        }
    }
}

static bool masked(int mask, int x, int y)
{
    switch (mask)
    {
    case 0: return (x + y) % 2 == 0;
    case 1: return y % 2 == 0;
    case 2: return x % 3 == 0;
    case 3: return (x + y) % 3 == 0;
    case 4: return (x / 3 + y / 2) % 2 == 0;
    case 5: return x * y % 2 + x * y % 3 == 0;
    case 6: return (x * y % 2 + x * y % 3) % 2 == 0;
    default: return ((x + y) % 2 + x * y % 3) % 2 == 0;
    }
}

static void apply_mask(drawing_t* drawing, int mask)
{
    for (int y = 0; y < drawing->code.side; ++y)
        for (int x = 0; x < drawing->code.side; ++x)
            if (!drawing->fixed[y][x] && masked(mask, x, y))
                drawing->code.dark[y][x] ^= 1;
}

static int line_penalty(const qr_code_t& code, int line, bool down)
{
    static constexpr int FINDER = 0x5D0;
    static constexpr int FINDER_BACK = 0x05D;
    int run = 0;
    int last = -1;
    int window = 0;
    int out = 0;

    for (int i = 0; i < code.side; ++i)
    {
        const int dark = down ? code.dark[i][line] : code.dark[line][i];

        run = dark == last ? run + 1 : 1;
        last = dark;
        out += run == 5 ? 3 : run > 5 ? 1 : 0;
        window = (window << 1 | dark) & 0x7FF;

        if (i >= 10 && (window == FINDER || window == FINDER_BACK))
            out += 40;
    }

    return out;
}

static int penalty(const qr_code_t& code)
{
    int dark = 0;
    int out = 0;

    for (int y = 0; y < code.side; ++y)
    {
        out += line_penalty(code, y, false) + line_penalty(code, y, true);

        for (int x = 0; x < code.side; ++x)
        {
            const int same = code.dark[y][x];

            dark += same;

            if (x + 1 < code.side && y + 1 < code.side && code.dark[y][x + 1] == same && code.dark[y + 1][x] == same && code.dark[y + 1][x + 1] == same)
                out += 3;
        }
    }

    const int percent = dark * 100 / (code.side * code.side);

    return out + (percent > 50 ? percent - 50 : 50 - percent) / 5 * 10;
}

bool qr_encode(const char* text, qr_code_t* out)
{
    const int length = (int)strlen(text);
    int version = 0;

    for (const qr_size_t& size : SIZES)
    {
        ++version;

        if (length + 2 > size.data)
            continue;

        drawing_t drawing = {};
        uint8_t codewords[CODEWORDS_MAX];
        int best = 0;
        int least = 0;

        drawing.code.side = 17 + version * 4;
        make_codewords(text, length, size, codewords);
        draw_patterns(&drawing, version);
        draw_codewords(&drawing, codewords, size.total);

        for (int mask = 0; mask < MASKS; ++mask)
        {
            apply_mask(&drawing, mask);
            draw_format(&drawing, mask);

            const int score = penalty(drawing.code);

            if (!mask || score < least)
            {
                best = mask;
                least = score;
            }

            apply_mask(&drawing, mask);
        }

        apply_mask(&drawing, best);
        draw_format(&drawing, best);
        *out = drawing.code;

        return true;
    }

    return false;
}
