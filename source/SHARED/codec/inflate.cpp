#include "includes.hpp"

static constexpr int CODE_BITS_MAX = 15;
static constexpr int FAST_BITS = 10;
static constexpr int LITERALS_MAX = 288;
static constexpr int DISTANCES_MAX = 32;
static constexpr int END_OF_BLOCK = 256;
static constexpr uint32_t ZIP_LOCAL = 0x04034B50;
static constexpr uint32_t ZIP_CENTRAL = 0x02014B50;
static constexpr uint32_t ZIP_END = 0x06054B50;
static constexpr size_t ZIP_LOCAL_SIZE = 30;
static constexpr size_t ZIP_CENTRAL_SIZE = 46;
static constexpr size_t ZIP_END_SIZE = 22;
static constexpr size_t ZIP_COMMENT_MAX = 0xFFFF;
static constexpr int ZIP_STORED = 0;
static constexpr int ZIP_DEFLATED = 8;
static constexpr size_t GZIP_HEAD = 10;
static constexpr size_t GZIP_TAIL = 8;

static uint32_t read_u16(const uint8_t* at)
{
    return (uint32_t)(at[0] | (at[1] << 8));
}

struct codes_t
{
    uint16_t counts[CODE_BITS_MAX + 1];
    uint16_t symbols[LITERALS_MAX];
    uint16_t fast[1 << FAST_BITS];
};

struct inflate_t
{
    const uint8_t* in;
    size_t         in_size;
    size_t         in_at;
    uint8_t*       out;
    size_t         out_size;
    size_t         out_at;
    uint64_t       bits;
    int            bit_count;
    bool           failed;
    codes_t        literals;
    codes_t        distances;
};

static void fill(inflate_t* z)
{
    while (z->bit_count <= 56 && z->in_at < z->in_size)
    {
        z->bits |= (uint64_t)z->in[z->in_at++] << z->bit_count;
        z->bit_count += 8;
    }
}

static uint32_t take(inflate_t* z, int count)
{
    if (z->bit_count < count)
        fill(z);

    if (z->bit_count < count)
    {
        z->failed = true;
        return 0;
    }

    const uint32_t value = (uint32_t)(z->bits & ((1ull << count) - 1));

    z->bits >>= count;
    z->bit_count -= count;

    return value;
}

static bool codes_build(codes_t* codes, const uint8_t* lengths, int count)
{
    uint16_t offsets[CODE_BITS_MAX + 2] = {};
    uint32_t next[CODE_BITS_MAX + 2] = {};
    int room = 1;

    memset(codes, 0, sizeof(*codes));

    for (int i = 0; i < count; ++i)
        ++codes->counts[lengths[i]];

    codes->counts[0] = 0;

    for (int bits = 1; bits <= CODE_BITS_MAX; ++bits)
    {
        room = room * 2 - codes->counts[bits];

        if (room < 0)
            return false;

        offsets[bits + 1] = (uint16_t)(offsets[bits] + codes->counts[bits]);
        next[bits + 1] = (next[bits] + codes->counts[bits]) << 1;
    }

    for (int i = 0; i < count; ++i)
    {
        const int bits = lengths[i];

        if (!bits)
            continue;

        codes->symbols[offsets[bits]++] = (uint16_t)i;

        uint32_t code = next[bits]++;

        if (bits > FAST_BITS)
            continue;

        uint32_t turned = 0;

        for (int bit = 0; bit < bits; ++bit, code >>= 1)
            turned = (turned << 1) | (code & 1);

        for (uint32_t at = turned; at < (1u << FAST_BITS); at += 1u << bits)
            codes->fast[at] = (uint16_t)((bits << 12) | i);
    }

    return true;
}

static int next_symbol(inflate_t* z, const codes_t& codes)
{
    if (z->bit_count < CODE_BITS_MAX)
        fill(z);

    const uint16_t quick = codes.fast[z->bits & ((1 << FAST_BITS) - 1)];

    if (quick)
    {
        const int bits = quick >> 12;

        if (bits > z->bit_count)
        {
            z->failed = true;
            return -1;
        }

        z->bits >>= bits;
        z->bit_count -= bits;

        return quick & 0xFFF;
    }

    int code = 0;
    int first = 0;
    int index = 0;

    for (int bits = 1; bits <= CODE_BITS_MAX; ++bits)
    {
        code |= (int)take(z, 1);

        if (z->failed)
            return -1;

        const int count = codes.counts[bits];

        if (code - count < first)
            return codes.symbols[index + code - first];

        index += count;
        first = (first + count) << 1;
        code <<= 1;
    }

    z->failed = true;

    return -1;
}

static bool stored_block(inflate_t* z)
{
    take(z, z->bit_count % 8);

    const uint32_t size = take(z, 16);
    const uint32_t turned = take(z, 16);

    if (z->failed || size != (turned ^ 0xFFFF))
        return false;

    z->in_at -= (size_t)z->bit_count / 8;
    z->bits = 0;
    z->bit_count = 0;

    if (z->in_size - z->in_at < size || z->out_size - z->out_at < size)
        return false;

    memcpy(z->out + z->out_at, z->in + z->in_at, size);
    z->in_at += size;
    z->out_at += size;

    return true;
}

static bool coded_block(inflate_t* z)
{
    static constexpr uint16_t LENGTHS[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
    static constexpr uint8_t LENGTH_BITS[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
    static constexpr uint16_t DISTANCES[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
    static constexpr uint8_t DISTANCE_BITS[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };

    for (;;)
    {
        const int symbol = next_symbol(z, z->literals);

        if (z->failed)
            return false;

        if (symbol == END_OF_BLOCK)
            return true;

        if (symbol < END_OF_BLOCK)
        {
            if (z->out_at >= z->out_size)
                return false;

            z->out[z->out_at++] = (uint8_t)symbol;
            continue;
        }

        if (symbol > END_OF_BLOCK + 29)
            return false;

        const size_t length = LENGTHS[symbol - END_OF_BLOCK - 1] + take(z, LENGTH_BITS[symbol - END_OF_BLOCK - 1]);
        const int far = next_symbol(z, z->distances);

        if (z->failed || far < 0 || far > 29)
            return false;

        const size_t distance = DISTANCES[far] + take(z, DISTANCE_BITS[far]);

        if (z->failed || distance > z->out_at || z->out_size - z->out_at < length)
            return false;

        for (size_t i = 0; i < length; ++i, ++z->out_at)
            z->out[z->out_at] = z->out[z->out_at - distance];
    }
}

static bool fixed_codes(inflate_t* z)
{
    uint8_t lengths[LITERALS_MAX];

    for (int i = 0; i < LITERALS_MAX; ++i)
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;

    if (!codes_build(&z->literals, lengths, LITERALS_MAX))
        return false;

    memset(lengths, 5, 30);

    return codes_build(&z->distances, lengths, 30);
}

static bool sent_codes(inflate_t* z)
{
    static constexpr uint8_t ORDER[19] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

    const int literals = (int)take(z, 5) + 257;
    const int distances = (int)take(z, 5) + 1;
    const int sent = (int)take(z, 4) + 4;
    uint8_t lengths[LITERALS_MAX + DISTANCES_MAX] = {};

    if (z->failed || literals > 286 || distances > 30)
        return false;

    for (int i = 0; i < sent; ++i)
        lengths[ORDER[i]] = (uint8_t)take(z, 3);

    if (z->failed || !codes_build(&z->literals, lengths, 19))
        return false;

    memset(lengths, 0, sizeof(lengths));

    for (int at = 0; at < literals + distances;)
    {
        const int symbol = next_symbol(z, z->literals);

        if (z->failed)
            return false;

        if (symbol < 16)
        {
            lengths[at++] = (uint8_t)symbol;
            continue;
        }

        if (symbol == 16 && !at)
            return false;

        const uint8_t value = symbol == 16 ? lengths[at - 1] : 0;
        const int repeat = symbol == 16 ? 3 + (int)take(z, 2) : symbol == 17 ? 3 + (int)take(z, 3) : 11 + (int)take(z, 7);

        if (z->failed || at + repeat > literals + distances)
            return false;

        for (int i = 0; i < repeat; ++i)
            lengths[at++] = value;
    }

    return codes_build(&z->distances, lengths + literals, distances) && codes_build(&z->literals, lengths, literals);
}

static bool run(inflate_t* z)
{
    bool last = false;

    while (!last)
    {
        last = take(z, 1) != 0;

        const uint32_t kind = take(z, 2);

        if (z->failed || kind == 3)
            return false;

        if (kind == 0)
        {
            if (!stored_block(z))
                return false;

            continue;
        }

        if (!(kind == 1 ? fixed_codes(z) : sent_codes(z)) || !coded_block(z))
            return false;
    }

    return true;
}

bool inflate_raw(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, size_t* written)
{
    inflate_t* const z = (inflate_t*)codx_malloc(sizeof(inflate_t));

    if (!z)
        return false;

    memset(z, 0, sizeof(*z));
    z->in = in;
    z->in_size = in_size;
    z->out = out;
    z->out_size = out_size;

    const bool ok = run(z);

    *written = z->out_at;
    codx_free(z);

    return ok;
}

bool gzip_unpack(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, size_t* written)
{
    if (in_size < GZIP_HEAD + GZIP_TAIL || in[0] != 0x1F || in[1] != 0x8B || in[2] != ZIP_DEFLATED)
        return false;

    const uint8_t flags = in[3];
    size_t at = GZIP_HEAD;

    if (flags & 4)
        at += 2 + (size_t)(in[at] | (in[at + 1] << 8));

    for (const uint8_t text : { (uint8_t)8, (uint8_t)16 })
    {
        if (!(flags & text))
            continue;

        while (at < in_size && in[at])
            ++at;

        ++at;
    }

    if (flags & 2)
        at += 2;

    return at + GZIP_TAIL < in_size && inflate_raw(in + at, in_size - at - GZIP_TAIL, out, out_size, written);
}

struct zip_entry_t
{
    const uint8_t* data;
    size_t         packed;
    size_t         size;
    int            method;
};

static bool first_entry(const uint8_t* in, size_t in_size, zip_entry_t* entry)
{
    if (in_size < ZIP_END_SIZE)
        return false;

    const size_t lowest = in_size > ZIP_END_SIZE + ZIP_COMMENT_MAX ? in_size - ZIP_END_SIZE - ZIP_COMMENT_MAX : 0;
    size_t end = in_size - ZIP_END_SIZE;

    while (read_u32(in + end) != ZIP_END)
        if (end-- == lowest)
            return false;

    const size_t central = read_u32(in + end + 16);

    if (central + ZIP_CENTRAL_SIZE > in_size || read_u32(in + central) != ZIP_CENTRAL)
        return false;

    const size_t local = read_u32(in + central + 42);

    if (local + ZIP_LOCAL_SIZE > in_size || read_u32(in + local) != ZIP_LOCAL)
        return false;

    const size_t start = local + ZIP_LOCAL_SIZE + read_u16(in + local + 26) + read_u16(in + local + 28);

    entry->method = read_u16(in + central + 10);
    entry->packed = read_u32(in + central + 20);
    entry->size = read_u32(in + central + 24);
    entry->data = in + start;

    return start <= in_size && in_size - start >= entry->packed;
}

bool zip_first_size(const uint8_t* in, size_t in_size, size_t* size)
{
    zip_entry_t entry;

    if (!first_entry(in, in_size, &entry))
        return false;

    *size = entry.size;

    return true;
}

bool zip_first(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, size_t* written)
{
    zip_entry_t entry;

    if (!first_entry(in, in_size, &entry) || entry.size > out_size)
        return false;

    if (entry.method == ZIP_DEFLATED)
        return inflate_raw(entry.data, entry.packed, out, entry.size, written) && *written == entry.size;

    if (entry.method != ZIP_STORED || entry.packed != entry.size)
        return false;

    memcpy(out, entry.data, entry.size);
    *written = entry.size;

    return true;
}
