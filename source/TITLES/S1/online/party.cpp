#include "TITLES/S1/includes.hpp"

struct party_patch_t
{
    uintptr_t   address;
    const char* what;
};

static const party_patch_t PARTY_PATCHES[] = {
    { s1_addr::party::PartyGo_privateGate, "start match private match flag" },
    { s1_addr::party::PartyGo_partyGate, "start match party flag" },
    { s1_addr::party::Party_Launch_gate1, "launch gate 1" },
    { s1_addr::party::Party_Launch_gate2, "launch gate 2" },
    { s1_addr::party::Party_Launch_gate3, "launch gate 3" },
    { s1_addr::party::Party_Launch_gate4, "launch gate 4" },
    { s1_addr::party::Party_Launch_gate5, "launch gate 5" },
};

static constexpr uint8_t NOPS[2] = { 0x90, 0x90 };
static constexpr uint8_t CONNECT_NOW[2] = { 0xEB, 0x47 };

bool s1_party_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int applied = 0;

    for (const party_patch_t& patch : PARTY_PATCHES)
    {
        if (patch_code(base + patch.address, NOPS, sizeof(NOPS)))
            ++applied;
        else
            printf("[party] %s could not be patched\n", patch.what);
    }

    const int total = (int)(sizeof(PARTY_PATCHES) / sizeof(PARTY_PATCHES[0]));

    const bool connect = patch_code(base + s1_addr::party::CL_CheckForResend_connectGate, CONNECT_NOW, sizeof(CONNECT_NOW));

    if (!connect)
        printf("[party] the connect gate could not be patched, private matches wait for Demonware playlists\n");

    return applied == total && connect;
}
