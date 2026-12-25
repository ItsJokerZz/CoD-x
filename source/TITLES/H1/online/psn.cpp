#include "TITLES/H1/includes.hpp"

static const patch_row_t PSN_PATCHES[] = {
    { "Live_CanPlayOnline", h1_addr::online::Live_CanPlayOnline, { 0xC7, 0x06, 0x00, 0x00, 0x00, 0x00, 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 12, "online play is locked" },
    { "Live_GetOnlineRestriction", h1_addr::online::Live_GetOnlineRestriction, { 0x31, 0xC0, 0xC3 }, 3, "online play asks for PlayStation Plus" },
    { "LocalProfile_session", h1_addr::online::LocalProfile_sessionCompare, { 0x83, 0xF8, 0x00, 0x0F, 0x9F, 0xC0 }, 6, "menus ask for a PlayStation Network sign-in" },
    { "Live_ShowPlusUpsell", h1_addr::online::Live_ShowPlusUpsell, { 0x31, 0xC0, 0xC3 }, 3, "the PlayStation Store can ask for a sign-in" },
    { "Live_PlusRequired", h1_addr::online::Live_PlusRequired_stateJump, { 0x83, 0xF8, 0x02, 0xEB, 0x3E }, 5, "the PlayStation Plus popup can show" },
    { "CL_ToggleSplitscreenPlayer", h1_addr::online::CL_ToggleSplitscreenPlayer_signInJump, { 0xEB }, 1, "a second player has to be signed in to PlayStation Network" },
    { "CL_CheckSplitscreenOnlineStats", h1_addr::online::CL_CheckSplitscreenOnlineStats_signInJump, { 0xE9, 0x95, 0x00, 0x00, 0x00, 0x90 }, 6, "a second player may never join the lobby" },
    { "Live_LoggedOffCheck", h1_addr::online::Live_LoggedOffCheck_stateJump, { 0xE9, 0x20, 0xFD, 0xFF, 0xFF, 0x90 }, 6, "the game shows XBOXLIVE_LOGGEDOFF" },
    { "Live_OnDemonwareDisconnect", h1_addr::online::Live_OnDemonwareDisconnect, { 0x31, 0xC0, 0xC3 }, 3, "the game shows Demonware connection errors" },
    { "Party_IsHostWaitingOnMembers", h1_addr::online::Party_IsHostWaitingOnMembers, { 0x31, 0xC0, 0xC3 }, 3, "START MATCH stays locked" },
    { "LiveTask_failureCheck", h1_addr::online::LiveTask_failureCheck, { 0xE9, 0xD4, 0xFD, 0xFF, 0xFF, 0x90, 0x90, 0x90, 0x90 }, 9, "starting a private match shows a Demonware error" },
    { "HostHandle_GetStatus", h1_addr::online::HostHandle_GetStatus, { 0xB8, 0x01, 0x00, 0x00, 0x00, 0xC3 }, 6, "joining a server by address does not work" },
    { "net_port", h1_addr::online::NET_Init_netPortDefault, { 0x88, 0x69, 0x00, 0x00 }, 4, "the game port is not 27016" },
};

bool h1_psn_install()
{
    return patch_rows_apply("psn", PSN_PATCHES);
}
