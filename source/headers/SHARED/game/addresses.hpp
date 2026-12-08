#pragma once

struct game_addr_t
{
    uintptr_t iw6;
    uintptr_t h1;
    uintptr_t t7;
};

inline uintptr_t game_base()
{
    return (uintptr_t)get_base_address();
}

inline uintptr_t game_offset(uintptr_t offset)
{
    return game_base() + offset;
}

inline uintptr_t resolve_addr(const game_addr_t& addr)
{
    uintptr_t offset = 0;

    switch (g_game)
    {
    case game::IW6:
        offset = addr.iw6;
        break;
    case game::H1:
        offset = addr.h1;
        break;
    case game::T7:
        offset = addr.t7;
        break;
    default:
        break;
    }

    const uintptr_t base = (uintptr_t)get_base_address();

    return offset && base ? base + offset : 0;
}
