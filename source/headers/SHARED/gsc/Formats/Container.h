#pragma once

inline constexpr std::string_view g_packedExtension = ".gscbin";
inline constexpr std::string_view g_stackExtension  = ".stack";
inline constexpr const char*      g_packedName      = "GSC";
inline constexpr size_t           g_packedHeader    = 12;

inline bool HasExtension(std::string_view path, std::string_view extension)
{
    if (path.size() < extension.size())
        return false;

    for (size_t i = 0; i < extension.size(); i++)
        if (tolower((unsigned char)path[path.size() - extension.size() + i]) != extension[i])
            return false;

    return true;
}

inline uint32_t PackedValue(const std::vector<uint8_t>& data, size_t at)
{
    return data[at] | data[at + 1] << 8 | data[at + 2] << 16 | (uint32_t)data[at + 3] << 24;
}

inline std::vector<uint8_t> PackScript(const Binary& binary, const std::string& name)
{
    const std::vector<uint8_t> packed = ZlibPack(binary.stack);
    std::vector<uint8_t>       out(name.begin(), name.end());

    out.push_back(0);

    for (const size_t value : { packed.size(), binary.stack.size(), binary.bytes.size() })
        for (int shift = 0; shift < 32; shift += 8)
            out.push_back((uint8_t)(value >> shift));

    out.insert(out.end(), packed.begin(), packed.end());
    out.insert(out.end(), binary.bytes.begin(), binary.bytes.end());
    return out;
}

inline bool UnpackScript(const std::vector<uint8_t>& data, Binary& binary)
{
    size_t pos = 0;

    while (pos < data.size() && data[pos])
        pos++;

    if (pos + 1 + g_packedHeader > data.size())
        return false;

    const uint32_t packed = PackedValue(data, pos + 1);
    const uint32_t length = PackedValue(data, pos + 5);
    const uint32_t code   = PackedValue(data, pos + 9);
    const size_t   start  = pos + 1 + g_packedHeader;

    if (start + (size_t)packed + code != data.size())
        return false;

    binary.bytes.assign(data.begin() + (ptrdiff_t)(start + packed), data.end());
    binary.stack.clear();
    return ZlibUnpack(data.data() + start, packed, binary.stack) && binary.stack.size() == length;
}
