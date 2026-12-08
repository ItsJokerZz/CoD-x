#include "TITLES/IW6/includes.hpp"

struct psn_patch_t
{
    const char*   name;
    uintptr_t     address;
    const uint8_t bytes[12];
    size_t        size;
    const char*   effect;
};

static const psn_patch_t PSN_PATCHES[] = {
    { "Live_CanPlayOnline", iw6_addr::online::Live_CanPlayOnline, { 0xC7, 0x06, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 12, "online play is always allowed" },
    { "Live_GetOnlineRestriction", iw6_addr::online::Live_GetOnlineRestriction, { 0xC6, 0x06, 0x01, 0x31, 0xC0, 0xC3 }, 6, "no NP or PlayStation Plus restriction" },
    { "Live_IsNpUnavailable", iw6_addr::online::Live_IsNpUnavailable, { 0x31, 0xC0, 0xC3 }, 3, "NP never reads as unavailable" },
    { "HostHandle_GetStatus", iw6_addr::online::HostHandle_GetStatus, { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 6, "a server joined by address has a host handle" },
    { "Live_IsUserSignedInToLive", iw6_addr::online::Live_IsUserSignedInToLive_compare, { 0x83, 0x3C, 0x01, 0x00, 0x0F, 0x9F, 0xC0 }, 7, "Live state 1 counts as signed in (2 never comes without PSN)" },
    { "Live_GetOnlineAddress", iw6_addr::online::Live_GetOnlineAddress_stateJump, { 0x90, 0x90 }, 2, "the online address lookup works without a Demonware session" },
    { "Live_LoggedOffCheck", iw6_addr::online::Live_LoggedOffCheck_stateJump, { 0xEB }, 1, "no XBOXLIVE_LOGGEDOFF error at Live state 1" },
    { "Party_IsHostWaitingOnMembers", iw6_addr::online::Party_IsHostWaitingOnMembers_result, { 0x31, 0xC0, 0x90 }, 3, "the party never waits on members (START MATCH unlocked)" },
    { "net_port", iw6_addr::online::NET_Init_netPortDefault, { 0x88, 0x69, 0x00, 0x00 }, 4, "the game socket opens on 27016 like PC IW6x, so only CoD-x and IW6x clients can reach it" },
    { "cod_anywhere_showPopup", iw6_addr::online::CodAnywhere_showPopupDefault, { 0x00 }, 1, "the Call of Duty account popup never shows" },
};

static constexpr size_t PSN_PATCH_COUNT = sizeof(PSN_PATCHES) / sizeof(PSN_PATCHES[0]);

static bool g_patched = false;

bool iw6_psn_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    size_t applied = 0;

    for (const psn_patch_t& patch : PSN_PATCHES)
    {
        if (patch_code(base + patch.address, patch.bytes, patch.size))
            ++applied;
        else
            printf("[psn] %s could not be patched: %s stays off\n", patch.name, patch.effect);
    }

    g_patched = applied == PSN_PATCH_COUNT;

    printf("[psn] %zu of %zu PSN gate patches applied (online play allowed, no Plus/NP restriction, Live state 1 is signed in, party and online-address guards off, net_port 27016)\n", applied, PSN_PATCH_COUNT);

    return g_patched;
}

bool iw6_psn_patched()
{
    return g_patched;
}
