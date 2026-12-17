#include "TITLES/H1/includes.hpp"

struct psn_patch_t
{
    const char*   name;
    uintptr_t     address;
    const uint8_t bytes[12];
    size_t        size;
    const char*   effect;
};

static const psn_patch_t PSN_PATCHES[] = {
    { "Live_CanPlayOnline", h1_addr::online::Live_CanPlayOnline, { 0xC7, 0x06, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 12, "online play is always allowed" },
    { "Live_GetOnlineRestriction", h1_addr::online::Live_GetOnlineRestriction, { 0x31, 0xC0, 0xC3 }, 3, "no NP or PlayStation Plus restriction" },
    { "LocalProfile_session", h1_addr::online::LocalProfile_sessionCompare, { 0x83, 0xF8, 0x00, 0x0F, 0x9F, 0xC0 }, 6, "the local profile counts as signed in without PSN" },
    { "Live_ShowPlusUpsell", h1_addr::online::Live_ShowPlusUpsell, { 0x31, 0xC0, 0xC3 }, 3, "the PlayStation Store upsell never opens a PSN sign-in prompt" },
    { "Live_PlusRequired", h1_addr::online::Live_PlusRequired_stateJump, { 0x83, 0xF8, 0x02, 0xEB, 0x3E }, 5, "no PlayStation Plus required popup" },
    { "Live_LoggedOffCheck", h1_addr::online::Live_LoggedOffCheck_stateJump, { 0xE9, 0x20, 0xFD, 0xFF, 0xFF, 0x90 }, 6, "no XBOXLIVE_LOGGEDOFF error without PSN" },
    { "Live_OnDemonwareDisconnect", h1_addr::online::Live_OnDemonwareDisconnect, { 0x31, 0xC0, 0xC3 }, 3, "no Demonware disconnect error" },
    { "Party_IsHostWaitingOnMembers", h1_addr::online::Party_IsHostWaitingOnMembers, { 0x31, 0xC0, 0xC3 }, 3, "the party never waits on members (START MATCH unlocked)" },
    { "LiveTask_failureCheck", h1_addr::online::LiveTask_failureCheck, { 0xE9, 0xD4, 0xFD, 0xFF, 0xFF, 0x90, 0x90, 0x90, 0x90 }, 9, "a Demonware session task that fails is quiet, no EXE_DEMONWARE_DISCONNECT on Private Match" },
    { "HostHandle_GetStatus", h1_addr::online::HostHandle_GetStatus, { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 6, "a server joined by address has a host handle" },
    { "net_port", h1_addr::online::NET_Init_netPortDefault, { 0x88, 0x69, 0x00, 0x00 }, 4, "the game socket opens on 27016 like PC H1-Mod, so only CoD-x and H1-Mod clients can reach it" },
};

static constexpr size_t PSN_PATCH_COUNT = sizeof(PSN_PATCHES) / sizeof(PSN_PATCHES[0]);

static bool g_patched = false;

bool h1_psn_install()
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

bool h1_psn_patched()
{
    return g_patched;
}
