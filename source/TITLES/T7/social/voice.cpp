#include "TITLES/T7/includes.hpp"

static constexpr uint8_t NOT_MUTED[] = { 0x31, 0xC0, 0xC3 };

bool t7_voice_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool patched = patch_code(base + t7_addr::network::IsClientMuted, NOT_MUTED, sizeof(NOT_MUTED));

    if (!patched)
        log_warning("voice", "The scoreboard may show every player as muted, a patch failed.");

    return patched;
}
