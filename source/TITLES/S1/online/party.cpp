#include "TITLES/S1/includes.hpp"

static const patch_row_t PARTY_PATCHES[] = {
    { "PartyGo_privateGate", s1_addr::party::PartyGo_privateGate, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "PartyGo_partyGate", s1_addr::party::PartyGo_partyGate, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "Party_Launch_gate1", s1_addr::party::Party_Launch_gate1, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "Party_Launch_gate2", s1_addr::party::Party_Launch_gate2, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "Party_Launch_gate3", s1_addr::party::Party_Launch_gate3, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "Party_Launch_gate4", s1_addr::party::Party_Launch_gate4, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "Party_Launch_gate5", s1_addr::party::Party_Launch_gate5, { 0x90, 0x90 }, 2, "matches cannot start without Demonware" },
    { "CL_CheckForResend_connectGate", s1_addr::party::CL_CheckForResend_connectGate, { 0xEB, 0x47 }, 2, "private matches wait for Demonware playlists" },
};

bool s1_party_install()
{
    return patch_rows_apply("party", PARTY_PATCHES);
}
