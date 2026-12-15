#include "TITLES/S1/includes.hpp"

struct psn_patch_t
{
    const char*   name;
    uintptr_t     address;
    const uint8_t bytes[12];
    size_t        size;
    const char*   effect;
};

static const psn_patch_t PSN_PATCHES[] = {
    { "Live_CanPlayOnline", s1_addr::online::Live_CanPlayOnline, { 0xC7, 0x06, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 12, "online play is always allowed" },
    { "Live_GetOnlineRestriction", s1_addr::online::Live_GetOnlineRestriction, { 0xC6, 0x06, 0x01, 0x31, 0xC0, 0xC3 }, 6, "no NP or PlayStation Plus restriction" },
    { "Live_IsNpUnavailable", s1_addr::online::Live_IsNpUnavailable, { 0x31, 0xC0, 0xC3 }, 3, "NP never reads as unavailable" },
    { "Live_IsWaitingForOnlineServices", s1_addr::online::Live_IsWaitingForOnlineServices, { 0x31, 0xC0, 0xC3 }, 3, "Play Online never waits on Demonware" },
    { "HostHandle_GetStatus", s1_addr::online::HostHandle_GetStatus, { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 6, "a server joined by address has a host handle" },
    { "Live_IsUserSignedInToLive", s1_addr::online::Live_IsUserSignedInToLive_compare, { 0x83, 0x3C, 0x01, 0x00, 0x0F, 0x9F, 0xC0 }, 7, "Live state 1 counts as signed in (2 never comes without PSN)" },
    { "Live_GetOnlineAddress", s1_addr::online::Live_GetOnlineAddress_stateJump, { 0x90, 0x90 }, 2, "the online address lookup works without a Demonware session" },
    { "Live_LoggedOffCheck", s1_addr::online::Live_LoggedOffCheck_stateJump, { 0xEB }, 1, "no XBOXLIVE_LOGGEDOFF error at Live state 1" },
    { "Party_IsHostWaitingOnMembers", s1_addr::online::Party_IsHostWaitingOnMembers_result, { 0x31, 0xC0, 0x90 }, 3, "the party never waits on members (START MATCH unlocked)" },
    { "net_port", s1_addr::online::NET_Init_netPortDefault, { 0x88, 0x69, 0x00, 0x00 }, 4, "the game socket opens on 27016 like PC S1x, so only CoD-x and S1x clients can reach it" },
    { "OnlineServices_ConnectWait", s1_addr::online::OnlineServices_ConnectWait_start, { 0xE9, 0xDE, 0x00, 0x00, 0x00 }, 5, "connecting to online services finishes at once instead of waiting 60 s for a Demonware login" },
    { "Live_OnDemonwareDisconnect", s1_addr::online::Live_OnDemonwareDisconnect, { 0xC3 }, 1, "no \"Communication with the Activision servers has been interrupted\" error, as BOIII does" },
    { "LiveTask_failureCheck", s1_addr::online::LiveTask_failureCheck, { 0xE9, 0x39, 0x01, 0x00, 0x00, 0x90 }, 6, "a Demonware session task that fails is quiet like IW6's, no XBOXLIVE_LIVEERROR on Private Match" },
    { "cod_anywhere_showPopup", s1_addr::online::CodAnywhere_showPopupDefault, { 0x00 }, 1, "the Call of Duty account popup never shows" },
};

static constexpr size_t PSN_PATCH_COUNT = sizeof(PSN_PATCHES) / sizeof(PSN_PATCHES[0]);

static bool g_patched = false;

bool s1_psn_install()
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

    return g_patched;
}

bool s1_psn_patched()
{
    return g_patched;
}
