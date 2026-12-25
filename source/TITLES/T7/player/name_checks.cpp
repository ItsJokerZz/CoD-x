#include "TITLES/T7/includes.hpp"

static constexpr uint64_t CHAR_MASK = 0x3D01C3C24Full;
static constexpr uint64_t OFFENSIVE_MASK = 0xC070F01BCull;
static constexpr uint8_t SKIP_BRANCH[] = { 0x90, 0x90 };
static constexpr uint8_t ALWAYS_BRANCH[] = { 0xE9, 0x92, 0x00, 0x00, 0x00, 0x90 };
static constexpr uint8_t RETURN[] = { 0xC3 };

bool t7_names_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    size_t applied = 0;

    if (patch_value<uint64_t>(base + t7_addr::input::Keyboard_charMask, CHAR_MASK))
        ++applied;

    if (patch_value<uint64_t>(base + t7_addr::input::Keyboard_offensiveMask, OFFENSIVE_MASK))
        ++applied;

    if (patch_code(base + t7_addr::input::Keyboard_clanCharsBranch, SKIP_BRANCH, sizeof(SKIP_BRANCH)))
        ++applied;

    if (patch_code(base + t7_addr::input::Keyboard_clanReservedBranch, ALWAYS_BRANCH, sizeof(ALWAYS_BRANCH)))
        ++applied;

    if (patch_code(base + t7_addr::input::ClanTag_Verify, RETURN, sizeof(RETURN)))
        ++applied;

    if (applied != 5)
        log_warning("names", "Some names may still be refused, only %zu of 5 patches were applied.", applied);

    return applied == 5;
}
