#pragma once

inline uintptr_t game_base()
{
    return (uintptr_t)get_base_address();
}

inline uintptr_t game_offset(uintptr_t offset)
{
    return game_base() + offset;
}
