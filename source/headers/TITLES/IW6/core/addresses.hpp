#pragma once

namespace iw6_addr
{
    namespace console
    {
        inline constexpr uintptr_t Cbuf_AddText = 0x359360;
        inline constexpr uintptr_t Com_Error = 0x379A40;
        inline constexpr uintptr_t Sys_Error = 0x3413C0;
        inline constexpr uintptr_t DB_OpenZoneFile = 0x488A90;
        inline constexpr uintptr_t DB_LoadXFile = 0x20BCA0;
        inline constexpr uintptr_t DB_UnloadXZone = 0x265090;
        inline constexpr uintptr_t DB_CreateDefaultEntry = 0x260950;
        inline constexpr uintptr_t g_assetTypeNames = 0x34E0AD0;
        inline constexpr uintptr_t Cmd_Exec_f = 0x35A880;
        inline constexpr uintptr_t cmd_textArray = 0x6051A00;
        inline constexpr uintptr_t cmd_functions = 0x6057C88;
        inline constexpr uintptr_t Com_Frame_Try_Block_Function = 0x37B610;
        inline constexpr uintptr_t Dvar_FindVar = 0x47A680;
        inline constexpr uintptr_t Dvar_RegisterBool = 0x47B820;
        inline constexpr uintptr_t Dvar_SetString = 0x47C8E0;
        inline constexpr uintptr_t dvar_modifiedFlags = 0x34FE6E8;
        inline constexpr uintptr_t Dvar_RegisterString = 0x47BFD0;
        inline constexpr uintptr_t Dvar_SetVariant = 0x47B300;
        inline constexpr uintptr_t Dvar_Reset = 0x47D650;
        inline constexpr uintptr_t Dvar_SetBoolFromSource = 0x47C130;
        inline constexpr uintptr_t Dvar_SetFromStringByNameFromSource = 0x47D430;
        inline constexpr uintptr_t dvarHashTable = 0x6C2A9F0;
        inline constexpr uintptr_t playerKeys = 0x34FE618;
        inline constexpr uintptr_t controllerClients = 0x3B559E0;
        inline constexpr uintptr_t gamepadTable = 0x1C500C0;
        inline constexpr uintptr_t keyNames = 0x34DEF20;
        inline constexpr uintptr_t bindCommands = 0x34DFE70;
    }

    namespace input
    {
        inline constexpr uintptr_t CL_KeyEvent = 0x1C7450;
        inline constexpr uintptr_t CL_ExecBinding = 0x1C4730;
        inline constexpr uintptr_t CL_ControllerIndexFromClientNum = 0x206270;
        inline constexpr uintptr_t CL_LocalClientNumFromControllerIndex = 0x2061C0;
        inline constexpr uintptr_t Key_GetCommandAssignmentInternal = 0x1C8220;
        inline constexpr uintptr_t Key_KeynumToString = 0x1C6AC0;
        inline constexpr uintptr_t Sys_ShowKeyboard = 0x457C10;
        inline constexpr uintptr_t IsGamepadEnabled_slot = 0x34DBE58;
        inline constexpr uintptr_t CL_CharEvent = 0x1C7D80;
        inline constexpr uintptr_t LUI_SetTableString = 0xAB780;
        inline constexpr uintptr_t luiClients = 0x39E05D0;
        inline constexpr uintptr_t Com_SetLocalizedErrorMessage = 0x379960;
        inline constexpr uintptr_t LUI_OpenMenu = 0x445D50;
        inline constexpr uintptr_t LUI_MouseMove = 0xBDE70;
        inline constexpr uintptr_t LUI_BeginEvent = 0xAB570;
        inline constexpr uintptr_t LUI_SetTableInt = 0xAB9E0;
        inline constexpr uintptr_t LUI_SetTableBool = 0xAB9B0;
        inline constexpr uintptr_t LUI_EndEvent = 0xAB7E0;
        inline constexpr uintptr_t luaVM = 0x392A2E0;
        inline constexpr uintptr_t clientActive = 0x3A59B60;
        inline constexpr uintptr_t kButtons = 0xB6DD20;
        inline constexpr uintptr_t clientUIActives = 0xB6E270;
        inline constexpr uintptr_t vidConfig = 0x3A5AC00;
        inline constexpr uintptr_t frameMsec = 0x3B38B50;
        inline constexpr uintptr_t frameTime = 0x62B1C30;
    }

    namespace server
    {
        inline constexpr uintptr_t sv_running = 0x62B1B88;
        inline constexpr uintptr_t svs_clientCount = 0x26DC38C;
        inline constexpr uintptr_t svs_clients = 0x26DC390;
        inline constexpr uintptr_t SV_StartMapForParty = 0x3E20E0;
        inline constexpr uintptr_t SV_MapRestart = 0x3E25F0;
        inline constexpr uintptr_t SV_KickClientNum = 0x3E2880;
        inline constexpr uintptr_t BotSettings_GetTeamLimit = 0x1074A0;
        inline constexpr uintptr_t BotSettings_SetTeamLimit = 0x1074C0;
        inline constexpr uintptr_t SV_GameSendServerCommand = 0x3E8510;
        inline constexpr uintptr_t ClientCommand = 0x2D9630;
        inline constexpr uintptr_t sv_cmd_args = 0x6031948;
        inline constexpr uintptr_t SV_BindNotify = 0x35A640;
        inline constexpr uintptr_t SV_GetProtocolVersion = 0x477C40;
        inline constexpr uintptr_t sv_checksum = 0x2736A88;
        inline constexpr uintptr_t DDL_GetVersion = 0x4738E0;
        inline constexpr uintptr_t DDL_GetChecksum = 0x4738F0;
    }

    namespace serve
    {
        inline constexpr uintptr_t SV_ExecuteClientMessage = 0x3E6BC0;
        inline constexpr uintptr_t SV_SendClientGameState = 0x3E6F90;
        inline constexpr uintptr_t SV_SendClientGameState_nextReturn = 0x3E7279;
        inline constexpr uintptr_t SV_SendClientGameState_indexReturn = 0x3E728F;
        inline constexpr uintptr_t SV_BeginClientMessage = 0x3FB650;
        inline constexpr uintptr_t SV_WriteSnapshotToClient = 0x3F9EB0;
        inline constexpr uintptr_t SV_EndClientMessage = 0x3FB720;
        inline constexpr uintptr_t SV_SendMessageToClient = 0x3FB2F0;
        inline constexpr uintptr_t SV_WriteServerCommand = 0x3FB190;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate = 0x38A610;
        inline constexpr uintptr_t MSG_ReadDeltaKey = 0x37FDB0;
        inline constexpr uintptr_t MSG_ReadDeltaUsercmdKey_buttonsReturn = 0x380ABF;
        inline constexpr uintptr_t MSG_WriteOneBit = 0x37EB40;
        inline constexpr uintptr_t MSG_WriteZeroBit = 0x37EB00;
        inline constexpr uintptr_t MSG_HuffmanCompress = 0x37ED30;
        inline constexpr uintptr_t MSG_HuffmanDecompress = 0x37ED90;
        inline constexpr uintptr_t Huff_offsetTransmit = 0x37E640;
        inline constexpr uintptr_t Huff_offsetReceive = 0x37E6C0;
        inline constexpr uintptr_t MSG_WriteDeltaEntity_tables = 0x389E0D;
        inline constexpr uintptr_t MSG_WriteDeltaArchived_tables = 0x38A1F8;
        inline constexpr uintptr_t MSG_WriteDeltaHud_tables = 0x38A43F;
        inline constexpr uintptr_t MSG_WriteDeltaObjective_tables = 0x38A562;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_tables1 = 0x38A6EC;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_tables2 = 0x38AF9C;
        inline constexpr uintptr_t MSG_WriteDeltaAgents_tables = 0x38BF25;
    }

    namespace client
    {
        inline constexpr uintptr_t connectionStatus = 0xB6E2E0;
        inline constexpr uintptr_t cls_remoteMap = 0x3A5B938;
        inline constexpr uintptr_t CG_DeployServerCommand = 0x185880;
        inline constexpr uintptr_t StringTable_SetDvarFromRandomRow = 0x443B70;
        inline constexpr uintptr_t Dvar_SetStringByName = 0x47D2C0;
        inline constexpr uintptr_t cgArray = 0x3A2BA38;
    }

    namespace party
    {
        inline constexpr uintptr_t PartyGo_sessionGate = 0x1CE754;
        inline constexpr uintptr_t PartyGo_partyGate = 0x1CE75F;
        inline constexpr uintptr_t Party_Launch_gate1 = 0x1F2C20;
        inline constexpr uintptr_t Party_Launch_gate2 = 0x1F2C2C;
        inline constexpr uintptr_t Party_Launch_gate3 = 0x1F2C38;
        inline constexpr uintptr_t Party_Launch_gate4 = 0x1F2C44;
        inline constexpr uintptr_t NP_Tick = 0x33C8D0;
        inline constexpr uintptr_t NP_GetController = 0x2064B0;
        inline constexpr uintptr_t Party_Update = 0x1EE5D0;
        inline constexpr uintptr_t Party_Main = 0x3B418B0;
        inline constexpr uintptr_t Party_Lobby = 0x3B4DA58;
        inline constexpr uintptr_t LiveTask_failureCheck = 0x4048D4;
        inline constexpr uintptr_t CL_SyncSlot = 0x175D0;
        inline constexpr uintptr_t CL_SyncSlots = 0xAEFD50;
        inline constexpr uintptr_t SV_DirectConnect_partyCheck = 0x3E4D68;
        inline constexpr uintptr_t SV_DirectConnect_onlineCheck = 0x3E4DEC;
    }

    namespace online
    {
        inline constexpr uintptr_t Live_CanPlayOnline = 0x33B750;
        inline constexpr uintptr_t Live_GetLocalClientName = 0x33DDA0;
        inline constexpr uintptr_t signinUsers = 0x1C50480;
        inline constexpr uintptr_t Live_SignInUser = 0x33F710;
        inline constexpr uintptr_t LiveNp_Requests = 0x343ED0;
        inline constexpr uintptr_t LiveNp_Requests_end = 0x34A420;
        inline constexpr uintptr_t Live_IsProfanity = 0x204CA0;
        inline constexpr uintptr_t Keyboard_Update_characterCheck = 0x457FDE;
        inline constexpr uintptr_t Live_GetOnlineRestriction = 0x33B5F0;
        inline constexpr uintptr_t Live_IsNpUnavailable = 0x33B5D0;
        inline constexpr uintptr_t Live_IsUserSignedInToLive_compare = 0x33DD52;
        inline constexpr uintptr_t CL_ToggleSplitscreenPlayer_signInJump = 0x20807A;
        inline constexpr uintptr_t Live_GetOnlineAddress_stateJump = 0x342DF8;
        inline constexpr uintptr_t Live_LoggedOffCheck_stateJump = 0x401BC7;
        inline constexpr uintptr_t Party_IsHostWaitingOnMembers_result = 0xCCA42;
        inline constexpr uintptr_t HostHandle_GetStatus = 0x4E8F80;
        inline constexpr uintptr_t NET_Init_netPortDefault = 0x342923;
        inline constexpr uintptr_t CodAnywhere_showPopupDefault = 0x413CAF;
        inline constexpr uintptr_t liveUsers = 0x1C50480;
        inline constexpr uintptr_t npExtraState = 0x5A41F70;
        inline constexpr uintptr_t npPlusState = 0x5A41FB0;
        inline constexpr uintptr_t npAvailabilityState = 0x5A42080;
        inline constexpr uintptr_t dwDisabledA = 0x7417F70;
        inline constexpr uintptr_t dwDisabledB = 0x7417F71;
        inline constexpr uintptr_t dwSuppressed = 0x7017462;
    }

    namespace content
    {
        inline constexpr uintptr_t Content_HavePack = 0x478110;
        inline constexpr uintptr_t Content_MapCountGate = 0x540420;
        inline constexpr uintptr_t Content_HavePackByName = 0x4805E0;
        inline constexpr uintptr_t Content_PartyPacks = 0x477E90;
        inline constexpr uintptr_t Content_PartyHasPack = 0x478DD0;
        inline constexpr uintptr_t Entitlement_IsIdUnlocked = 0x52BEE0;
        inline constexpr uintptr_t UCD_IsRegistered = 0x4173A0;
        inline constexpr uintptr_t Store_IsReady = 0x533970;
        inline constexpr uintptr_t StringTable_GetColumnValueForRow = 0x473650;
        inline constexpr uintptr_t StringTable_FindRow = 0x473590;
        inline constexpr uintptr_t emptyString = 0x86562A;
        inline constexpr uintptr_t Unlock_IsItemAvailable = 0x36BEC0;
        inline constexpr uintptr_t Unlock_IsItemAvailable_end = 0x36C150;
        inline constexpr uintptr_t Unlock_MeetsRequirements = 0x36AF80;
        inline constexpr uintptr_t Unlock_MeetsRequirements_pastTitlesLow = 0x36B0B4;
        inline constexpr uintptr_t Unlock_MeetsRequirements_pastTitlesHigh = 0x36B0FA;
        inline constexpr uintptr_t loadoutSlotsLow = 0x362E70;
        inline constexpr uintptr_t loadoutSlotsHigh = 0x373214;
        inline constexpr uintptr_t Camo_IsUnlocked = 0x370480;
        inline constexpr uintptr_t SL_GetString = 0x39D6D0;
        inline constexpr uintptr_t Clan_GetLevel = 0x521BE0;
        inline constexpr uintptr_t ClanWars_GetRewardCount = 0x5280C0;
        inline constexpr uintptr_t ClanWars_GetPoints = 0x528100;
        inline constexpr uintptr_t ClanWars_GetHeldNodes = 0x528110;
        inline constexpr uintptr_t ClanWars_GetPosition = 0x528120;
        inline constexpr uintptr_t ClanWars_GetDivision = 0x528130;
        inline constexpr uintptr_t eliteUsers = 0xB75620;
        inline constexpr uintptr_t eliteUsersBackup = 0xB6E670;
        inline constexpr uintptr_t EliteUser_Save = 0x1DD5B0;
    }

    namespace profile
    {
        inline constexpr uintptr_t profileBuffers = 0x5F6F5A0;
        inline constexpr uintptr_t crc32Table = 0x2AE9F60;
        inline constexpr uintptr_t LiveStorage_MarkProfileValid = 0x363990;
        inline constexpr uintptr_t LiveStorage_MakeDefaultProfile = 0x362BC0;
        inline constexpr uintptr_t LiveStorage_GetActiveSlot = 0x363E50;
        inline constexpr uintptr_t LiveStorage_CompareStatsVsStableBuffer = 0x368FF0;
        inline constexpr uintptr_t LiveStorage_GetReservedByName = 0x3671A0;
        inline constexpr uintptr_t LiveStorage_SetReservedByName = 0x368070;
        inline constexpr uintptr_t reservedCounts = 0x8535F0;
        inline constexpr uintptr_t reservedTables = 0x34EB6A0;
        inline constexpr uintptr_t I_stricmp = 0x484C10;
        inline constexpr uintptr_t DDL_GetDef = 0x475E50;
        inline constexpr uintptr_t LiveStorage_InitPlayerDataState = 0x363870;
        inline constexpr uintptr_t DDL_MoveToPath = 0x476050;
        inline constexpr uintptr_t DDL_SetUInt = 0x474C60;
        inline constexpr uintptr_t DDL_SetBool = 0x4747C0;
        inline constexpr uintptr_t DDL_SetInt = 0x474840;
        inline constexpr uintptr_t DDL_SetFloat = 0x474AC0;
        inline constexpr uintptr_t DDL_SetWide = 0x4745B0;
        inline constexpr uintptr_t DDL_GetInt = 0x473FB0;
        inline constexpr uintptr_t DDL_GetBool = 0x473FF0;
        inline constexpr uintptr_t DDL_GetShort = 0x474050;
        inline constexpr uintptr_t SL_GetStringForInt = 0x39DE50;
        inline constexpr uintptr_t SL_ConvertToString = 0x39CDE0;
        inline constexpr uintptr_t StringTable_GetAsset = 0x473850;
        inline constexpr uintptr_t StringTable_GetRowCount = 0x473700;
    }

    namespace lua
    {
        inline constexpr uintptr_t DB_FindXAssetHeader = 0x25FC10;
        inline constexpr uintptr_t LUI_UpdateFFotD = 0xBC930;
        inline constexpr uintptr_t LUI_RequireModule = 0xA7B20;
        inline constexpr uintptr_t LuaFile_Reader = 0xA69C0;
        inline constexpr uintptr_t LUI_ReportError = 0xA7A70;
        inline constexpr uintptr_t LUI_Restart = 0x1D72E0;
        inline constexpr uintptr_t Parser_LocalVarLimitBranch = 0x63D82;
        inline constexpr uintptr_t LUI_OpenMenu = 0xAB4C0;
        inline constexpr uintptr_t Code_RegisterLimitImmediates[] = {
            0x5F1D6, 0x5F91C, 0x5F996, 0x5FAE6, 0x60D5F, 0x61838, 0x62430, 0x641FD, 0x64253, 0x642CB,
            0x6600D, 0x673B2, 0x674B3, 0x6779F, 0x67A26, 0x691AE, 0x69943, 0x69AAD, 0x6B8F8,
        };
        inline constexpr uintptr_t hks_tolstring = 0x70500;
        inline constexpr uintptr_t luiState = 0x392A2E0;
        inline constexpr uintptr_t luiFFotDChecked = 0x39E05B8;
    }

    namespace population
    {
        inline constexpr uintptr_t Heatmap_IsReady = 0x3732B0;
        inline constexpr uintptr_t Heatmap_StartDownload = 0x3733A0;
        inline constexpr uintptr_t Population_GetCount = 0x35F350;
        inline constexpr uintptr_t Lua_GetTotalPopulation = 0xD3A30;
        inline constexpr uintptr_t Heatmap_Draw_timeSyncedCall = 0x44DDA0;
        inline constexpr uintptr_t heatmapGrid = 0x62AD5A8;
        inline constexpr uintptr_t heatmapDrawn = 0x62AD5B1;
    }

    namespace arena
    {
        inline constexpr uintptr_t UI_LoadArenas = 0x438CD0;
        inline constexpr uintptr_t ui_arenaInfos = 0x273C530;
        inline constexpr uintptr_t ui_numArenas = 0x273FB40;
    }

    namespace drawing
    {
        inline constexpr uintptr_t R_EndFrame = 0x5949F0;
        inline constexpr uintptr_t R_SetRenderSize = 0x578123;
        inline constexpr uintptr_t renderModeSize = 0x7858220;
        inline constexpr uintptr_t renderSize = 0x7855174;
        inline constexpr uintptr_t clientRenderSize = 0x3A5ABF8;
        inline constexpr uintptr_t R_InitRenderTargets = 0x5958A0;
        inline constexpr uintptr_t sharedDepthTarget = 0x78580D8;
        inline constexpr uintptr_t R_SyncRenderThread = 0x5921B0;
        inline constexpr uintptr_t R_ReleaseThreadOwnership = 0x592260;
        inline constexpr uintptr_t haveThreadOwnership = 0x2BFE560;
        inline constexpr uintptr_t remoteScreenUpdateNesting = 0x2BFE574;
        inline constexpr uintptr_t R_SetQuadMesh = 0x582810;
        inline constexpr uintptr_t fullscreenQuads = 0x7859760;
        inline constexpr uintptr_t R_AddCmdDrawText = 0x5930E0;
        inline constexpr uintptr_t R_AddCmdDrawStretchPic = 0x592B60;
        inline constexpr uintptr_t R_RegisterFont = 0x1CF130;
        inline constexpr uintptr_t R_TextWidth = 0x5749E0;
        inline constexpr uintptr_t Material_RegisterHandle = 0x581320;
        inline constexpr uintptr_t materialPoolFree = 0x1018540;
        inline constexpr uintptr_t imagePoolFree = 0x3F64830;
        inline constexpr uintptr_t R_SetTeamColors = 0x578FA0;
        inline constexpr uintptr_t colorTable = 0x803DF0;
        inline constexpr uintptr_t teamColors = 0x2BFE23C;
    }

    namespace net
    {
        inline constexpr uintptr_t CL_ConnectFromParty = 0x1CFA00;
        inline constexpr uintptr_t Session_ToAddr = 0x342AD0;
        inline constexpr uintptr_t NET_MakeAdr = 0x342BD0;
        inline constexpr uintptr_t NET_AdrToSockaddr_broadcast = 0x471B7B;
        inline constexpr uintptr_t NET_AdrToSockaddr_spare = 0x471B84;
        inline constexpr uintptr_t NET_OpenIPIfClosed = 0x342CE0;
        inline constexpr uintptr_t CL_LanSearch_portA = 0x1CEBDB;
        inline constexpr uintptr_t CL_LanSearch_portB = 0x1CEC26;
        inline constexpr uintptr_t ip_socket = 0x5A7A16C;
        inline constexpr uintptr_t ip_socket2 = 0x5A7A170;
        inline constexpr uintptr_t netadr_noSession = 0x2AEA364;
        inline constexpr uintptr_t imp_sceNetRecvfrom = 0x34FF2B0;
        inline constexpr uintptr_t imp_sendto = 0x34FF2B8;
        inline constexpr uintptr_t Com_GetCurrentCoDPlayMode = 0x485100;
        inline constexpr uintptr_t Com_SwitchToCoreMode = 0xE1EE0;
        inline constexpr uintptr_t Com_SwitchToAliensMode = 0xE1F20;
        inline constexpr uintptr_t Netchan_fragmentSize1 = 0x385D21;
        inline constexpr uintptr_t Netchan_fragmentSize2 = 0x385E26;
        inline constexpr uintptr_t Netchan_fragmentSize3 = 0x385E33;
        inline constexpr uintptr_t Netchan_fragmentSize4 = 0x385FCF;
        inline constexpr uintptr_t Netchan_fragmentSize5 = 0x3861A4;
        inline constexpr uintptr_t Netchan_fragmentSize6 = 0x38647B;
        inline constexpr uintptr_t CL_ParseServerMessage_ackGate = 0x1CC8BA;
        inline constexpr uintptr_t cl_maxpackets_default = 0x1CD929;
        inline constexpr uintptr_t cl_maxpackets_max = 0x1CD933;
        inline constexpr uintptr_t msgHuff_encode = 0x1C5BB80;
        inline constexpr uintptr_t msgHuff_decode = 0x1C5BF80;
        inline constexpr uintptr_t netFieldTables = 0x34EB8F0;
        inline constexpr uintptr_t NCS_IsNetworked = 0xF3700;
        inline constexpr uintptr_t ncsConfigstringGroups = 0x39E9250;
        inline constexpr uintptr_t NCS_GetConfigstring = 0xF3730;
        inline constexpr uintptr_t ncsGroupLists = 0xB36410;
        inline constexpr uintptr_t ncsGroupRanges = 0x7E6AA0;
        inline constexpr uintptr_t NCS_AddList = 0xF2E70;
        inline constexpr uintptr_t DB_GetAllXAssetOfType = 0x260ED0;
        inline constexpr uintptr_t NCS_Mismatch = 0xF27F0;
        inline constexpr uintptr_t CL_ParseGamestate_checksumJz = 0x1D2EBB;
        inline constexpr uintptr_t CL_ParseGamestate_boundJb = 0x1D2A91;
        inline constexpr uintptr_t CL_ConfigstringModified_boundJb = 0x1BBB0E;
        inline constexpr uintptr_t CL_SyncDataPending = 0x17890;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate = 0x3816E0;
        inline constexpr uintptr_t MSG_WriteBits = 0x37EC30;
        inline constexpr uintptr_t MSG_WriteDeltaUsercmd_buttonsReturn = 0x3803BE;
        inline constexpr uintptr_t clientConnection = 0x3A59B68;
        inline constexpr uintptr_t clientActive = 0x3A59B60;
        inline constexpr uintptr_t CL_ParseServerMessage = 0x1D2B70;
        inline constexpr uintptr_t CL_SendBindNotify = 0x1CFB60;
        inline constexpr uintptr_t maxAgents = 0x3B38B68;
        inline constexpr uintptr_t NET_FreeHostHandle = 0x4E7210;
        inline constexpr uintptr_t databaseThread = 0x62DC968;
        inline constexpr uintptr_t deviceOwnerThread = 0x62DCDA0;
        inline constexpr uintptr_t bg_weaponDefs = 0x39F7400;
        inline constexpr uintptr_t bg_weaponCompleteDefs = 0x39F7900;
        inline constexpr uintptr_t cl_gameState = 0x3A59C00;
        inline constexpr uintptr_t CL_ParseConfigStrings = 0x1D2990;
        inline constexpr uintptr_t CL_ConfigstringModified = 0x1BBA90;
        inline constexpr uintptr_t MSG_ReadShort = 0x37F340;
        inline constexpr uintptr_t MSG_ReadBits = 0x37F180;
        inline constexpr uintptr_t MSG_ReadString = 0x37F660;
        inline constexpr uintptr_t cmd_args = 0x60318A0;
        inline constexpr uintptr_t CL_CheckActivation = 0x1BCEF0;
        inline constexpr uintptr_t DB_FinishedLoading = 0x38D5D0;
        inline constexpr uintptr_t NCS_GetAnimClass = 0x3D50;
        inline constexpr uintptr_t Com_LoadInfoString = 0x35F7B0;
        inline constexpr uintptr_t Com_UseBotsZone = 0x107280;
        inline constexpr uintptr_t aliensMode = 0x5A66E9E;
        inline constexpr uintptr_t Playlist_GetImageName = 0x44B530;
        inline constexpr uintptr_t StringTable_GetAsset = 0x473850;
        inline constexpr uintptr_t StringTable_Lookup = 0x473690;
        inline constexpr uintptr_t NetDvars_Init_forEachCall = 0x332884;
        inline constexpr uintptr_t netDvarCount = 0x51C7CD0;
    }

    namespace gsc
    {
        inline constexpr uintptr_t GScr_LoadGameTypeScript = 0x30D900;
        inline constexpr uintptr_t G_LoadStructs = 0x31BA90;
        inline constexpr uintptr_t Scr_LoadLevel = 0x2FA0D0;
        inline constexpr uintptr_t Scr_LoadScript = 0x399C50;
        inline constexpr uintptr_t Scr_GetFunctionHandle = 0x399660;
        inline constexpr uintptr_t Scr_ExecThread = 0x3A5D80;
        inline constexpr uintptr_t Scr_FreeThread = 0x3A5E90;
        inline constexpr uintptr_t PMem_AllocFromSource_NoDebug = 0x4820B0;
        inline constexpr uintptr_t DB_IsXAssetDefault = 0x260D50;
        inline constexpr uintptr_t scrVarPub = 0x63E8D18;
    }

    namespace cheats
    {
        inline constexpr uintptr_t SV_RunFrame = 0x3EDF30;
        inline constexpr uintptr_t scrVmPub_top = 0x22C9FA8;
        inline constexpr uintptr_t Scr_AddString = 0x3A75A0;
        inline constexpr uintptr_t RemoveRefToValue = 0x39FFA0;
        inline constexpr uintptr_t g_entities = 0x1A38440;
        inline constexpr uintptr_t BG_GetWeaponName = 0x127800;
        inline constexpr uintptr_t PlayerCmd_giveWeapon = 0x2CF5D0;
        inline constexpr uintptr_t PlayerCmd_takeWeapon = 0x2CF860;
        inline constexpr uintptr_t PlayerCmd_takeAllWeapons = 0x2CFB80;
        inline constexpr uintptr_t PlayerCmd_getCurrentWeapon = 0x2CFC10;
        inline constexpr uintptr_t PlayerCmd_hasWeapon = 0x2CFE90;
        inline constexpr uintptr_t PlayerCmd_switchToWeapon = 0x2CFFA0;
        inline constexpr uintptr_t PlayerCmd_setWeaponAmmoClip = 0x2D2520;
        inline constexpr uintptr_t PlayerCmd_setWeaponAmmoStock = 0x2D2750;
        inline constexpr uintptr_t PlayerCmd_getWeaponAmmoStock = 0x2D2A90;
        inline constexpr uintptr_t PlayerCmd_dropItem = 0x2D5F60;
        inline constexpr uintptr_t PlayerCmd_Suicide = 0x2D68D0;
        inline constexpr uintptr_t PM_WeaponUseAmmo_subtract = 0x126397;
    }

    namespace assets
    {
        inline constexpr uintptr_t DB_GetXAssetName = 0x20AF50;
    }
}
