#pragma once

namespace h1_addr
{
    namespace console
    {
        inline constexpr uintptr_t Cbuf_AddText = 0x11A4F0;
        inline constexpr uintptr_t Com_Error = 0x11A1B0;
        inline constexpr uintptr_t Sys_Error = 0x11B820;
        inline constexpr uintptr_t DB_LoadXFile_zoneName = 0x5BF108;
        inline constexpr uintptr_t DB_LoadXFile = 0x569F30;
        inline constexpr uintptr_t DB_UnloadXZone = 0x5BE470;
        inline constexpr uintptr_t DB_CreateDefaultEntry = 0x5BCE50;
        inline constexpr uintptr_t g_assetTypeNames = 0xC5B3C0;
        inline constexpr uintptr_t Cmd_Exec_f = 0x276AB0;
        inline constexpr uintptr_t Com_Frame_Try_Block_Function = 0x236DF0;
        inline constexpr uintptr_t cmd_textArray = 0x29BF390;
        inline constexpr uintptr_t cmd_functions = 0x29C45E0;
        inline constexpr uintptr_t Dvar_FindVar = 0x118520;
        inline constexpr uintptr_t Dvar_SetStringByHash = 0x119B90;
        inline constexpr uintptr_t Dvar_SetVariant = 0x274260;
        inline constexpr uintptr_t dvarKeysBool = 0xC74598;
        inline constexpr uintptr_t dvarKeysInt = 0xC745A8;
        inline constexpr uintptr_t dvarKeysFloat = 0xC745B8;
        inline constexpr uintptr_t dvarByteBool = 0x1CBD594;
        inline constexpr uintptr_t dvarByteInt = 0x1CBD598;
        inline constexpr uintptr_t dvarByteFloat = 0x1CBD59C;
        inline constexpr uintptr_t dvarHashTable = 0x299A370;
        inline constexpr uintptr_t dvarMalleableKeys = 0xC74598;
        inline constexpr uintptr_t dvarMalleableIndex = 0x1CBD594;
        inline constexpr uintptr_t Key_KeynumToString = 0x528F50;
        inline constexpr uintptr_t Dvar_RegisterBool = 0x1189C0;
        inline constexpr uintptr_t Dvar_RegisterString = 0x1193F0;
        inline constexpr uintptr_t cmd_args = 0x1CBD5A0;
    }

    namespace input
    {
        inline constexpr uintptr_t CL_KeyEvent = 0x2580E0;
        inline constexpr uintptr_t CL_ExecBinding = 0x1A61C0;
        inline constexpr uintptr_t CL_LocalClientNumFromControllerIndex = 0x13D500;
        inline constexpr uintptr_t Key_GetCommandAssignmentInternal = 0x298EA0;
        inline constexpr uintptr_t Key_KeynumToLocalizedString = 0x528F50;
        inline constexpr uintptr_t keyNames = 0xC4CFF0;
        inline constexpr uintptr_t bindCommands = 0xC4EAA0;
        inline constexpr uintptr_t playerKeys = 0x1DBE9A0;
        inline constexpr uintptr_t gamepadTable = 0xE86BBF0;
        inline constexpr uintptr_t Sys_ShowKeyboard = 0x1A8D30;
        inline constexpr uintptr_t IsGamepadEnabled_slot = 0xC507D8;
        inline constexpr uintptr_t Com_SetLocalizedErrorMessage = 0x1796A0;
        inline constexpr uintptr_t LUI_OpenPopup = 0x3DD7C0;
        inline constexpr uintptr_t LUI_BeginEvent = 0x3DD1E0;
        inline constexpr uintptr_t LUI_CallEvent = 0x3E4660;
        inline constexpr uintptr_t LUI_GetRootData = 0x3D82F0;
        inline constexpr uintptr_t lua_setfield = 0xADE050;
        inline constexpr uintptr_t lua_pushlstring = 0xAD87F0;
        inline constexpr uintptr_t luiEventDepth = 0x5E1E6C0;
        inline constexpr uintptr_t luiEventMainThread = 0x5F56228;
        inline constexpr uintptr_t luiEventRenderThread = 0x5F56229;
        inline constexpr uintptr_t luiEventMutex = 0xE701908;
        inline constexpr uintptr_t luaVM = 0x5E1E770;
        inline constexpr uintptr_t luiClients = 0x5F7F0C0;
        inline constexpr uintptr_t UIRootFull = 0x5F7F090;
        inline constexpr uintptr_t luiRoots = 0x5F7ED50;
        inline constexpr uintptr_t luiFullscreenOnly = 0xC74864;
        inline constexpr uintptr_t luiWaitingForKeyBind = 0x5F7ED18;
        inline constexpr uintptr_t clientActive = 0x28E5368;
        inline constexpr uintptr_t kButtons = 0x2A20610;
        inline constexpr uintptr_t clientUIActivesCatchers = 0x26DF1F8;
        inline constexpr uintptr_t frameMsec = 0x28E9570;
        inline constexpr uintptr_t frameTime = 0x1DBC690;
        inline constexpr uintptr_t controllerSplitscreenFlag = 0x1DBADD0;
        inline constexpr uintptr_t controllerSplitscreenIndex = 0x1DBC650;
        inline constexpr uintptr_t controllerClients = 0x29DB0F0;
    }

    namespace drawing
    {
        inline constexpr uintptr_t materialPoolFree = 0x69FB1D8;
        inline constexpr uintptr_t imagePoolFree = 0x7E87E80;
        inline constexpr uintptr_t materialStreamInfo = 0xA4D8E88;
        inline constexpr uintptr_t Image_StreamReset = 0x5C76D0;
        inline constexpr uintptr_t DB_FindXAssetHeader = 0x5B6590;
        inline constexpr uintptr_t R_RegisterFont = 0x99CE40;
        inline constexpr uintptr_t R_TextWidth = 0x99CF50;
        inline constexpr uintptr_t R_AddCmdDrawText = 0x9C0570;
        inline constexpr uintptr_t R_AddCmdDrawStretchPic = 0x51C650;
        inline constexpr uintptr_t R_EndFrame = 0x526008;
        inline constexpr uintptr_t scrPlaceFull = 0x6156220;
        inline constexpr uintptr_t colorTableSpare = 0xC44AC0;
        inline constexpr uintptr_t RB_LookupColor_clamp = 0x9F8EAC;
        inline constexpr uintptr_t RB_LookupColor_range = 0x9F8EB6;
        inline constexpr uintptr_t RB_LookupColor_table = 0x9F8EBF;
        inline constexpr uintptr_t teamColors = 0x11D6A224;
        inline constexpr uintptr_t redDotHighlightRange = 0x2D088B;
        inline constexpr uintptr_t R_SetRenderSize = 0x9A0655;
        inline constexpr uintptr_t renderModeSize = 0x11DB9B68;
        inline constexpr uintptr_t renderSize = 0x11D6A5F0;
        inline constexpr uintptr_t clientRenderSize = 0x1CC7910;
        inline constexpr uintptr_t R_Init_sceneTargets = 0x9A1850;
        inline constexpr uintptr_t R_Init_sceneTargetsEnd = 0x9A4460;
        inline constexpr uintptr_t R_Init_tileOcclusion = 0x9A7C9D;
        inline constexpr uintptr_t R_Init_tileOcclusionEnd = 0x9A7DC8;
        inline constexpr uintptr_t R_Init_hemiAO = 0x9A7E62;
        inline constexpr uintptr_t R_Init_hemiAOEnd = 0x9A82AF;
        inline constexpr uintptr_t imageProgs = 0x11C58BC0;
        inline constexpr uintptr_t frameBufferImage = 0x11C591D8;
        inline constexpr uintptr_t sharedDepthTarget = 0x11DB5F00;
        inline constexpr uintptr_t luminancePasses = 0x16C6380;
        inline constexpr uintptr_t renderThread = 0xEC99888;
        inline constexpr uintptr_t startedRenderThread = 0x11DB9A81;
        inline constexpr uintptr_t haveThreadOwnership = 0x11DB9A80;
        inline constexpr uintptr_t remoteScreenUpdateNesting = 0x11DB9A98;
        inline constexpr uintptr_t renderCompletedEvent = 0xEC99CE8;
        inline constexpr uintptr_t renderCompletedEventManual = 0xEC99CE0;
        inline constexpr uintptr_t rendererRunningEvent = 0xEC99CD8;
        inline constexpr uintptr_t wakeRendererEvent = 0xEC99D08;
        inline constexpr uintptr_t renderPausedEvent = 0xEC99CC8;
        inline constexpr uintptr_t renderPausedEventManual = 0xEC99CC0;
        inline constexpr uintptr_t rendererMutex = 0xE701900;
        inline constexpr uintptr_t rendererOwner = 0xEC99D98;
        inline constexpr uintptr_t rendererWaiters = 0x143C5098;
        inline constexpr uintptr_t RB_CopyCompressedScene_pickShader = 0x9E4B31;
        inline constexpr uintptr_t CG_RegisterDvars_fovReset = 0x48C407;
        inline constexpr uintptr_t RB_CopyCompressedScene_fallback = 0x9E4869;
    }

    namespace lua
    {
        inline constexpr uintptr_t LUI_ReportError = 0x3D9C80;
        inline constexpr uintptr_t hks_tolstring = 0x3AE0B0;
        inline constexpr uintptr_t Lua_LoadFunction = 0x386C70;
        inline constexpr uintptr_t luaL_traceback = 0x3B6440;
        inline constexpr uintptr_t Engine_GetDvarBool = 0x30F190;
        inline constexpr uintptr_t LUI_RequireModule = 0x3D9DD0;
        inline constexpr uintptr_t LUI_Restart = 0x5299B0;
        inline constexpr uintptr_t LuaFile_Reader = 0x3D7AD0;
        inline constexpr uintptr_t luiState = 0x5E1E770;
        inline constexpr uintptr_t luiFrontEnd = 0xC74864;
        inline constexpr uintptr_t luiFFotDChecked = 0x5F7F177;
        inline constexpr uintptr_t Parser_LocalVarLimitBranch = 0x396878;
        inline constexpr uintptr_t Code_RegisterLimitImmediates[] = {
            0x39082F, 0x391FE9, 0x3925EB, 0x392651, 0x39277E, 0x393BF9, 0x394648, 0x395347,
            0x396D2D, 0x396D9B, 0x39867E, 0x399972, 0x399D0D, 0x399F3E, 0x39B39D, 0x39CC55,
        };
    }

    namespace online
    {
        inline constexpr uintptr_t playlistVersion = 0xB299344;
        inline constexpr uintptr_t g_partyData = 0x1CBEA10;
        inline constexpr uintptr_t g_lobbyData = 0x614A240;
        inline constexpr uintptr_t Lobby_GetMemberName_push = 0x423D6E;
        inline constexpr uintptr_t Live_CanPlayOnline = 0x13D600;
        inline constexpr uintptr_t Live_CheckProfanity = 0x567840;
        inline constexpr uintptr_t CL_BuildUserinfo = 0x7B6840;
        inline constexpr uintptr_t liveUsers = 0x1CBE580;
        inline constexpr uintptr_t Keyboard_Update_characterCheck = 0x1A9538;
        inline constexpr uintptr_t Live_GetOnlineRestriction = 0x13D740;
        inline constexpr uintptr_t Live_GetControllerUser = 0x13D500;
        inline constexpr uintptr_t Live_GetOnlineDataMissing = 0x173600;
        inline constexpr uintptr_t OnlineData_IsReady = 0x178340;
        inline constexpr uintptr_t Live_OnDemonwareDisconnect = 0x1733C0;
        inline constexpr uintptr_t Party_IsHostWaitingOnMembers = 0x1B7620;
        inline constexpr uintptr_t HostHandle_GetStatus = 0x8FE8F0;
        inline constexpr uintptr_t NET_Init_netPortDefault = 0x128C1A;
        inline constexpr uintptr_t Live_ShowPlusUpsell = 0x7843D0;
        inline constexpr uintptr_t LocalProfile_sessionCompare = 0x53C863;
        inline constexpr uintptr_t Live_PlusRequired_stateJump = 0x2EBDB8;
        inline constexpr uintptr_t Live_LoggedOffCheck_stateJump = 0x87832E;
        inline constexpr uintptr_t CL_ToggleSplitscreenPlayer_signInJump = 0x25A573;
        inline constexpr uintptr_t CL_CheckSplitscreenOnlineStats_signInJump = 0x148C45;
        inline constexpr uintptr_t LiveTask_failureCheck = 0x87AE4D;
        inline constexpr uintptr_t LUI_DispatchEvent = 0x3DD1E0;
        inline constexpr uintptr_t npPlusState = 0x1CBE110;
        inline constexpr uintptr_t contentState = 0xB299338;
    }

    namespace server
    {
        inline constexpr uintptr_t SV_DirectConnect_unregisteredJz = 0x8436B6;
        inline constexpr uintptr_t SV_UserinfoChanged_partyAddressDrop = 0x844CEC;
        inline constexpr uintptr_t sv_checksum = 0x1EAFCE0;
        inline constexpr uintptr_t protocolOverride = 0x1EAFEB8;
        inline constexpr uintptr_t sv_running = 0x1CBD6F8;
        inline constexpr uintptr_t svs_numclients = 0x22B7E0C;
        inline constexpr uintptr_t svsClients = 0x22B7E10;
        inline constexpr uintptr_t SV_KickClientNum = 0x83DD20;
        inline constexpr uintptr_t SV_SendServerCommand = 0x248070;
        inline constexpr uintptr_t SV_Map = 0x8421B0;
        inline constexpr uintptr_t BotSettings_GetActive = 0xA32FD0;
        inline constexpr uintptr_t BotSettings_Get = 0xA330D0;
        inline constexpr uintptr_t bot_connectType = 0xF7D13D0;
        inline constexpr uintptr_t Dvar_SetVariant = 0x274260;
    }

    namespace client
    {
        inline constexpr uintptr_t CG_DeployServerCommand = 0x29A4C0;
        inline constexpr uintptr_t cgArray = 0x6128F90;
    }

    namespace content
    {
        inline constexpr uintptr_t LiveStorage_IsItemUnlockedFromTable_LocalClient = 0x2305A0;
        inline constexpr uintptr_t LiveStorage_IsItemUnlockedFromTable = 0x22DC80;
        inline constexpr uintptr_t LiveStorage_GetLootItemSource = 0x22F540;
        inline constexpr uintptr_t Lua_GetItemLockState_state = 0x32510E;
        inline constexpr uintptr_t Lua_GetItemLockState_status = 0x3251CB;
        inline constexpr uintptr_t Lua_GetItemLockState_reason = 0x3251EA;
        inline constexpr uintptr_t Lua_GetItemLockState_locked = 0x325250;
        inline constexpr uintptr_t Lua_GetItemLockState_unloaded = 0x3252E7;
        inline constexpr uintptr_t Lua_GetItemLockStateByItemRef_status = 0x325413;
        inline constexpr uintptr_t Lua_GetItemLockStateByItemRef_locked = 0x32547C;
        inline constexpr uintptr_t Lua_GetItemLockStateByItemRef_unloaded = 0x325511;
        inline constexpr uintptr_t Lua_Inventory_GetItemQuantity_source = 0x326750;
        inline constexpr uintptr_t lockStateLocked = 0xB933D5;
        inline constexpr uintptr_t mapTable = 0xC660D0;
        inline constexpr uintptr_t Content_IsInstallComplete = 0x2600F0;
        inline constexpr uintptr_t contentDlcCount = 0x106EAAD4;
        inline constexpr uintptr_t contentDlcTable = 0x106EAB60;
    }

    namespace party
    {
        inline constexpr uintptr_t CL_CheckForResend_connectGate = 0x2CBBF2;
        inline constexpr uintptr_t PartyGo_privateGate = 0x2EB066;
        inline constexpr uintptr_t PartyGo_partyGate = 0x2EB073;
        inline constexpr uintptr_t Party_Launch_gate1 = 0x53E850;
        inline constexpr uintptr_t Party_Launch_gate2 = 0x53E85D;
        inline constexpr uintptr_t Party_Launch_gate3 = 0x53E86A;
        inline constexpr uintptr_t Party_Launch_gate4 = 0x53E877;
        inline constexpr uintptr_t Party_Launch_gate5 = 0x53E8C4;
        inline constexpr uintptr_t Party_Update = 0x5426E0;
        inline constexpr uintptr_t Party_Frame = 0x167980;
        inline constexpr uintptr_t vlobbyCostumeValid = 0x28E96E4;
        inline constexpr uintptr_t vlobbyCostume = 0x28E96F0;
    }

    namespace gsc
    {
        inline constexpr uintptr_t Scr_LoadScriptInternal = 0x7DAC10;
        inline constexpr uintptr_t Scr_GetFunctionHandle = 0x7DA7E0;
        inline constexpr uintptr_t Scr_ExecThreadInternal = 0x7E28C0;
        inline constexpr uintptr_t Scr_FreeThread = 0x7DF9E0;
        inline constexpr uintptr_t PMem_AllocFromSource_NoDebug = 0x8C69A0;
        inline constexpr uintptr_t DB_IsXAssetDefault = 0x5B6E60;
        inline constexpr uintptr_t GScr_LoadScripts_gameTypeLoaded = 0x2458D7;
        inline constexpr uintptr_t G_InitGame_initStructsReturn = 0x6796D2;
        inline constexpr uintptr_t G_InitGame_startGameTypeReturn = 0x679CB3;
        inline constexpr uintptr_t scrVarPub = 0xF79E000;
        inline constexpr uintptr_t vlobbyFlags = 0x1CBEA00;
    }

    namespace net
    {
        inline constexpr uintptr_t imp_sceNetRecvfrom = 0xC72E98;
        inline constexpr uintptr_t imp_sendto = 0xC72EA8;
        inline constexpr uintptr_t ipSocket = 0xE86FA48;
        inline constexpr uintptr_t NET_SendPacket_broadcastAddress = 0x789707;
        inline constexpr uintptr_t entityTypeFields = 0xC64430;
        inline constexpr uintptr_t CL_GetConfigString = 0x51AE70;
        inline constexpr uintptr_t CL_ConnectionlessPacket_transientPartyJz = 0x2E7D7D;
        inline constexpr uintptr_t NetConstStrings_Load = 0x478680;
        inline constexpr uintptr_t NetConstStrings_AddList = 0x478490;
        inline constexpr uintptr_t netConstStringsLoaded = 0x607E7C9;
        inline constexpr uintptr_t ncsChecksum = 0x607E7CC;
        inline constexpr uintptr_t netConstStringHash = 0x607E7E0;
        inline constexpr uintptr_t netConstStringLists = 0x60864E0;
        inline constexpr uintptr_t MSG_ReadEntity_animClass = 0x7BC1A6;
        inline constexpr uintptr_t netConstStringNodes = 0x6086690;
        inline constexpr uintptr_t netConstStringConfigTypes = 0x6086E90;
        inline constexpr uintptr_t ncsChecksumSeed = 0xB010D34;
        inline constexpr uintptr_t Com_LoadInfoString = 0x7A5D70;
        inline constexpr uintptr_t CL_ConnectAndPreloadMap = 0x26A460;
        inline constexpr uintptr_t CL_ConnectAndPreloadMap_activeCheck = 0x26ABA3;
        inline constexpr uintptr_t NET_SendPacket = 0x789340;
        inline constexpr uintptr_t NET_GetPacket = 0x788FF0;
        inline constexpr uintptr_t CL_WritePacket = 0x1BBA50;
        inline constexpr uintptr_t Live_ActivateLoadout = 0x22CFF0;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate = 0x7B8F60;
        inline constexpr uintptr_t MSG_ReadDeltaGlass = 0x4DAC60;
        inline constexpr uintptr_t clientConnectionState = 0x26DF268;
        inline constexpr uintptr_t clientKeyCatchers = 0x26DF264;
        inline constexpr uintptr_t clientUIActives = 0x26DF010;
        inline constexpr uintptr_t CL_UpdateActiveLocalClients = 0x1740C0;
        inline constexpr uintptr_t CG_SetupLocalClientSlots = 0x7CD8C0;
        inline constexpr uintptr_t StringTable_SetDvarFromRandomRow = 0x1995C0;
        inline constexpr uintptr_t clientLocalMode = 0x26DF014;
        inline constexpr uintptr_t clientActives = 0x28E5368;
        inline constexpr uintptr_t clientConnections = 0x28E5370;
        inline constexpr uintptr_t localClientCount = 0x1DBADB8;
        inline constexpr uintptr_t Com_Restart_freeServerHunkUser = 0x5B778A;
        inline constexpr uintptr_t CL_AllocateConnections = 0x1AAAB0;
        inline constexpr uintptr_t SV_KillLocalServer = 0x177F40;
        inline constexpr uintptr_t CL_ParseServerMessage_checksumJz = 0x522F40;
        inline constexpr uintptr_t CL_ParseServerMessage_constantTextJa = 0x5232B5;
        inline constexpr uintptr_t Netchan_fragmentSizes[] = { 0x7BE410, 0x7BE43C, 0x7BE44E, 0x7BE5D0, 0x7BE683, 0x7BEA12 };
        inline constexpr uintptr_t msgHuffmanEncode = 0xB71280;
        inline constexpr uintptr_t msgHuffmanDecode = 0xB71680;
        inline constexpr uintptr_t MSG_WriteDeltaUsercmd_buttonBits = 0x1BDCA4;
        inline constexpr uintptr_t MSG_WriteDeltaUsercmd_buttonMask = 0x1BDCAD;
        inline constexpr uintptr_t MSG_WriteDeltaUsercmd_buttonBits2 = 0x1BDCD7;
        inline constexpr uintptr_t playerStateFields = 0xEC98F60;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate_fieldRefs[] = { 0x7B9135, 0x7B929A, 0x7B95B6, 0x7B960E };
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate_fieldCounts[] = { 0x7B903F, 0x7B9057, 0x7B92C4, 0x7B95FE };
        inline constexpr uintptr_t clientStateFields = 0xEC98B00;
        inline constexpr uintptr_t MSG_ReadDeltaClient_fieldCount = 0x7B8DBB;
        inline constexpr uintptr_t entityStateFields[] = { 0xEC96C80, 0xEC97080, 0xEC984C0, 0xEC96E80 };
        inline constexpr uintptr_t glassPending = 0x60F93F0;
        inline constexpr uintptr_t glassPieceCount = 0xAC98C6C;
        inline constexpr uintptr_t glassPieces = 0xAC98C70;
    }

    namespace profile
    {
        inline constexpr uintptr_t gamerProfiles = 0x6141810;
        inline constexpr uintptr_t GamerProfile_Save = 0x52C880;
        inline constexpr uintptr_t GamerProfile_UpdateSystemDvars = 0x52AA50;
        inline constexpr uintptr_t SetAndEnableCustomClanTag_caretCheck = 0x316699;
        inline constexpr uintptr_t SetAndEnableCustomClanTag_caretCheck2 = 0x316853;
        inline constexpr uintptr_t ClearCustomClanTag_caretCheck = 0x316A8B;
        inline constexpr uintptr_t GamerProfile_CleanClanTag_caretCheck = 0x52AD59;
        inline constexpr uintptr_t GamerProfile_LoadClanTag_caretCheck = 0x52C818;
    }

    namespace stats
    {
        inline constexpr uintptr_t playerStats = 0xE99FBA0;
        inline constexpr uintptr_t LiveStats_ResetToDefault = 0x228DE0;
        inline constexpr uintptr_t LiveStats_MarkLoaded = 0x229FC0;
        inline constexpr uintptr_t LiveStorage_EncryptPersistentData = 0x229380;
        inline constexpr uintptr_t LiveStorage_DecryptPersistentData = 0x229BA0;
        inline constexpr uintptr_t persistentDataGroups = 0x0C74B40;
        inline constexpr uintptr_t LiveStorage_ReadStatsFromSaveData = 0x792580;
        inline constexpr uintptr_t LiveStorage_WriteStatsToSaveData = 0x792C50;
    }

    namespace serve
    {
        inline constexpr uintptr_t SV_PacketEvent = 0x234010;
        inline constexpr uintptr_t SV_SendClientGameState = 0x84A870;
        inline constexpr uintptr_t SV_WriteSnapshotToClient = 0x865E10;
        inline constexpr uintptr_t SV_SendMessageToClient = 0x8688E0;
        inline constexpr uintptr_t SV_SendMessageToClient_huffman = 0x8689B1;
        inline constexpr uintptr_t SV_TransmitNextFragment = 0x86BA70;
        inline constexpr uintptr_t SV_DropClient = 0x842D00;
        inline constexpr uintptr_t SV_ExecuteClientMessage_buttonBits = 0x846F01;
        inline constexpr uintptr_t SV_ExecuteClientMessage_buttonMask = 0x846F1A;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate = 0x7C0FD0;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_tables[] = { 0x7C11BD, 0x7C17CB };
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_fieldCount = 0x7C16A7;
        inline constexpr uintptr_t MSG_WriteDeltaPlayerstate_fieldLimit = 0x7C16BA;
        inline constexpr uintptr_t MSG_WriteDeltaClient_table = 0x7C09C7;
        inline constexpr uintptr_t MSG_WriteDeltaClient_fieldCount = 0x7C0A01;
        inline constexpr uintptr_t MSG_WriteDeltaEntity_tables = 0x7BFCAD;
        inline constexpr uintptr_t MSG_HuffmanDecompress = 0x7B8410;
    }

    namespace cheats
    {
        inline constexpr uintptr_t SV_RunFrame = 0x2336E0;
        inline constexpr uintptr_t scrVmPub_top = 0xF7C6E28;
        inline constexpr uintptr_t Scr_AddString = 0x7E41E0;
        inline constexpr uintptr_t RemoveRefToValue = 0x7DFEF0;
        inline constexpr uintptr_t scrMemTreeBuffer = 0xECA1D58;
        inline constexpr uintptr_t g_entities = 0xAD87AA0;
        inline constexpr uintptr_t BG_GetWeaponName = 0x4B4D70;
        inline constexpr uintptr_t BG_GetWeaponField = 0x4B64A0;
        inline constexpr uintptr_t PlayerCmd_giveWeapon = 0x63FAA0;
        inline constexpr uintptr_t PlayerCmd_takeWeapon = 0x63FF90;
        inline constexpr uintptr_t PlayerCmd_takeAllWeapons = 0x640220;
        inline constexpr uintptr_t PlayerCmd_getCurrentWeapon = 0x640380;
        inline constexpr uintptr_t PlayerCmd_hasWeapon = 0x6406D0;
        inline constexpr uintptr_t PlayerCmd_switchToWeapon = 0x640A80;
        inline constexpr uintptr_t PlayerCmd_setWeaponAmmoClip = 0x6481F0;
        inline constexpr uintptr_t PlayerCmd_setWeaponAmmoStock = 0x6485D0;
        inline constexpr uintptr_t PlayerCmd_getWeaponAmmoStock = 0x648D80;
        inline constexpr uintptr_t PlayerCmd_dropItem = 0x641340;
        inline constexpr uintptr_t PlayerCmd_Suicide = 0x655480;
        inline constexpr uintptr_t PM_WeaponUseAmmo_subtract = 0x4B137A;
    }

    namespace assets
    {
        inline constexpr uintptr_t DB_EnumXAssets = 0x5BD280;
        inline constexpr uintptr_t DB_XAssetGetNameHandler = 0xC5B820;
    }
}
