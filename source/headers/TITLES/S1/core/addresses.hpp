#pragma once

namespace s1_addr
{
    namespace console
    {
        inline constexpr uintptr_t Cbuf_AddText = 0x3F6020;
        inline constexpr uintptr_t Com_Error = 0x4183E0;
        inline constexpr uintptr_t Cmd_Exec_f = 0x3F7680;
        inline constexpr uintptr_t Com_Frame = 0x41A810;
        inline constexpr uintptr_t Com_Frame_Try_Block_Function = 0x419C30;
        inline constexpr uintptr_t cmd_textArray = 0x96425A0;
        inline constexpr uintptr_t cmd_functions = 0x964C828;
        inline constexpr uintptr_t Dvar_FindVar = 0x52D0A0;
        inline constexpr uintptr_t Dvar_RegisterBool = 0x52E040;
        inline constexpr uintptr_t Dvar_SetStringByName = 0x52F380;
        inline constexpr uintptr_t Dvar_SetString = 0x52EE60;
        inline constexpr uintptr_t Dvar_RegisterString = 0x52E830;
        inline constexpr uintptr_t Dvar_SetVariant = 0x52DB00;
        inline constexpr uintptr_t Dvar_SetBoolFromSource = 0x52E9A0;
        inline constexpr uintptr_t Dvar_SetFromStringByNameFromSource = 0x52F450;
        inline constexpr uintptr_t Dvar_Reset = 0x52F650;
        inline constexpr uintptr_t cmd_args = 0x9622440;
        inline constexpr uintptr_t dvarHashTable = 0xB55B5D0;
        inline constexpr uintptr_t playerKeys = 0x97F8D8;
        inline constexpr uintptr_t controllerClients = 0x2478D00;
        inline constexpr uintptr_t gamepadTable = 0x9387620;
        inline constexpr uintptr_t keyNames = 0x95A130;
        inline constexpr uintptr_t bindCommands = 0x966240;
    }

    namespace input
    {
        inline constexpr uintptr_t CL_KeyEvent = 0x2211F0;
        inline constexpr uintptr_t CL_ExecBinding = 0x2246E0;
        inline constexpr uintptr_t CL_ControllerIndexFromClientNum = 0x264240;
        inline constexpr uintptr_t CL_LocalClientNumFromControllerIndex = 0x2641B0;
        inline constexpr uintptr_t Key_GetCommandAssignmentInternal = 0x227250;
        inline constexpr uintptr_t Key_KeynumToString = 0x2268F0;
        inline constexpr uintptr_t Sys_ShowKeyboard = 0x50EA40;
        inline constexpr uintptr_t Sys_Milliseconds = 0x3E6D30;
        inline constexpr uintptr_t IsGamepadEnabled_slot = 0x955618;
        inline constexpr uintptr_t CL_CharEvent = 0x226E60;
        inline constexpr uintptr_t Com_SetLocalizedErrorMessage = 0x4182F0;
        inline constexpr uintptr_t LUI_OpenMenu = 0x4FFCC0;
        inline constexpr uintptr_t LUI_BeginEvent = 0xD7620;
        inline constexpr uintptr_t LUI_SetTableString = 0xD7800;
        inline constexpr uintptr_t LUI_SetTableBool = 0xD7920;
        inline constexpr uintptr_t LUI_SetTableInt = 0xD7A20;
        inline constexpr uintptr_t LUI_SetTableNumber = 0xD86C0;
        inline constexpr uintptr_t LUI_EndEvent = 0xD7B20;
        inline constexpr uintptr_t LUI_GetRootData = 0xCF640;
        inline constexpr uintptr_t luaVM = 0x21A6920;
        inline constexpr uintptr_t luiClients = 0x22B8600;
        inline constexpr uintptr_t UIRootFull = 0x22B82F0;
        inline constexpr uintptr_t luiRoots = 0x22B8320;
        inline constexpr uintptr_t luiFullscreenOnly = 0x9446A4;
        inline constexpr uintptr_t clientActive = 0x23ABC88;
        inline constexpr uintptr_t kButtons = 0x23A7250;
        inline constexpr uintptr_t clientUIActives = 0x23AB650;
        inline constexpr uintptr_t frameMsec = 0x244C5D0;
        inline constexpr uintptr_t frameTime = 0x9867778;
    }

    namespace client
    {
        inline constexpr uintptr_t CG_DeployServerCommand = 0x1D7260;
        inline constexpr uintptr_t cgArray = 0x2364798;
        inline constexpr uintptr_t CG_PlayBoltedEffect = 0x1AB080;
        inline constexpr uintptr_t CG_ExoMoveEvent = 0x1B0FE0;
        inline constexpr uintptr_t CG_ExoMoveEvent_viewEffectReturn = 0x1B137A;
    }

    namespace server
    {
        inline constexpr uintptr_t sv_running = 0x98676E0;
        inline constexpr uintptr_t svs_numclients = 0xA71928C;
        inline constexpr uintptr_t SV_GameSendServerCommand = 0x49CD80;
        inline constexpr uintptr_t SV_KickClientNum = 0x4970B0;
        inline constexpr uintptr_t SV_StartMapForParty = 0x4968B0;
        inline constexpr uintptr_t sv_map_restart = 0xA2D0B98;
        inline constexpr uintptr_t sv_loadScripts = 0xA2D0B9C;
        inline constexpr uintptr_t sv_migrate = 0xA2D0B94;
        inline constexpr uintptr_t ClientCommand = 0x317880;
        inline constexpr uintptr_t sv_cmd_args = 0x96224E8;
        inline constexpr uintptr_t BotSettings_GetTeamLimit = 0x150300;
        inline constexpr uintptr_t BotSettings_SetTeamLimit = 0x150340;
        inline constexpr uintptr_t BotSettings_SetConnectType = 0x150230;
        inline constexpr uintptr_t GetProtocolVersion = 0x529E80;
        inline constexpr uintptr_t sv_checksum = 0xA775E38;
        inline constexpr uintptr_t LiveStorage_GetStatsVersion = 0x407EC0;
        inline constexpr uintptr_t LiveStorage_GetStatsChecksum = 0x407EE0;
        inline constexpr uintptr_t SV_DirectConnect_unregisteredJz = 0x49960D;
        inline constexpr uintptr_t SV_UserinfoChanged_partyAddressDrop = 0x49A3E8;
    }

    namespace serve
    {
        inline constexpr uintptr_t SV_ExecuteClientMessage = 0x49AF90;
        inline constexpr uintptr_t SV_SendClientGameState = 0x49B460;
        inline constexpr uintptr_t SV_DropClient = 0x498450;
        inline constexpr uintptr_t LiveStorage_GetStatsBlocksNeeded = 0x402970;
        inline constexpr uintptr_t LiveStorage_GetExtraStatsBlocksNeeded = 0x402A10;
        inline constexpr uintptr_t SV_BeginClientMessage = 0x4B1C60;
        inline constexpr uintptr_t SV_WriteSnapshotToClient = 0x4B0260;
        inline constexpr uintptr_t SV_EndClientMessage = 0x4B1D30;
        inline constexpr uintptr_t SV_SendMessageToClient = 0x4B17A0;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate = 0x429A20;
        inline constexpr uintptr_t MSG_WriteDeltaClient = 0x429750;
        inline constexpr uintptr_t MSG_WriteDeltaEntity = 0x428CF0;
        inline constexpr uintptr_t MSG_WriteDeltaOmnvars = 0x42C030;
        inline constexpr uintptr_t MSG_WriteEventField = 0x428730;
        inline constexpr uintptr_t MSG_ReadDeltaKey = 0x41EEC0;
        inline constexpr uintptr_t MSG_ReadDeltaUsercmdKey_buttonsReturn = 0x41FBB6;
        inline constexpr uintptr_t MSG_HuffmanCompress = 0x41DE20;
        inline constexpr uintptr_t MSG_HuffmanDecompress = 0x41DE80;
        inline constexpr uintptr_t Huff_offsetTransmit = 0x41D620;
        inline constexpr uintptr_t Huff_offsetReceive = 0x41D6A0;
        inline constexpr uintptr_t MSG_WriteDeltaStruct_tables = 0x429558;
        inline constexpr uintptr_t MSG_WriteDeltaClient_tables = 0x4297FE;
        inline constexpr uintptr_t MSG_WriteDeltaArchived_tables = 0x42995F;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_tables1 = 0x429B26;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_tables2 = 0x42A42A;
        inline constexpr uintptr_t MSG_WriteDeltaHudElems_tables = 0x42B9FB;
        inline constexpr uintptr_t MSG_WriteDeltaEntity_tables = 0x428F61;
        inline constexpr uintptr_t codePaddingTablesBase = 0x7E238;
        inline constexpr uintptr_t codePaddingTablesSecond = 0x7E240;
        inline constexpr uintptr_t snapshotOmnvarDefs = 0xA778760;
    }

    namespace drawing
    {
        inline constexpr uintptr_t R_RegisterFont = 0x5FB230;
        inline constexpr uintptr_t R_TextWidth = 0x5FB2E0;
        inline constexpr uintptr_t Material_RegisterHandle = 0x6058D0;
        inline constexpr uintptr_t materialPoolFree = 0x2B19EA8;
        inline constexpr uintptr_t imagePoolFree = 0x34412B0;
        inline constexpr uintptr_t materialStreamInfo = 0x5957D00;
        inline constexpr uintptr_t Image_StreamReset = 0x2AD3A0;
        inline constexpr uintptr_t R_AddCmdDrawText = 0x6161B0;
        inline constexpr uintptr_t R_AddCmdDrawStretchPic = 0x615D10;
        inline constexpr uintptr_t R_EndFrame = 0x618320;
        inline constexpr uintptr_t R_SetRenderSize = 0x5FD826;
        inline constexpr uintptr_t renderModeSize = 0xC611780;
        inline constexpr uintptr_t renderSize = 0xC5C31C0;
        inline constexpr uintptr_t clientRenderSize = 0x23ACD78;
        inline constexpr uintptr_t R_InitRenderTargets = 0x618D10;
        inline constexpr uintptr_t R_InitTileOcclusion = 0x45160;
        inline constexpr uintptr_t R_InitHemiAO = 0x65AE60;
        inline constexpr uintptr_t sharedDepthTarget = 0xC60EAC0;
        inline constexpr uintptr_t luminancePasses = 0xBDC9C0;
        inline constexpr uintptr_t R_SyncRenderThread = 0x615240;
        inline constexpr uintptr_t R_ReleaseThreadOwnership = 0x6152F0;
        inline constexpr uintptr_t haveThreadOwnership = 0xC611680;
        inline constexpr uintptr_t remoteScreenUpdateNesting = 0xC611698;
        inline constexpr uintptr_t R_SetTeamColors = 0x5FE3E0;
        inline constexpr uintptr_t colorTable = 0x7E94B0;
        inline constexpr uintptr_t teamColors = 0xC5C2E14;
        inline constexpr uintptr_t DB_FindXAssetHeader = 0x2A4570;
    }

    namespace lua
    {
        inline constexpr uintptr_t LUI_ReportError = 0xD1650;
        inline constexpr uintptr_t hks_tolstring = 0x9EB50;
        inline constexpr uintptr_t LUI_RequireModule = 0xD1700;
        inline constexpr uintptr_t LuaFile_Reader = 0xCEC10;
        inline constexpr uintptr_t luiFFotDChecked = 0x22B85E0;
        inline constexpr uintptr_t LUI_Restart = 0x235F20;
        inline constexpr uintptr_t Parser_LocalVarLimitBranch = 0x94A31;
        inline constexpr uintptr_t Code_RegisterLimitImmediates[] = {
            0x905FA, 0x90C97, 0x90D12, 0x90E66, 0x91F7F, 0x92998, 0x93510, 0x94E7D,
            0x94EFB, 0x9681B, 0x97812, 0x97BBF, 0x97D2A, 0x991AE, 0x99933, 0x9AF98,
        };
    }

    namespace stats
    {
        inline constexpr uintptr_t playerStats = 0x94D2400;
        inline constexpr uintptr_t LiveStats_ResetToDefault = 0x401DD0;
        inline constexpr uintptr_t LiveStats_MarkLoaded = 0x400B70;
        inline constexpr uintptr_t LiveStorage_GetActiveStatsSlot = 0x403020;
        inline constexpr uintptr_t liveStorage_statsSlot = 0x9865C90;
    }

    namespace content
    {
        inline constexpr uintptr_t LiveStorage_IsItemUnlockedFromTable_LocalClient = 0x40C000;
        inline constexpr uintptr_t LiveStorage_IsItemUnlockedFromTable = 0x40B100;
        inline constexpr uintptr_t LiveStorage_GetLootItemSource = 0x40B8B0;
        inline constexpr uintptr_t LiveStorage_GetItemPackLock = 0x40ACA0;
        inline constexpr uintptr_t LiveStorage_GetItemEntitlementLock = 0x40AF80;
        inline constexpr uintptr_t Com_LoadInfoString = 0x3FC650;
        inline constexpr uintptr_t StringTable_GetColumnValueForRow = 0x525590;
        inline constexpr uintptr_t Content_FindDlcForFile = 0x52C1E0;
        inline constexpr uintptr_t FS_ZonePrefix = 0x53AA50;
        inline constexpr uintptr_t FS_FileExists = 0x3DFB60;
        inline constexpr uintptr_t contentDlcTable = 0xB497D90;
        inline constexpr uintptr_t contentPackageCount = 0xB47B2F8;
        inline constexpr uintptr_t bg_numWeapons = 0x22EE890;
        inline constexpr uintptr_t bg_weaponDefs = 0x22EE8A0;
        inline constexpr uintptr_t BG_SetupWeaponDef = 0x177DE0;
        inline constexpr uintptr_t CG_RegisterWeapon = 0x20EC30;
        inline constexpr uintptr_t CG_RegisterWeapon_end = 0x20EC81;
        inline constexpr uintptr_t CG_GetWeaponAnimTree = 0x1FCEF0;
    }

    namespace vlobby
    {
        inline constexpr uintptr_t VirtualLobby_Kill = 0x2294A0;
        inline constexpr uintptr_t DB_IsZoneLoaded = 0x2A7E60;
        inline constexpr uintptr_t vlobbyFlags = 0x23ABCE8;
        inline constexpr uintptr_t frontendMode = 0x938FB10;
        inline constexpr uintptr_t clientUIActives = 0x23AB650;
        inline constexpr uintptr_t svsClients = 0xA719290;
        inline constexpr uintptr_t VirtualLobby_Members = 0x4A2C70;
        inline constexpr uintptr_t Party_GetActive = 0x246A60;
        inline constexpr uintptr_t Party_MemberIsValid = 0x245A20;
        inline constexpr uintptr_t Live_ControllerForXuid = 0x3DC1E0;
        inline constexpr uintptr_t Live_GetClassInfo = 0x40D830;
        inline constexpr uintptr_t CL_GetCostume = 0x4A2C30;
        inline constexpr uintptr_t LiveStorage_GetCallingCard = 0x40C7F0;
        inline constexpr uintptr_t lobbySession = 0x245D590;
    }

    namespace mode
    {
        inline constexpr uintptr_t Com_ApplyFrontendMode = 0x418990;
        inline constexpr uintptr_t Com_MarkModeSwitch = 0x3FAA40;
        inline constexpr uintptr_t Omnvar_Init = 0x532CC0;
        inline constexpr uintptr_t DB_OpenZoneFile = 0x53A090;
        inline constexpr uintptr_t DB_LoadXFile = 0x26A3F0;
        inline constexpr uintptr_t DB_UnloadXZone = 0x2A99F0;
        inline constexpr uintptr_t DB_CreateDefaultEntry = 0x2A5530;
        inline constexpr uintptr_t CL_GetConfigString = 0x21B8D0;
        inline constexpr uintptr_t BG_GetWeaponIndexForName = 0x178480;
        inline constexpr uintptr_t Com_ReturnToFrontend = 0x4180B0;
        inline constexpr uintptr_t UI_SetActiveMenu = 0x4FFE80;
        inline constexpr uintptr_t DB_LoadXAssets = 0x2A62A0;
        inline constexpr uintptr_t g_zoneInfo = 0x2B08140;
        inline constexpr uintptr_t g_zoneCount = 0x2B19C18;
        inline constexpr uintptr_t g_zoneHandles = 0x2B19C20;
        inline constexpr uintptr_t DB_UnloadAsset_missingDefaultError = 0x2AA986;
        inline constexpr uintptr_t CL_ShutdownMapAssets = 0x22F270;
        inline constexpr uintptr_t R_Cinematic_StopAndSync = 0x2A7D60;
        inline constexpr uintptr_t SND_ResetFrontend = 0x21DB0;
        inline constexpr uintptr_t SND_StopMusic = 0x683E00;
        inline constexpr uintptr_t PMem_Alloc = 0x534F40;
        inline constexpr uintptr_t g_assetPoolSizes = 0x7D19C0;
        inline constexpr uintptr_t g_assetPools = 0x95CDE0;
        inline constexpr uintptr_t g_assetTypeNames = 0x95BF00;
        inline constexpr uintptr_t DB_AllocXAssetEntry = 0x2ABB20;
    }

    namespace emblems
    {
        inline constexpr uintptr_t LUI_CoD_LuaCall_EmblemsEnabled = 0x11BB60;
        inline constexpr uintptr_t LUI_CoD_LuaCall_IsDownloadOfAllEmblemsFinished = 0x11CBB0;
        inline constexpr uintptr_t Live_IsAnyUserUGCRestricted = 0x3DA3C0;
        inline constexpr uintptr_t Emblems_IsActive = 0x4D8C50;
        inline constexpr uintptr_t practiceroundgame = 0x9867810;
        inline constexpr uintptr_t emblems_active = 0xC3D7930;
        inline constexpr uintptr_t Emblem_SetEnabled = 0x9BA0;
        inline constexpr uintptr_t Emblem_Init = 0x9950;
        inline constexpr uintptr_t Emblem_LoadIconTable = 0x9AF0;
        inline constexpr uintptr_t emblemSystemEnabled = 0xACEF04;
        inline constexpr uintptr_t emblemIconTable = 0xACBCB8;
        inline constexpr uintptr_t Emblem_UploadToSlot = 0x4DA510;
        inline constexpr uintptr_t Emblem_NotifyUploadComplete = 0x4DE480;
        inline constexpr uintptr_t Emblem_SetActive = 0x4DFC80;
        inline constexpr uintptr_t Emblem_UpdateUsedSlots = 0x4DFD10;
        inline constexpr uintptr_t Cmd_EmblemDelete_f = 0x4DAB30;
        inline constexpr uintptr_t emblemSlots = 0xB3D41A0;
        inline constexpr uintptr_t emblemUploadBusy = 0xB3E2060;
        inline constexpr uintptr_t emblemActiveSlot = 0xB3E3170;
        inline constexpr uintptr_t Emblem_IsIconLocked = 0x8EB0;
        inline constexpr uintptr_t Emblem_IsIconAvailable = 0x9430;
        inline constexpr uintptr_t Emblem_IsIconLocked_savedUnlock = 0x8F6A;
        inline constexpr uintptr_t LiveStorage_IsItemUnlockedFromTable_savedUnlock = 0x40B53F;
        inline constexpr uintptr_t Emblem_SetPlayercardCache = 0x4DEA80;
        inline constexpr uintptr_t UI_DrawEmblem = 0x4D95F0;
        inline constexpr uintptr_t R_AddCmdDrawEmblem = 0x1E130;
        inline constexpr uintptr_t liveUsers = 0x938AB50;
    }

    namespace party
    {
        inline constexpr uintptr_t Party_GetMember = 0x2471F0;
        inline constexpr uintptr_t PartyGo_privateGate = 0x22DCF7;
        inline constexpr uintptr_t PartyGo_partyGate = 0x22DD02;
        inline constexpr uintptr_t Party_Launch_gate1 = 0x250930;
        inline constexpr uintptr_t Party_Launch_gate2 = 0x25093C;
        inline constexpr uintptr_t Party_Launch_gate3 = 0x250948;
        inline constexpr uintptr_t Party_Launch_gate4 = 0x250954;
        inline constexpr uintptr_t Party_Launch_gate5 = 0x250966;
        inline constexpr uintptr_t CL_CheckForResend_connectGate = 0x2286E7;
    }

    namespace net
    {
        inline constexpr uintptr_t CL_ConnectFromParty = 0x22E5F0;
        inline constexpr uintptr_t CL_SendBindNotify = 0x22EF40;
        inline constexpr uintptr_t CG_EntityEvent = 0x1AB950;
        inline constexpr uintptr_t eventParmBits = 0x7E3FA0;
        inline constexpr uintptr_t FX_GetGlassPieceFx0 = 0x2C35C0;
        inline constexpr uintptr_t FX_GetGlassPieceFx1 = 0x2C35F0;
        inline constexpr uintptr_t FX_GetGlassPieceFx2 = 0x2C3620;
        inline constexpr uintptr_t fxGlassSystem = 0x5F42AE8;
        inline constexpr uintptr_t databaseThread = 0x9899C08;
        inline constexpr uintptr_t CL_CheckActivation = 0x21CDF0;
        inline constexpr uintptr_t DB_FinishedLoading = 0x43AFF0;
        inline constexpr uintptr_t R_StreamReadyForActivation = 0x2B09C0;
        inline constexpr uintptr_t StringTable_SetDvarFromRandomRow = 0x4FEC60;
        inline constexpr uintptr_t CL_SyncDataPending = 0x1F6A0;
        inline constexpr uintptr_t CL_ParseGamestate_checksumJz = 0x232A17;
        inline constexpr uintptr_t CG_Init_mapChecksumJz = 0x1BDDAE;
        inline constexpr uintptr_t Netchan_fragmentSize1 = 0x425AA1;
        inline constexpr uintptr_t Netchan_fragmentSize2 = 0x425BA6;
        inline constexpr uintptr_t Netchan_fragmentSize3 = 0x425BB3;
        inline constexpr uintptr_t Netchan_fragmentSize4 = 0x425D4F;
        inline constexpr uintptr_t Netchan_fragmentSize5 = 0x425DF4;
        inline constexpr uintptr_t Netchan_fragmentSize6 = 0x4260CE;
        inline constexpr uintptr_t ncsChecksum = 0x22D0294;
        inline constexpr uintptr_t NetConstStrings_Mismatch = 0x1392C0;
        inline constexpr uintptr_t clientConfigStrings = 0x23ABD80;
        inline constexpr uintptr_t cg_vehicleDefs = 0xBACD6C0;
        inline constexpr uintptr_t CG_GetVehicleDef = 0x57E790;
        inline constexpr uintptr_t CL_GamestateDone = 0x22A320;
        inline constexpr uintptr_t CL_WritePacket = 0x221D90;
        inline constexpr uintptr_t msgHuffmanEncode = 0x945800;
        inline constexpr uintptr_t msgHuffmanDecode = 0x945C00;
        inline constexpr uintptr_t netFieldTables = 0x966B30;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate = 0x4207C0;
        inline constexpr uintptr_t MSG_ReadDeltaClient = 0x4204F0;
        inline constexpr uintptr_t MSG_ReadDeltaField = 0x421D80;
        inline constexpr uintptr_t MSG_ReadDeltaEntity = 0x41FE40;
        inline constexpr uintptr_t MSG_WriteDeltaUsercmdKey = 0x41F0B0;
        inline constexpr uintptr_t MSG_WriteBit0 = 0x41DAB0;
        inline constexpr uintptr_t MSG_WriteBit1 = 0x41DAF0;
        inline constexpr uintptr_t MSG_WriteBits = 0x41DBE0;
        inline constexpr uintptr_t MSG_WriteLong = 0x41DCC0;
        inline constexpr uintptr_t MSG_WriteByte = 0x41DF40;
        inline constexpr uintptr_t MSG_WriteShort = 0x41DFA0;
        inline constexpr uintptr_t MSG_ReadDeltaHudElems = 0x424030;
        inline constexpr uintptr_t MSG_ReadDeltaOmnvars = 0x424F50;
        inline constexpr uintptr_t MSG_ReadDeltaWeapons = 0x4242F0;
        inline constexpr uintptr_t MSG_ReadBits = 0x41E190;
        inline constexpr uintptr_t CL_ReadEntityList = 0x1B23D0;
        inline constexpr uintptr_t CL_ReadEntityListEntry = 0x1B2510;
        inline constexpr uintptr_t CL_AllocSnapshotBuffers = 0x2297C0;
        inline constexpr uintptr_t maxAgents = 0x244C5E8;
        inline constexpr uintptr_t NetConstStrings_Load = 0x139AA0;
        inline constexpr uintptr_t NetConstStrings_AddList = 0x139930;
        inline constexpr uintptr_t NetConstStrings_GetNameFromIndex = 0x139ED0;
        inline constexpr uintptr_t BG_GetAnimClassFromIndex = 0x42D0;
        inline constexpr uintptr_t BG_GetAnimClassForEntity = 0x4330;
        inline constexpr uintptr_t netConstStringsLoaded = 0x22D0292;
        inline constexpr uintptr_t netConstStringHash = 0x22D02A0;
        inline constexpr uintptr_t netConstStringLists = 0x22D7FA0;
        inline constexpr uintptr_t netConstStringNodes = 0x22D8140;
        inline constexpr uintptr_t netConstStringConfigTypes = 0x22D8940;
        inline constexpr uintptr_t omnvarDefs = 0xB6C1880;
        inline constexpr uintptr_t omnvarGameCount = 0xB6C1804;
        inline constexpr uintptr_t omnvarPlayerCount = 0xB6C7550;
        inline constexpr uintptr_t fovScaleOmnvarIndex = 0x9449F0;
        inline constexpr uintptr_t CG_CalcFov = 0x1EEEC0;
        inline constexpr uintptr_t lightingStateOmnvarIndex = 0x944A60;
        inline constexpr uintptr_t lightingStateRenderOmnvarIndex = 0x949064;
        inline constexpr uintptr_t zmUnlimitedAmmoOmnvarIndex = 0x94495C;
        inline constexpr uintptr_t zmExoSlamNextTimeOmnvarIndex = 0x9446A8;
        inline constexpr uintptr_t clientActives = 0x23ABC88;
        inline constexpr uintptr_t clientConnections = 0x23ABC90;
        inline constexpr uintptr_t NET_OpenIPIfClosed = 0x3E07E0;
        inline constexpr uintptr_t NET_AdrToSockaddr_ipJump = 0x523108;
        inline constexpr uintptr_t NET_AdrToSockaddr_otherJump = 0x52310D;
        inline constexpr uintptr_t NET_AdrToSockaddr_broadcast = 0x523113;
        inline constexpr uintptr_t ip_socket = 0x93A2020;
        inline constexpr uintptr_t netadr_noHandle = 0x948764;
        inline constexpr uintptr_t imp_sceNetRecvfrom = 0x980458;
        inline constexpr uintptr_t imp_sendto = 0x980468;
    }

    namespace profile
    {
        inline constexpr uintptr_t gamerProfiles = 0x2455100;
        inline constexpr uintptr_t GamerProfile_SetUseEliteClanTag = 0x23D5B0;
        inline constexpr uintptr_t GamerProfile_Save = 0x23A740;
        inline constexpr uintptr_t GamerProfile_CleanClanTag_caretCheck = 0x23A22F;
    }

    namespace online
    {
        inline constexpr uintptr_t Live_CanPlayOnline = 0x3D9550;
        inline constexpr uintptr_t Live_GetOnlineRestriction = 0x3D9400;
        inline constexpr uintptr_t Live_IsNpUnavailable = 0x3D93C0;
        inline constexpr uintptr_t Live_IsWaitingForOnlineServices = 0x3DBFC0;
        inline constexpr uintptr_t Live_GetOnlineDataMissing = 0x5C66E0;
        inline constexpr uintptr_t OnlineData_IsReady = 0x5C8010;
        inline constexpr uintptr_t OnlineServices_ConnectWait_start = 0x5C606D;
        inline constexpr uintptr_t Live_OnDemonwareDisconnect = 0x5C61A0;
        inline constexpr uintptr_t LiveTask_failureCheck = 0x4BCE5C;
        inline constexpr uintptr_t Live_IsUserSignedInToLive_compare = 0x3DBC0E;
        inline constexpr uintptr_t CL_ToggleSplitscreenPlayer_signInJump = 0x26611D;
        inline constexpr uintptr_t Live_GetOnlineAddress_stateJump = 0x3E09BF;
        inline constexpr uintptr_t Live_LoggedOffCheck_stateJump = 0x4BA280;
        inline constexpr uintptr_t Party_IsHostWaitingOnMembers_result = 0x100672;
        inline constexpr uintptr_t HostHandle_GetStatus = 0x56D5C0;
        inline constexpr uintptr_t NET_Init_netPortDefault = 0x3E0425;
        inline constexpr uintptr_t CodAnywhere_showPopupDefault = 0x4CB1F1;
        inline constexpr uintptr_t Sys_Error = 0x3DEEF0;
        inline constexpr uintptr_t Live_GetLocalClientName = 0x3DBC70;
        inline constexpr uintptr_t Live_CheckProfanity = 0x262A90;
        inline constexpr uintptr_t LiveNp_Requests = 0x3E17D0;
        inline constexpr uintptr_t LiveNp_Requests_end = 0x3E4A32;
        inline constexpr uintptr_t Keyboard_Update_characterCheck = 0x50EDFC;
        inline constexpr uintptr_t liveUsers = 0x938AB50;
        inline constexpr uintptr_t primaryController = 0x2478CF0;
        inline constexpr uintptr_t npExtraState = 0x938A6D0;
        inline constexpr uintptr_t npPlusState = 0x938A710;
        inline constexpr uintptr_t npAvailabilityState = 0x938A7F0;
        inline constexpr uintptr_t dwDisabledA = 0xBF46190;
        inline constexpr uintptr_t dwDisabledB = 0xBF46191;
        inline constexpr uintptr_t dwSuppressed = 0xBB45482;
    }

    namespace gsc
    {
        inline constexpr uintptr_t GScr_LoadGameTypeScript = 0x3550D0;
        inline constexpr uintptr_t G_LoadStructs = 0x366E90;
        inline constexpr uintptr_t Scr_LoadLevel = 0x35AE50;
        inline constexpr uintptr_t Scr_LoadScript = 0x447E50;
        inline constexpr uintptr_t Scr_GetFunctionHandle = 0x4478F0;
        inline constexpr uintptr_t Scr_ExecThread = 0x4533A0;
        inline constexpr uintptr_t Scr_FreeThread = 0x452450;
        inline constexpr uintptr_t PMem_AllocFromSource_NoDebug = 0x534F40;
        inline constexpr uintptr_t DB_IsXAssetDefault = 0x2A5960;
        inline constexpr uintptr_t scrVarPub = 0xA29D280;
    }

    namespace cheats
    {
        inline constexpr uintptr_t SV_RunFrame = 0x4A2C70;
        inline constexpr uintptr_t scrVmPub_top = 0xA2C60B8;
        inline constexpr uintptr_t Scr_AddString = 0x454AD0;
        inline constexpr uintptr_t RemoveRefToValue = 0x44E000;
        inline constexpr uintptr_t SL_ConvertToString = 0x44AF50;
        inline constexpr uintptr_t g_entities = 0x60293D0;
        inline constexpr uintptr_t BG_GetWeaponName = 0x1780A0;
        inline constexpr uintptr_t bg_weaponCompleteDefs = 0x22EE8A0;
        inline constexpr uintptr_t PlayerCmd_giveWeapon = 0x30ADD0;
        inline constexpr uintptr_t PlayerCmd_takeWeapon = 0x30B0F0;
        inline constexpr uintptr_t PlayerCmd_takeAllWeapons = 0x30B190;
        inline constexpr uintptr_t PlayerCmd_getCurrentWeapon = 0x30B220;
        inline constexpr uintptr_t PlayerCmd_hasWeapon = 0x30B4D0;
        inline constexpr uintptr_t PlayerCmd_switchToWeapon = 0x30B5B0;
        inline constexpr uintptr_t PlayerCmd_setWeaponAmmoClip = 0x30E070;
        inline constexpr uintptr_t PlayerCmd_setWeaponAmmoStock = 0x30E2D0;
        inline constexpr uintptr_t PlayerCmd_getWeaponAmmoStock = 0x30E600;
        inline constexpr uintptr_t PlayerCmd_dropItem = 0x30B670;
        inline constexpr uintptr_t PlayerCmd_Suicide = 0x313B30;
        inline constexpr uintptr_t PM_WeaponUseAmmo_subtract = 0x1768F0;
    }

    namespace assets
    {
        inline constexpr uintptr_t DB_EnumXAssets = 0x2A52B0;
        inline constexpr uintptr_t DB_GetXAssetName = 0x268E20;
    }
}
