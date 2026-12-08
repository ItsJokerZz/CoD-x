#pragma once

inline bool EndsWith(std::string_view text, std::string_view end)
{
    return text.size() >= end.size() && text.compare(text.size() - end.size(), end.size(), end) == 0;
}

inline bool StartsWith(std::string_view text, std::string_view start)
{
    return text.size() >= start.size() && text.compare(0, start.size(), start) == 0;
}
