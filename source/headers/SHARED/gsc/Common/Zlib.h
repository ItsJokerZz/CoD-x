#pragma once

inline constexpr uint16_t g_lengthBase[]    = { 3, 4, 5, 6, 7, 8, 9, 10, 11, 13, 15, 17, 19, 23, 27, 31, 35, 43, 51, 59, 67, 83, 99, 115, 131, 163, 195, 227, 258 };
inline constexpr uint8_t  g_lengthExtra[]   = { 0, 0, 0, 0, 0, 0, 0, 0, 1, 1, 1, 1, 2, 2, 2, 2, 3, 3, 3, 3, 4, 4, 4, 4, 5, 5, 5, 5, 0 };
inline constexpr uint16_t g_distanceBase[]  = { 1, 2, 3, 4, 5, 7, 9, 13, 17, 25, 33, 49, 65, 97, 129, 193, 257, 385, 513, 769, 1025, 1537, 2049, 3073, 4097, 6145, 8193, 12289, 16385, 24577 };
inline constexpr uint8_t  g_distanceExtra[] = { 0, 0, 0, 0, 1, 1, 2, 2, 3, 3, 4, 4, 5, 5, 6, 6, 7, 7, 8, 8, 9, 9, 10, 10, 11, 11, 12, 12, 13, 13 };
inline constexpr uint8_t  g_lengthOrder[]   = { 16, 17, 18, 0, 8, 7, 9, 6, 10, 5, 11, 4, 12, 3, 13, 2, 14, 1, 15 };

inline constexpr int    g_maxCodeBits   = 15;
inline constexpr int    g_literalCodes  = 288;
inline constexpr int    g_distanceCodes = 30;
inline constexpr int    g_endOfBlock    = 256;
inline constexpr size_t g_storedLimit   = 65535;
inline constexpr uint32_t g_adlerBase   = 65521;

struct BitReader {
    const uint8_t* data;
    size_t         size;
    size_t         pos    = 0;
    uint32_t       hold   = 0;
    int            bits   = 0;
    bool           failed = false;

    uint32_t Take(int count)
    {
        while (bits < count) {
            if (pos >= size) {
                failed = true;
                return 0;
            }

            hold |= (uint32_t)data[pos++] << bits;
            bits += 8;
        }

        const uint32_t value = hold & ((1u << count) - 1);

        hold >>= count;
        bits  -= count;
        return value;
    }
};

struct Huffman {
    uint16_t count[g_maxCodeBits + 1] = {};
    uint16_t symbol[g_literalCodes]   = {};

    void Build(const uint8_t* lengths, int total)
    {
        uint16_t offset[g_maxCodeBits + 2] = {};

        for (int i = 0; i < total; i++)
            count[lengths[i]]++;

        count[0] = 0;

        for (int length = 1; length <= g_maxCodeBits; length++)
            offset[length + 1] = offset[length] + count[length];

        for (int i = 0; i < total; i++)
            if (lengths[i])
                symbol[offset[lengths[i]]++] = (uint16_t)i;
    }

    int Decode(BitReader& in) const
    {
        int code  = 0;
        int first = 0;
        int index = 0;

        for (int length = 1; length <= g_maxCodeBits && !in.failed; length++) {
            code |= (int)in.Take(1);

            if (code - count[length] < first)
                return symbol[index + (code - first)];

            index += count[length];
            first  = (first + count[length]) << 1;
            code <<= 1;
        }

        return -1;
    }
};

inline bool InflateBlock(BitReader& in, const Huffman& lengths, const Huffman& distances, std::vector<uint8_t>& out)
{
    while (!in.failed) {
        const int symbol = lengths.Decode(in);

        if (symbol < 0 || symbol > 285)
            return false;
        if (symbol == g_endOfBlock)
            return true;

        if (symbol < g_endOfBlock) {
            out.push_back((uint8_t)symbol);
            continue;
        }

        const size_t length = g_lengthBase[symbol - 257] + in.Take(g_lengthExtra[symbol - 257]);
        const int    code   = distances.Decode(in);

        if (code < 0 || code >= g_distanceCodes)
            return false;

        const size_t distance = g_distanceBase[code] + in.Take(g_distanceExtra[code]);

        if (distance > out.size())
            return false;

        for (size_t i = 0; i < length; i++)
            out.push_back(out[out.size() - distance]);
    }

    return false;
}

inline bool InflateDynamic(BitReader& in, std::vector<uint8_t>& out)
{
    uint8_t   lengths[g_literalCodes + g_distanceCodes + 2] = {};
    uint8_t   order[sizeof(g_lengthOrder)]                  = {};
    const int literals  = (int)in.Take(5) + 257;
    const int distances = (int)in.Take(5) + 1;
    const int codes     = (int)in.Take(4) + 4;
    Huffman   first;
    Huffman   second;
    Huffman   third;

    if (literals > 286 || distances > g_distanceCodes)
        return false;

    for (int i = 0; i < codes; i++)
        order[g_lengthOrder[i]] = (uint8_t)in.Take(3);

    first.Build(order, sizeof(order));

    for (int i = 0; i < literals + distances && !in.failed;) {
        const int symbol = first.Decode(in);

        if (symbol < 0)
            return false;

        if (symbol < 16) {
            lengths[i++] = (uint8_t)symbol;
            continue;
        }

        const uint8_t value  = symbol == 16 && i ? lengths[i - 1] : 0;
        const int     repeat = symbol == 16 ? 3 + (int)in.Take(2) : symbol == 17 ? 3 + (int)in.Take(3) : 11 + (int)in.Take(7);

        if ((symbol == 16 && !i) || i + repeat > literals + distances)
            return false;

        for (int r = 0; r < repeat; r++)
            lengths[i++] = value;
    }

    second.Build(lengths, literals);
    third.Build(lengths + literals, distances);
    return InflateBlock(in, second, third, out);
}

inline bool InflateFixed(BitReader& in, std::vector<uint8_t>& out)
{
    uint8_t lengths[g_literalCodes];
    uint8_t distances[g_distanceCodes];
    Huffman first;
    Huffman second;

    for (int i = 0; i < g_literalCodes; i++)
        lengths[i] = i < 144 ? 8 : i < 256 ? 9 : i < 280 ? 7 : 8;

    for (int i = 0; i < g_distanceCodes; i++)
        distances[i] = 5;

    first.Build(lengths, g_literalCodes);
    second.Build(distances, g_distanceCodes);
    return InflateBlock(in, first, second, out);
}

inline bool InflateStored(BitReader& in, std::vector<uint8_t>& out)
{
    in.hold = 0;
    in.bits = 0;

    const uint32_t length = in.Take(16);
    const uint32_t check  = in.Take(16);

    if (in.failed || (length ^ check) != 0xFFFF || in.pos + length > in.size)
        return false;

    out.insert(out.end(), in.data + in.pos, in.data + in.pos + length);
    in.pos += length;
    return true;
}

inline bool ZlibUnpack(const uint8_t* data, size_t size, std::vector<uint8_t>& out)
{
    if (size < 2)
        return false;

    BitReader in   = { data + 2, size - 2 };
    bool      last = false;

    while (!last && !in.failed) {
        last = in.Take(1) != 0;

        const uint32_t kind = in.Take(2);
        const bool     good = kind == 0 ? InflateStored(in, out) : kind == 1 ? InflateFixed(in, out) : kind == 2 ? InflateDynamic(in, out) : false;

        if (!good)
            return false;
    }

    return !in.failed;
}

inline std::vector<uint8_t> ZlibPack(const std::vector<uint8_t>& data)
{
    std::vector<uint8_t> out = { 0x78, 0x01 };
    uint32_t             low  = 1;
    uint32_t             high = 0;
    size_t               pos  = 0;

    do {
        const size_t length = std::min(data.size() - pos, g_storedLimit);

        out.push_back(pos + length == data.size() ? 1 : 0);
        out.push_back((uint8_t)length);
        out.push_back((uint8_t)(length >> 8));
        out.push_back((uint8_t)~length);
        out.push_back((uint8_t)(~length >> 8));
        out.insert(out.end(), data.begin() + (ptrdiff_t)pos, data.begin() + (ptrdiff_t)(pos + length));
        pos += length;
    } while (pos < data.size());

    for (const uint8_t byte : data) {
        low  = (low + byte) % g_adlerBase;
        high = (high + low) % g_adlerBase;
    }

    for (int shift = 24; shift >= 0; shift -= 8)
        out.push_back((uint8_t)((high << 16 | low) >> shift));

    return out;
}
