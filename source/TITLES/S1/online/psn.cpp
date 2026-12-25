#include "TITLES/S1/includes.hpp"

static const patch_row_t PSN_PATCHES[] = {
    { "Live_CanPlayOnline", s1_addr::online::Live_CanPlayOnline, { 0xC7, 0x06, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 12, "online play is locked" },
    { "Live_GetOnlineRestriction", s1_addr::online::Live_GetOnlineRestriction, { 0xC6, 0x06, 0x01, 0x31, 0xC0, 0xC3 }, 6, "online play asks for PlayStation Plus" },
    { "Live_IsNpUnavailable", s1_addr::online::Live_IsNpUnavailable, { 0x31, 0xC0, 0xC3 }, 3, "online play asks for PlayStation Network" },
    { "Live_IsWaitingForOnlineServices", s1_addr::online::Live_IsWaitingForOnlineServices, { 0x31, 0xC0, 0xC3 }, 3, "Play Online waits on Demonware" },
    { "HostHandle_GetStatus", s1_addr::online::HostHandle_GetStatus, { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 6, "joining a server by address does not work" },
    { "Live_IsUserSignedInToLive", s1_addr::online::Live_IsUserSignedInToLive_compare, { 0x83, 0x3C, 0x01, 0x00, 0x0F, 0x9F, 0xC0 }, 7, "Play Online asks for a PlayStation Network sign-in" },
    { "CL_ToggleSplitscreenPlayer", s1_addr::online::CL_ToggleSplitscreenPlayer_signInJump, { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 }, 6, "a second player has to be signed in to PlayStation Network" },
    { "Live_GetOnlineAddress", s1_addr::online::Live_GetOnlineAddress_stateJump, { 0x90, 0x90 }, 2, "joining a server by address does not work" },
    { "Live_LoggedOffCheck", s1_addr::online::Live_LoggedOffCheck_stateJump, { 0xEB }, 1, "the game shows XBOXLIVE_LOGGEDOFF" },
    { "Party_IsHostWaitingOnMembers", s1_addr::online::Party_IsHostWaitingOnMembers_result, { 0x31, 0xC0, 0x90 }, 3, "START MATCH stays locked" },
    { "net_port", s1_addr::online::NET_Init_netPortDefault, { 0x88, 0x69, 0x00, 0x00 }, 4, "the game port is not 27016" },
    { "OnlineServices_ConnectWait", s1_addr::online::OnlineServices_ConnectWait_start, { 0xE9, 0xDE, 0x00, 0x00, 0x00 }, 5, "Play Online waits 60 seconds for Demonware" },
    { "Live_OnDemonwareDisconnect", s1_addr::online::Live_OnDemonwareDisconnect, { 0xC3 }, 1, "the game shows Demonware connection errors" },
    { "LiveTask_failureCheck", s1_addr::online::LiveTask_failureCheck, { 0xE9, 0x39, 0x01, 0x00, 0x00, 0x90 }, 6, "starting a private match shows XBOXLIVE_LIVEERROR" },
    { "cod_anywhere_showPopup", s1_addr::online::CodAnywhere_showPopupDefault, { 0x00 }, 1, "the Call of Duty account popup can show" },
};

bool s1_psn_install()
{
    return patch_rows_apply("psn", PSN_PATCHES);
}
