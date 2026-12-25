#include "TITLES/S1/includes.hpp"

static constexpr size_t GLASS_DEF_COUNT = 0x10;
static constexpr size_t GLASS_DEFS = 0x38;
static constexpr size_t GLASS_PIECES = 0xA8;
static constexpr size_t PIECE_SIZE = 0x38;
static constexpr size_t PIECE_DEF = 0x32;
static constexpr size_t DEF_SIZE = 0x78;
static constexpr size_t DEF_FX0 = 0x50;
static constexpr size_t DEF_FX1 = 0x58;
static constexpr size_t DEF_FX2 = 0x60;

static void* FX_GetGlassPieceFx0_s = nullptr;
static void* FX_GetGlassPieceFx1_s = nullptr;
static void* FX_GetGlassPieceFx2_s = nullptr;
static uintptr_t g_system = 0;

static uint64_t piece_fx(uint32_t piece, size_t field)
{
    const uintptr_t defs = *(const uintptr_t*)(g_system + GLASS_DEFS);
    const uintptr_t pieces = *(const uintptr_t*)(g_system + GLASS_PIECES);
    const uint32_t def_count = *(const uint32_t*)(g_system + GLASS_DEF_COUNT);
    const uintptr_t entry = pieces + PIECE_SIZE * (uintptr_t)piece + PIECE_DEF;

    if (!defs || !pieces || !readable(entry, 1))
        return 0;

    const uint8_t def = *(const uint8_t*)entry;

    if (def >= def_count)
        return 0;

    const uintptr_t at = defs + DEF_SIZE * (uintptr_t)def + field;

    return readable(at, sizeof(uint64_t)) ? *(const uint64_t*)at : 0;
}

static uint64_t FX_GetGlassPieceFx0_d(HOOK_ARGS)
{
    return piece_fx((uint32_t)a1, DEF_FX0);
}

static uint64_t FX_GetGlassPieceFx1_d(HOOK_ARGS)
{
    return piece_fx((uint32_t)a1, DEF_FX1);
}

static uint64_t FX_GetGlassPieceFx2_d(HOOK_ARGS)
{
    return piece_fx((uint32_t)a1, DEF_FX2);
}

bool s1_glass_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    g_system = base + s1_addr::net::fxGlassSystem;

    return HOOK(FX_GetGlassPieceFx0, base + s1_addr::net::FX_GetGlassPieceFx0) && HOOK(FX_GetGlassPieceFx1, base + s1_addr::net::FX_GetGlassPieceFx1) &&
        HOOK(FX_GetGlassPieceFx2, base + s1_addr::net::FX_GetGlassPieceFx2);
}
