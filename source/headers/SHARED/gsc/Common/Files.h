#pragma once

using GscReadText   = bool (*)(const char* path, std::string& text);
using GscReadBinary = bool (*)(const std::string& name, Binary& binary);

inline GscReadText   g_gscReadText   = nullptr;
inline GscReadBinary g_gscReadBinary = nullptr;

inline bool ReadText(const char* path, std::string& text)
{
    return g_gscReadText && path && g_gscReadText(path, text);
}

inline bool LoadBinary(const std::string& path, Format format, Binary& binary)
{
    if (!IsIw(format) || !g_gscReadBinary)
        return false;

    std::string name = path;

    if (EndsWith(name, g_packedExtension))
        name.resize(name.size() - g_packedExtension.size());

    return g_gscReadBinary(name, binary);
}
