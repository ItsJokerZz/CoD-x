#include "SHARED/codec/deflate.hpp"

#include <string.h>

static constexpr int WINDOW = 32768;
static constexpr int WINDOW_MASK = WINDOW - 1;
static constexpr int HASH_BITS = 15;
static constexpr int HASH_SIZE = 1 << HASH_BITS;
static constexpr int MIN_MATCH = 3;
static constexpr int MAX_MATCH = 258;
static constexpr int MAX_CHAIN = 64;
static constexpr int GOOD_MATCH = 128;
static constexpr uint32_t BLOCK_TOKENS = 1u << 16;
static constexpr int LITERALS = 286;
static constexpr int DISTANCES = 30;
static constexpr int LENGTH_CODES = 19;
static constexpr int END_BLOCK = 256;
static constexpr int MAX_BITS = 15;
static constexpr int MAX_LENGTH_BITS = 7;
static constexpr size_t STORED_MAX = 65535;
static constexpr uint32_t ADLER_MOD = 65521;

static const uint16_t LENGTH_BASE[29] = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
static const uint8_t LENGTH_EXTRA[29] = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
static const uint16_t DISTANCE_BASE[30] = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193,
    12289, 16385, 24577 };
static const uint8_t DISTANCE_EXTRA[30] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
static const uint8_t LENGTH_ORDER[LENGTH_CODES] = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

struct tree_t
{
    uint32_t freq[LITERALS];
    uint8_t  bits[LITERALS];
    uint16_t code[LITERALS];
};

struct work_t
{
    int32_t  head[HASH_SIZE];
    int32_t  prev[WINDOW];
    uint32_t tokens[BLOCK_TOKENS];
    tree_t   literal;
    tree_t   distance;
    tree_t   lengths;
    uint32_t leaf_freq[LITERALS];
    uint16_t leaf_symbol[LITERALS];
    uint32_t node_freq[LITERALS];
    int16_t  parent[2 * LITERALS];
    uint8_t  runs[LITERALS + DISTANCES];
    uint8_t  run_extra[LITERALS + DISTANCES];
    uint8_t  sequence[LITERALS + DISTANCES];
};

struct bits_t
{
    uint8_t* out;
    size_t   capacity;
    size_t   used;
    uint64_t buffer;
    int      count;
    bool     overflow;
};

static void put_bits(bits_t* b, uint32_t value, int count)
{
    b->buffer |= (uint64_t)value << b->count;
    b->count += count;

    while (b->count >= 8)
    {
        if (b->used < b->capacity)
            b->out[b->used++] = (uint8_t)b->buffer;
        else
            b->overflow = true;

        b->buffer >>= 8;
        b->count -= 8;
    }
}

static void flush_bits(bits_t* b)
{
    if (b->count > 0)
        put_bits(b, 0, 8 - b->count);
}

static void put_byte(bits_t* b, uint8_t value)
{
    if (b->used < b->capacity)
        b->out[b->used++] = value;
    else
        b->overflow = true;
}

static uint32_t reverse(uint32_t code, int bits)
{
    uint32_t out = 0;

    for (int i = 0; i < bits; ++i)
    {
        out = (out << 1) | (code & 1);
        code >>= 1;
    }

    return out;
}

static void sort_leaves(work_t* w, int count)
{
    for (int i = 1; i < count; ++i)
    {
        const uint32_t freq = w->leaf_freq[i];
        const uint16_t symbol = w->leaf_symbol[i];
        int j = i - 1;

        while (j >= 0 && (w->leaf_freq[j] > freq || (w->leaf_freq[j] == freq && w->leaf_symbol[j] > symbol)))
        {
            w->leaf_freq[j + 1] = w->leaf_freq[j];
            w->leaf_symbol[j + 1] = w->leaf_symbol[j];
            --j;
        }

        w->leaf_freq[j + 1] = freq;
        w->leaf_symbol[j + 1] = symbol;
    }
}

static int build_once(work_t* w, tree_t* t, int symbols, const uint32_t* freq)
{
    int leaves = 0;

    for (int s = 0; s < symbols; ++s)
    {
        t->bits[s] = 0;

        if (freq[s])
        {
            w->leaf_freq[leaves] = freq[s];
            w->leaf_symbol[leaves] = (uint16_t)s;
            ++leaves;
        }
    }

    if (leaves == 1)
    {
        t->bits[w->leaf_symbol[0]] = 1;
        return 1;
    }

    sort_leaves(w, leaves);

    int leaf = 0;
    int node_first = 0;
    int nodes = 0;

    for (int i = 0; i < 2 * leaves; ++i)
        w->parent[i] = -1;

    for (int merged = 0; merged < leaves - 1; ++merged)
    {
        int pick[2];

        for (int k = 0; k < 2; ++k)
        {
            if (leaf < leaves && (node_first >= nodes || w->leaf_freq[leaf] <= w->node_freq[node_first]))
                pick[k] = leaf++;
            else
                pick[k] = leaves + node_first++;
        }

        const uint32_t a = pick[0] < leaves ? w->leaf_freq[pick[0]] : w->node_freq[pick[0] - leaves];
        const uint32_t b = pick[1] < leaves ? w->leaf_freq[pick[1]] : w->node_freq[pick[1] - leaves];

        w->node_freq[nodes] = a + b;
        w->parent[pick[0]] = (int16_t)(leaves + nodes);
        w->parent[pick[1]] = (int16_t)(leaves + nodes);
        ++nodes;
    }

    int longest = 0;

    for (int i = 0; i < leaves; ++i)
    {
        int depth = 0;

        for (int at = i; w->parent[at] >= 0; at = w->parent[at])
            ++depth;

        t->bits[w->leaf_symbol[i]] = (uint8_t)depth;

        if (depth > longest)
            longest = depth;
    }

    return longest;
}

static void build_tree(work_t* w, tree_t* t, int symbols, int limit)
{
    uint32_t freq[LITERALS];

    memcpy(freq, t->freq, sizeof(uint32_t) * (size_t)symbols);

    while (build_once(w, t, symbols, freq) > limit)
        for (int s = 0; s < symbols; ++s)
            if (freq[s])
                freq[s] = (freq[s] >> 1) | 1;

    int count[MAX_BITS + 2] = {};

    for (int s = 0; s < symbols; ++s)
        ++count[t->bits[s]];

    count[0] = 0;

    uint32_t next[MAX_BITS + 2] = {};
    uint32_t code = 0;

    for (int bits = 1; bits <= MAX_BITS; ++bits)
    {
        code = (code + (uint32_t)count[bits - 1]) << 1;
        next[bits] = code;
    }

    for (int s = 0; s < symbols; ++s)
    {
        const int bits = t->bits[s];

        t->code[s] = bits ? (uint16_t)reverse(next[bits]++, bits) : 0;
    }
}

static int length_code(int length)
{
    int low = 0;
    int high = 28;

    while (low < high)
    {
        const int middle = (low + high + 1) / 2;

        if (LENGTH_BASE[middle] <= length)
            low = middle;
        else
            high = middle - 1;
    }

    return low;
}

static int distance_code(int distance)
{
    int low = 0;
    int high = 29;

    while (low < high)
    {
        const int middle = (low + high + 1) / 2;

        if (DISTANCE_BASE[middle] <= distance)
            low = middle;
        else
            high = middle - 1;
    }

    return low;
}

static void ensure_two(uint32_t* freq, int symbols)
{
    int used = 0;

    for (int s = 0; s < symbols; ++s)
        if (freq[s])
            ++used;

    for (int s = 0; used < 2 && s < symbols; ++s)
    {
        if (!freq[s])
        {
            freq[s] = 1;
            ++used;
        }
    }
}

static void write_block(work_t* w, bits_t* b, uint32_t token_count, bool last)
{
    memset(w->literal.freq, 0, sizeof(w->literal.freq));
    memset(w->distance.freq, 0, sizeof(w->distance.freq));
    memset(w->lengths.freq, 0, sizeof(w->lengths.freq));

    for (uint32_t i = 0; i < token_count; ++i)
    {
        const uint32_t token = w->tokens[i];
        const uint32_t length = token >> 16;

        if (!length)
        {
            ++w->literal.freq[token & 0xFF];
            continue;
        }

        ++w->literal.freq[257 + length_code((int)length)];
        ++w->distance.freq[distance_code((int)(token & 0xFFFF) + 1)];
    }

    w->literal.freq[END_BLOCK] = 1;
    ensure_two(w->literal.freq, LITERALS);
    ensure_two(w->distance.freq, DISTANCES);
    build_tree(w, &w->literal, LITERALS, MAX_BITS);
    build_tree(w, &w->distance, DISTANCES, MAX_BITS);

    int hlit = LITERALS;

    while (hlit > 257 && !w->literal.bits[hlit - 1])
        --hlit;

    int hdist = DISTANCES;

    while (hdist > 1 && !w->distance.bits[hdist - 1])
        --hdist;

    int total = 0;

    for (int s = 0; s < hlit; ++s)
        w->sequence[total++] = w->literal.bits[s];

    for (int s = 0; s < hdist; ++s)
        w->sequence[total++] = w->distance.bits[s];

    int runs = 0;

    for (int i = 0; i < total;)
    {
        const uint8_t value = w->sequence[i];
        int run = 1;

        while (i + run < total && w->sequence[i + run] == value)
            ++run;

        if (!value && run >= 3)
        {
            const int take = run > 138 ? 138 : run;

            w->runs[runs] = take >= 11 ? 18 : 17;
            w->run_extra[runs++] = (uint8_t)(take >= 11 ? take - 11 : take - 3);
            i += take;
            continue;
        }

        if (value && run >= 4)
        {
            w->runs[runs] = value;
            w->run_extra[runs++] = 0;

            const int take = run - 1 > 6 ? 6 : run - 1;

            w->runs[runs] = 16;
            w->run_extra[runs++] = (uint8_t)(take - 3);
            i += 1 + take;
            continue;
        }

        w->runs[runs] = value;
        w->run_extra[runs++] = 0;
        ++i;
    }

    for (int r = 0; r < runs; ++r)
        ++w->lengths.freq[w->runs[r]];

    ensure_two(w->lengths.freq, LENGTH_CODES);
    build_tree(w, &w->lengths, LENGTH_CODES, MAX_LENGTH_BITS);

    int hclen = LENGTH_CODES;

    while (hclen > 4 && !w->lengths.bits[LENGTH_ORDER[hclen - 1]])
        --hclen;

    put_bits(b, last ? 1u : 0u, 1);
    put_bits(b, 2, 2);
    put_bits(b, (uint32_t)(hlit - 257), 5);
    put_bits(b, (uint32_t)(hdist - 1), 5);
    put_bits(b, (uint32_t)(hclen - 4), 4);

    for (int i = 0; i < hclen; ++i)
        put_bits(b, w->lengths.bits[LENGTH_ORDER[i]], 3);

    for (int r = 0; r < runs; ++r)
    {
        const uint8_t code = w->runs[r];

        put_bits(b, w->lengths.code[code], w->lengths.bits[code]);

        if (code == 16)
            put_bits(b, w->run_extra[r], 2);
        else if (code == 17)
            put_bits(b, w->run_extra[r], 3);
        else if (code == 18)
            put_bits(b, w->run_extra[r], 7);
    }

    for (uint32_t i = 0; i < token_count; ++i)
    {
        const uint32_t token = w->tokens[i];
        const uint32_t length = token >> 16;

        if (!length)
        {
            put_bits(b, w->literal.code[token & 0xFF], w->literal.bits[token & 0xFF]);
            continue;
        }

        const int lc = length_code((int)length);
        const int distance = (int)(token & 0xFFFF) + 1;
        const int dc = distance_code(distance);

        put_bits(b, w->literal.code[257 + lc], w->literal.bits[257 + lc]);
        put_bits(b, length - LENGTH_BASE[lc], LENGTH_EXTRA[lc]);
        put_bits(b, w->distance.code[dc], w->distance.bits[dc]);
        put_bits(b, (uint32_t)(distance - DISTANCE_BASE[dc]), DISTANCE_EXTRA[dc]);
    }

    put_bits(b, w->literal.code[END_BLOCK], w->literal.bits[END_BLOCK]);
}

static uint32_t hash_at(const uint8_t* data)
{
    const uint32_t value = (uint32_t)data[0] | ((uint32_t)data[1] << 8) | ((uint32_t)data[2] << 16);

    return (value * 2654435761u) >> (32 - HASH_BITS);
}

static void insert(work_t* w, const uint8_t* data, size_t size, size_t pos)
{
    if (pos + MIN_MATCH > size)
        return;

    const uint32_t h = hash_at(data + pos);

    w->prev[pos & WINDOW_MASK] = w->head[h];
    w->head[h] = (int32_t)pos;
}

static int longest_match(const work_t* w, const uint8_t* data, size_t size, size_t pos, int* distance)
{
    if (pos + MIN_MATCH > size)
        return 0;

    const size_t limit = size - pos < (size_t)MAX_MATCH ? size - pos : (size_t)MAX_MATCH;
    int best = 0;
    int32_t candidate = w->head[hash_at(data + pos)];

    for (int chain = 0; candidate >= 0 && chain < MAX_CHAIN; ++chain)
    {
        const size_t from = (size_t)candidate;

        if (pos - from > (size_t)WINDOW)
            break;

        if (data[from + (size_t)best] == data[pos + (size_t)best])
        {
            size_t length = 0;

            while (length < limit && data[from + length] == data[pos + length])
                ++length;

            if ((int)length > best)
            {
                best = (int)length;
                *distance = (int)(pos - from);

                if (length >= limit || best >= GOOD_MATCH)
                    break;
            }
        }

        const int32_t next = w->prev[from & WINDOW_MASK];

        if (next >= candidate)
            break;

        candidate = next;
    }

    return best >= MIN_MATCH ? best : 0;
}

static uint32_t adler32(const uint8_t* data, size_t size)
{
    uint32_t a = 1;
    uint32_t b = 0;

    while (size)
    {
        const size_t run = size < 5552 ? size : 5552;

        for (size_t i = 0; i < run; ++i)
        {
            a += data[i];
            b += a;
        }

        a %= ADLER_MOD;
        b %= ADLER_MOD;
        data += run;
        size -= run;
    }

    return (b << 16) | a;
}

static size_t stored(const uint8_t* data, size_t size, uint8_t* out, size_t capacity)
{
    bits_t b = { out, capacity, 0, 0, 0, false };

    put_byte(&b, 0x78);
    put_byte(&b, 0x01);

    size_t pos = 0;

    do
    {
        const size_t run = size - pos < STORED_MAX ? size - pos : STORED_MAX;
        const bool last = pos + run >= size;

        put_byte(&b, last ? 1 : 0);
        put_byte(&b, (uint8_t)run);
        put_byte(&b, (uint8_t)(run >> 8));
        put_byte(&b, (uint8_t)~run);
        put_byte(&b, (uint8_t)(~run >> 8));

        for (size_t i = 0; i < run; ++i)
            put_byte(&b, data[pos + i]);

        pos += run;
    } while (pos < size);

    const uint32_t check = adler32(data, size);

    for (int i = 3; i >= 0; --i)
        put_byte(&b, (uint8_t)(check >> (8 * i)));

    return b.overflow ? 0 : b.used;
}

size_t zlib_store(const uint8_t* data, size_t size, uint8_t* out, size_t capacity)
{
    return stored(data, size, out, capacity);
}

size_t deflate_work_size()
{
    return sizeof(work_t);
}

size_t zlib_bound(size_t size)
{
    return size + size / 4 + 5 * (size / STORED_MAX + 1) + 1024;
}

size_t zlib_compress(const uint8_t* data, size_t size, uint8_t* out, size_t capacity, void* work)
{
    work_t* const w = (work_t*)work;
    bits_t b = { out, capacity, 0, 0, 0, false };

    put_byte(&b, 0x78);
    put_byte(&b, 0x9C);

    for (int i = 0; i < HASH_SIZE; ++i)
        w->head[i] = -1;

    uint32_t tokens = 0;
    size_t pos = 0;

    if (!size)
    {
        put_bits(&b, 1, 1);
        put_bits(&b, 1, 2);
        put_bits(&b, 0, 7);
    }

    while (pos < size)
    {
        int distance = 0;
        const int length = longest_match(w, data, size, pos, &distance);

        if (length)
        {
            w->tokens[tokens++] = ((uint32_t)length << 16) | (uint32_t)(distance - 1);

            for (int i = 0; i < length; ++i)
                insert(w, data, size, pos + (size_t)i);

            pos += (size_t)length;
        }
        else
        {
            w->tokens[tokens++] = data[pos];
            insert(w, data, size, pos);
            ++pos;
        }

        if (tokens == BLOCK_TOKENS || pos >= size)
        {
            write_block(w, &b, tokens, pos >= size);
            tokens = 0;

            if (b.overflow)
                break;
        }
    }

    flush_bits(&b);

    const uint32_t check = adler32(data, size);

    for (int i = 3; i >= 0; --i)
        put_byte(&b, (uint8_t)(check >> (8 * i)));

    const size_t plain = size + 5 * (size / STORED_MAX + 1) + 6;

    if (b.overflow || b.used > plain)
        return stored(data, size, out, capacity);

    return b.used;
}
