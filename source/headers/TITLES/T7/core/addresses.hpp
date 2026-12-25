#pragma once

namespace t7_addr
{
    namespace console
    {
        inline constexpr uintptr_t Cbuf_AddText = 0xEE44C0;
        inline constexpr uintptr_t cmd_textArray = 0xBBFF560;
        inline constexpr uintptr_t Com_Frame = 0xF0B8A0;
        inline constexpr uintptr_t Com_Error = 0xEF35B0;
        inline constexpr uintptr_t Dvar_SetVariant_protectedError = 0xFB81E4;
        inline constexpr uintptr_t Dvar_Find = 0xFB6ED0;
        inline constexpr uintptr_t Dvar_String = 0xFB69C0;
        inline constexpr uintptr_t Dvar_SetByName = 0xFBC5A0;
        inline constexpr uintptr_t dvarHashTable = 0xCE5CE10;
        inline constexpr uintptr_t Dvar_SetInt = 0xFBB9C0;
        inline constexpr uintptr_t Dvar_Reset = 0xFBC7D0;
        inline constexpr uintptr_t sv_cheats = 0xCAC12E0;
        inline constexpr uintptr_t dvar_cheats = 0xCE5EE10;
        inline constexpr uintptr_t dvarMainThreadWriteAllowed = 0xCE5EE18;
        inline constexpr uintptr_t Dvar_GetBool = 0xFB7200;
        inline constexpr uintptr_t Dvar_SetBool = 0xFBB890;
        inline constexpr uintptr_t Dvar_SetString = 0xFBC240;
        inline constexpr uintptr_t Dvar_RegisterVariant = 0xFB8CC0;
        inline constexpr uintptr_t dvarReaders = 0xCE5CE04;
        inline constexpr uintptr_t dvarWriter = 0xCE5CE08;
        inline constexpr uintptr_t SL_GetStringOfSize = 0x783A50;
        inline constexpr uintptr_t scrStringBase = 0x33C3848;
        inline constexpr uintptr_t SL_FreeString = 0x784060;
        inline constexpr uintptr_t scrStringHash = 0x33C8880;
        inline constexpr uintptr_t g_dvarCount = 0xCDDCDD4;
        inline constexpr uintptr_t s_dvarPool = 0xCDDCE00;
        inline constexpr uintptr_t cmd_functions = 0xBBFF5A8;
        inline constexpr uintptr_t sessionModeState = 0xBC20268;
        inline constexpr uintptr_t Com_GetBspPath = 0xFA8D10;
        inline constexpr uintptr_t ErrorDialog = 0xEF26E0;
        inline constexpr uintptr_t Cmd_Exec_f = 0xEE76A0;
        inline constexpr uintptr_t Cmd_Exec_f_found = 0xEE77D9;
        inline constexpr uintptr_t Dvar_SetFromString_parsed = 0xFBC517;
        inline constexpr uintptr_t buildDate = 0x12F1102;
    }

    namespace input
    {
        inline constexpr uintptr_t Keyboard_charMask = 0xF8C777;
        inline constexpr uintptr_t Keyboard_offensiveMask = 0xF8C870;
        inline constexpr uintptr_t Keyboard_clanCharsBranch = 0xF8CEDE;
        inline constexpr uintptr_t Keyboard_clanReservedBranch = 0xF8CF07;
        inline constexpr uintptr_t ClanTag_Verify = 0xF8EC70;
        inline constexpr uintptr_t inputState = 0x35BC250;
        inline constexpr uintptr_t inputKeyCatcher = 0x35E02E0;
        inline constexpr uintptr_t inputChatFlag = 0x35E02A0;
        inline constexpr uintptr_t inputChatLines = 0x35E2B0C;
        inline constexpr uintptr_t inputChatA = 0x35E2AF0;
        inline constexpr uintptr_t inputChatB = 0x35E2AF4;
        inline constexpr uintptr_t inputChatC = 0x35E2AF8;
        inline constexpr uintptr_t inputChatShort = 0x35E2C0C;
        inline constexpr uintptr_t inputChatWide = 0x35E2C10;
        inline constexpr uintptr_t IME_KeyboardEvent = 0xECA350;
        inline constexpr uintptr_t UI_KeyboardOpen = 0xF8B520;
        inline constexpr uintptr_t UI_KeyboardResult = 0xF8C540;
        inline constexpr uintptr_t keyboardActive = 0xCCE6240;
        inline constexpr uintptr_t keyboardType = 0xCCE6244;
        inline constexpr uintptr_t keyboardText = 0xCCE6650;
        inline constexpr uintptr_t keyboardDefaultText = 0xCCE6860;
        inline constexpr uintptr_t IN_Frame = 0xEC9520;
        inline constexpr uintptr_t CL_CreateCmd = 0x798330;
        inline constexpr uintptr_t CL_KeyEvent = 0x7B77C0;
        inline constexpr uintptr_t CL_ExecBinding = 0x79DCB0;
        inline constexpr uintptr_t frameTime = 0xBC20570;
        inline constexpr uintptr_t gamepads = 0xB8DC1E0;
        inline constexpr uintptr_t GPad_UpdateFeedbacks = 0xEC8780;
        inline constexpr uintptr_t kButtons = 0x3592B80;
        inline constexpr uintptr_t keyStates = 0x35E2C20;
        inline constexpr uintptr_t keyNames = 0x35E6C50;
        inline constexpr uintptr_t padBindCommands = 0x15C2EA0;
        inline constexpr uintptr_t inputLock = 0xB233890;
        inline constexpr uintptr_t clsFrameTime = 0x35EC0F4;
        inline constexpr uintptr_t CL_SetLastInputDevice = 0xEE86E0;
        inline constexpr uintptr_t CL_NotifyInputDevice = 0xEE8590;
        inline constexpr uintptr_t CL_LoadPadBindings = 0x966A30;
        inline constexpr uintptr_t Lua_LastInputGamepad = 0xE81AC0;
        inline constexpr uintptr_t Lua_LastInputMouse = 0xE81B90;
        inline constexpr uintptr_t Key_BindingText = 0xFA3280;
        inline constexpr uintptr_t Key_SpecialText = 0xFA35D0;
        inline constexpr uintptr_t Key_Name = 0x7BC9F0;
        inline constexpr uintptr_t SEH_Localize = 0xF8E430;
        inline constexpr uintptr_t Dvar_Int = 0xFB72D0;
        inline constexpr uintptr_t languageDvar = 0xCC3DEF0;
        inline constexpr uintptr_t primaryClient = 0x161DA80;
    }

    namespace account
    {
        inline constexpr uintptr_t platformUsers = 0x1612960;
        inline constexpr uintptr_t entitlementFutures = 0xB8DA110;
        inline constexpr uintptr_t LiveUser_UserGetXuid = 0xD5A740;
        inline constexpr uintptr_t IsProfileLoggedOnAndOnline = 0xE2A0A0;
        inline constexpr uintptr_t IsAnyControllerMPRestricted = 0xE1C1F0;
        inline constexpr uintptr_t IsSignedIntoPSN = 0xE4D9B0;
        inline constexpr uintptr_t IsSignedInToLive = 0xE8A970;
        inline constexpr uintptr_t IsSignedIn = 0xE8A8B0;
        inline constexpr uintptr_t IsProfileSignedIn = 0xE88E50;
        inline constexpr uintptr_t LiveIsControllerSignedIn = 0xE26570;
        inline constexpr uintptr_t AreStatsFetched = 0xE8B420;
        inline constexpr uintptr_t IsPlusAuthorized = 0xE4E240;
        inline constexpr uintptr_t PlusCheckStart = 0xD5A490;
        inline constexpr uintptr_t HasCompletedCheckingRestrictions = 0xE4E420;
        inline constexpr uintptr_t IsUserChatRestricted = 0xE4E9A0;
        inline constexpr uintptr_t IsUserContentRestricted = 0xE4E910;
        inline constexpr uintptr_t IsDeviceRestrictingContent = 0xE4E850;
        inline constexpr uintptr_t DisplayNpAvailabilityErrors = 0xE4D690;
        inline constexpr uintptr_t DisplayNpError = 0xE4D810;
        inline constexpr uintptr_t PublicProfile_blocks = 0x9AF72F0;
        inline constexpr uintptr_t PublicProfile_default = 0xCF2470;
        inline constexpr uintptr_t PCache_GetEntry = 0xD09DC0;
        inline constexpr uintptr_t LiveStats_GetClanTagText = 0xD26260;
        inline constexpr uintptr_t LiveStats_SetClanTagText = 0xD25E60;
        inline constexpr uintptr_t uiControllerModels = 0xB5C7292;
        inline constexpr uintptr_t UI_FindModel = 0xE95CC0;
        inline constexpr uintptr_t UI_SetModelString = 0xE963D0;
    }

    namespace emblem
    {
        inline constexpr uintptr_t Profile_Set = 0xCF1400;
        inline constexpr uintptr_t Cmd_SetRandomDefaultBackground = 0xF88E40;
        inline constexpr uintptr_t EditBuffer = 0xCCE14C0;
        inline constexpr uintptr_t Background_DefaultFor = 0x1102950;
        inline constexpr uintptr_t Background_Count = 0xE91DF80;
        inline constexpr uintptr_t Background_CategoryCount = 0xE905560;
        inline constexpr uintptr_t Background_CategoryZero = 0xE905568;
        inline constexpr uintptr_t Background_Table = 0xE9282D8;
        inline constexpr uintptr_t Background_Limit = 0xE911778;
        inline constexpr uintptr_t Emblem_WriteLayers = 0x110B460;
        inline constexpr uintptr_t Storage_GetDDL = 0xF7D8A0;
        inline constexpr uintptr_t EmblemSlots_Default = 0x160FD40;
    }

    namespace profile
    {
        inline constexpr uintptr_t publicProfileDdl = 0x9AF6EF8;
        inline constexpr uintptr_t emblemContext = 0x9AF7090;
        inline constexpr uintptr_t Emblem_ReadProfile = 0x1107880;
        inline constexpr uintptr_t Emblem_WriteProfile = 0x110B370;
        inline constexpr uintptr_t DDL_Validate = 0x104EA90;
        inline constexpr uintptr_t DDL_Reset = 0x104E640;
        inline constexpr uintptr_t DDL_FindField = 0x8663D0;
        inline constexpr uintptr_t DDL_ReadBits = 0x104E740;
        inline constexpr uintptr_t DDL_GetValue = 0x104DDA0;
        inline constexpr uintptr_t DDL_GetString = 0x104D8B0;
        inline constexpr uintptr_t GamerProfile_GetBuffer = 0xF7D8A0;
        inline constexpr uintptr_t GamerProfile_SetDataByName = 0x9660C0;
        inline constexpr uintptr_t gamerProfileRoots = 0xCC1BE00;
        inline constexpr uintptr_t Zip_Compress = 0xFB3CF0;
        inline constexpr uintptr_t Zip_Decompress = 0xFB3EB0;
    }

    namespace network
    {
        inline constexpr uintptr_t ipSocket = 0xBADFAFC;
        inline constexpr uintptr_t netPortDefault = 0xF228BB;
        inline constexpr uintptr_t qportBase = 0xC21E3F8;
        inline constexpr uintptr_t IsClientMuted = 0xD94690;
    }

    namespace server
    {
        inline constexpr uintptr_t svsClients = 0xCA04E98;
        inline constexpr uintptr_t netFieldChecksum = 0xC21D4A0;
        inline constexpr uintptr_t SV_UserinfoChanged_keyBranch = 0xF435A8;
        inline constexpr uintptr_t SV_UserMove = 0xF45C10;
        inline constexpr uintptr_t SV_UserMove_quickField68 = 0xF466C5;
        inline constexpr uintptr_t SV_UserMove_fullField68 = 0xF467A2;
        inline constexpr uintptr_t MSG_ReadDeltaKeyShort = 0xF14CF0;
        inline constexpr uintptr_t ClientThink_real = 0x971DC0;
        inline constexpr uintptr_t ClientSpawn = 0x979E40;
        inline constexpr uintptr_t PmoveSingle = 0x1126B10;
        inline constexpr uintptr_t ScrCmd_DoDamage = 0xA81120;
        inline constexpr uintptr_t G_Damage = 0x9DB2E0;
        inline constexpr uintptr_t player_die = 0x9D4B10;
        inline constexpr uintptr_t pmoveStateTables = 0x15FF820;
        inline constexpr uintptr_t levelRoundsPlayed = 0x6381ABC;
        inline constexpr uintptr_t levelTime = 0x6375F94;
        inline constexpr uintptr_t levelStartTime = 0x6375FA0;
        inline constexpr uintptr_t GScr_GameModeIsUsingXP = 0xA2FD60;
        inline constexpr uintptr_t GScr_GameModeIsUsingStats = 0xA2FE40;
        inline constexpr uintptr_t PlayerCmd_AddRankXP = 0x932FF0;
        inline constexpr uintptr_t PlayerCmd_AddRankXPValue = 0x934790;
        inline constexpr uintptr_t PlayerCmd_AddWeaponStat = 0x921AA0;
        inline constexpr uintptr_t PlayerCmd_PlayLocalSound = 0x9C3290;
        inline constexpr uintptr_t PlayerCmd_Suicide = 0x9A6AF0;
        inline constexpr uintptr_t GScr_CodeSetPlayerStateClientField = 0xA3ADB0;
        inline constexpr uintptr_t Scr_GetEntityNum = 0x790FC0;
        inline constexpr uintptr_t PlayerCmd_FinishPlayerDamage = 0x9A1E30;
        inline constexpr uintptr_t ClientCommand = 0x9D1AA0;
        inline constexpr uintptr_t GScr_AddTestClient = 0xA5D250;
        inline constexpr uintptr_t G_UpdatePlayerWeapons = 0x917190;
        inline constexpr uintptr_t RemoveRefToValue = 0x786650;
        inline constexpr uintptr_t GScr_GetBubbleGumPack = 0xA967C0;
        inline constexpr uintptr_t Scr_MakeArray = 0x791CF0;
        inline constexpr uintptr_t Scr_AddString = 0x791870;
        inline constexpr uintptr_t Scr_AddArray = 0x791E20;
        inline constexpr uintptr_t ScrVar_AllocVariable = 0x784F90;
        inline constexpr uintptr_t ScrVar_LinkChild = 0x786880;
        inline constexpr uintptr_t SL_GetStringOfSize = 0x783A50;
        inline constexpr uintptr_t ScrVar_GetEntityId = 0x7880D0;
        inline constexpr uintptr_t scrVarGlob = 0x3448880;
        inline constexpr uintptr_t g_entities = 0x66EAFE0;
        inline constexpr uintptr_t sv_cmd_args = 0xBBBC460;
        inline constexpr uintptr_t Drop_Weapon = 0x9EB940;
        inline constexpr uintptr_t scrConstDefaultTag = 0x6E00AE8;
        inline constexpr uintptr_t scrVmPub = 0x3453C90;
        inline constexpr uintptr_t scrStringTable = 0x33C3848;
        inline constexpr uintptr_t SV_GameSendServerCommand = 0xF550B0;
        inline constexpr uintptr_t BG_GetWeapon = 0x1199020;
        inline constexpr uintptr_t G_GivePlayerWeapon = 0xAFDEE0;
        inline constexpr uintptr_t G_InitializeAmmo = 0x9E93C0;
        inline constexpr uintptr_t BG_TakePlayerWeapon = 0x116F1C0;
        inline constexpr uintptr_t BG_GetAmmoPlayerMax = 0x1192070;
        inline constexpr uintptr_t BG_GetTotalAmmoReserve = 0x1192F90;
        inline constexpr uintptr_t Add_Ammo = 0x9E9460;
        inline constexpr uintptr_t bg_weaponCount = 0xE978834;
        inline constexpr uintptr_t bg_weaponVariantCount = 0xE978830;
        inline constexpr uintptr_t bg_weaponSide = 0xC0A21D4;
        inline constexpr uintptr_t BG_ClearWeaponDef = 0x1195FA0;
        inline constexpr uintptr_t bg_weaponVariants = 0xE978840;
        inline constexpr uintptr_t BG_GetClipSize = 0x11921F0;
        inline constexpr uintptr_t BG_GetClipSlot = 0x1191DD0;
        inline constexpr uintptr_t G_InitGame = 0xF493C0;
        inline constexpr uintptr_t G_ShutdownGame = 0x9F7DA0;
    }

    namespace client
    {
        inline constexpr uintptr_t clientUi = 0x35E7DE0;
        inline constexpr uintptr_t CG_PlayAnimNotetracks = 0x5B1160;
        inline constexpr uintptr_t CG_NotetrackWeaponCheck = 0x5E1930;
        inline constexpr uintptr_t CG_NotetrackWeaponSkip = 0x5E1973;
        inline constexpr uintptr_t connections = 0x35EBFD0;
        inline constexpr uintptr_t LobbyHost_AddLocalClients = 0xD74E30;
        inline constexpr uintptr_t CL_ParseGameSettings = 0xEEC730;
        inline constexpr uintptr_t SV_DropClient = 0xF40110;
        inline constexpr uintptr_t SV_ClientEnterWorld = 0xF45400;
        inline constexpr uintptr_t gameSettingsBuffer = 0xBC08050;
        inline constexpr uintptr_t clientActives = 0x35EBFC8;
        inline constexpr uintptr_t maxLocalClients = 0x35EBFC0;
        inline constexpr uintptr_t HudClientUpdate = 0x11CE5F0;
        inline constexpr uintptr_t WeaponSlotFind = 0x56E760;
        inline constexpr uintptr_t XCamFromPlayerState = 0x5E2310;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate = 0xF1DCC0;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate_deltaReturn = 0xEF685D;
        inline constexpr uintptr_t MSG_ReadDeltaPlayerstate_fullReturn = 0xEF68FD;
        inline constexpr uintptr_t playerStateFields = 0x15F2180;
        inline constexpr uintptr_t objectiveFields = 0x15ED150;
        inline constexpr uintptr_t CG_DrawFPS = 0x5EEF90;
        inline constexpr uintptr_t weaponTable = 0xE978840;
        inline constexpr uintptr_t localClients = 0xBBFFBB0;
        inline constexpr uintptr_t serverName = 0x35EBFE4;
        inline constexpr uintptr_t sessionModes = 0xBC20268;
        inline constexpr uintptr_t CL_LoadoutChanged = 0x7C3760;
        inline constexpr uintptr_t CL_LoadoutChanged_fileType = 0x7C37D5;
        inline constexpr uintptr_t CL_LoadoutChanged_modeCheck = 0x7C38BC;
        inline constexpr uintptr_t listenServer = 0xC0A160D;
        inline constexpr uintptr_t demoPending = 0xCA1911C;
        inline constexpr uintptr_t localConnect = 0x35E7D70;
        inline constexpr uintptr_t notifyQueue = 0xD477A38;
        inline constexpr uintptr_t parsedSnapshot = 0x3776EC0;
        inline constexpr uintptr_t baselineSnapshot = 0x35EFE80;
        inline constexpr uintptr_t dvarUiLevelSv = 0xBC202A0;
        inline constexpr uintptr_t lobbyHostActive = 0xA672130;
        inline constexpr uintptr_t lobbyHostType = 0xA672180;
        inline constexpr uintptr_t dvarLaunchMap = 0xCD01E80;
        inline constexpr uintptr_t dvarLaunchGametype = 0xCD01EF0;
        inline constexpr uintptr_t dvarSvRunning = 0xBC203C8;
        inline constexpr uintptr_t dvarLoadOnConnect = 0xBC20560;
        inline constexpr uintptr_t dvarLocalClients = 0x35E7DC0;
        inline constexpr uintptr_t dvarConnectText1 = 0xBC21588;
        inline constexpr uintptr_t dvarConnectText2 = 0xBC21590;
        inline constexpr uintptr_t dvarLoadingHold = 0xCD024C8;
        inline constexpr uintptr_t KillLocalServer = 0xEED8D0;
        inline constexpr uintptr_t CompactLocalClients = 0xEE7D30;
        inline constexpr uintptr_t SyncLocalClients = 0x120A8E0;
        inline constexpr uintptr_t Notify = 0xF79B10;
        inline constexpr uintptr_t NotifyFlush = 0xF793B0;
        inline constexpr uintptr_t ClientUiState = 0xF90350;
        inline constexpr uintptr_t DemoShutdown = 0xF60440;
        inline constexpr uintptr_t AllocLocalClients = 0x7D3D80;
        inline constexpr uintptr_t AllocClientBuffers = 0x7C8290;
        inline constexpr uintptr_t CL_Disconnect = 0x7D4E60;
        inline constexpr uintptr_t CL_AddReliableCommand = 0x7D30F0;
        inline constexpr uintptr_t StartMapLoad = 0x7C48C0;
        inline constexpr uintptr_t CL_Frame = 0x7C85A0;
        inline constexpr uintptr_t CL_WritePacket = 0x7B87E0;
        inline constexpr uintptr_t CG_ServerCommand = 0x6C5FE0;
        inline constexpr uintptr_t ServerCommandStore = 0xEF6057;
        inline constexpr uintptr_t ServerCommandRead = 0x6CE8D2;
        inline constexpr uintptr_t ServerCommandRead_next = 0x6CE8DA;
        inline constexpr uintptr_t ServerCommand_cycledOutBranch = 0x6CE841;
        inline constexpr uintptr_t CL_WritePacket_fullField68 = 0x7B992B;
        inline constexpr uintptr_t CL_WritePacket_quickField68 = 0x7BA89B;
        inline constexpr uintptr_t cgArray = 0x2CFBA40;
        inline constexpr uintptr_t currentMap = 0xCD01DE0;
        inline constexpr uintptr_t CG_CalcViewValues = 0x5E28D0;
        inline constexpr uintptr_t FrameLimit_SkipBranch = 0xF0BBF3;
        inline constexpr uintptr_t dvarMaxPackets = 0x35E7D80;
        inline constexpr uintptr_t Cinematic_StopPlayback = 0x7463D0;
        inline constexpr uintptr_t Cinematic_StartPlayback = 0x746640;
        inline constexpr uintptr_t frontendMovies = 0x15C2E80;
        inline constexpr uintptr_t Cinematic_FindFile = 0x745D50;
        inline constexpr uintptr_t Cinematic_decoderLevel = 0x129572C;
        inline constexpr uintptr_t CinematicMp4_Update = 0x761250;
        inline constexpr uintptr_t CinematicMp4_players = 0x30351D8;
        inline constexpr uintptr_t CinematicMp4_playerCount = 0x3035278;
        inline constexpr uintptr_t dvarThirdPerson = 0x2FDE7D0;
        inline constexpr uintptr_t cinematicPlayingA = 0x3026290;
        inline constexpr uintptr_t cinematicPlayingB = 0x3025E30;
        inline constexpr uintptr_t cinematicFlags = 0x3026060;
        inline constexpr uintptr_t CG_Init_scriptChecksumBranch = 0x649DC2;
        inline constexpr uintptr_t Frame_bgCacheBranch = 0x7C93E0;
        inline constexpr uintptr_t Gamestate_configstringBranch = 0x7DC8BD;
        inline constexpr uintptr_t CG_ProcessEntity_weaponModelError = 0x59E1D3;
        inline constexpr uintptr_t UI_SetActiveMenu = 0xF90350;
    }

    namespace maps
    {
        inline constexpr uintptr_t Scr_GetFunction = 0xAA79C0;
        inline constexpr uintptr_t Scr_GetMethod = 0xAA7BF0;
        inline constexpr uintptr_t CScr_GetFunction = 0x6C0E20;
        inline constexpr uintptr_t CScr_GetMethod = 0x6C12E0;
        inline constexpr uintptr_t Scr_Error = 0x78BE10;
        inline constexpr uintptr_t Scr_GetConstString = 0x78BD10;
        inline constexpr uintptr_t Scr_StackOverflow = 0x78CA10;
        inline constexpr uintptr_t scrVarPub = 0x3448A80;
        inline constexpr uintptr_t scrErrorBuffer = 0x35852B0;
        inline constexpr uintptr_t characterTables = 0x1F276F0;
        inline constexpr uintptr_t statsTables = 0xCD5F580;
        inline constexpr uintptr_t attachmentTableRow = 0x1195620;
        inline constexpr uintptr_t recentStringTables = 0xCD5F760;
        inline constexpr uintptr_t recentStructuredTables = 0xCD609E8;
        inline constexpr uintptr_t Dvar_SetFromString = 0xFBC3D0;
        inline constexpr uintptr_t Map_IsAvailable = 0xF10650;
        inline constexpr uintptr_t mapTable = 0xBC05270;
        inline constexpr uintptr_t mapTableCount = 0xBC054F4;
        inline constexpr uintptr_t GetGDTMapsTable = 0xE8CA90;
        inline constexpr uintptr_t GetGDTMapsTable_addTable = 0xE8CAF0;
        inline constexpr uintptr_t SV_SpawnServer = 0xF4BCE0;
        inline constexpr uintptr_t SV_KillServer = 0xF3FCB0;
        inline constexpr uintptr_t Com_LoadLevelFastFiles = 0xF0B560;
        inline constexpr uintptr_t Lua_IsMapValid = 0xDECEB0;
        inline constexpr uintptr_t languageTable = 0x15F7CA0;
        inline constexpr uintptr_t Lua_GetDLCBitForMap = 0xDC5480;
        inline constexpr uintptr_t mapContentGate = 0xD8FC8F;
        inline constexpr uintptr_t dlcPacks = 0xC0A6800;
        inline constexpr uintptr_t dlcPackCount = 0xC0A67F0;
        inline constexpr uintptr_t Scr_LinkScript = 0x76F770;
        inline constexpr uintptr_t Scr_ResolveImport = 0x76EB10;
        inline constexpr uintptr_t Scr_ImportErrorReturn = 0x76F740;
        inline constexpr uintptr_t Scr_LoadScript = 0x76D0D0;
        inline constexpr uintptr_t Scr_AllocVariable_full = 0x784FD4;
        inline constexpr uintptr_t Scr_AllocVariable_found = 0x785087;
        inline constexpr uintptr_t BG_RegisterClientField = 0x56A410;
        inline constexpr uintptr_t BG_ClientFieldRoom = 0x569493;
        inline constexpr uintptr_t Scr_RegisterClientField_return = 0xA39F08;
        inline constexpr uintptr_t CScr_RegisterClientField_return = 0x68642E;
        inline constexpr uintptr_t CScrCmd_PlayViewmodelFX = 0x5B8EF0;
        inline constexpr uintptr_t Scr_GetDvarString = 0x57CB50;
        inline constexpr uintptr_t CG_FindClientFX = 0x54ACC0;
        inline constexpr uintptr_t clientFxDefs = 0x1B0B4E0;
        inline constexpr uintptr_t FX_QueueGpuSpawn = 0x8B5A40;
        inline constexpr uintptr_t BG_MovementSound_lookup = 0x5B1EE9;
        inline constexpr uintptr_t BG_MovementSound_done = 0x5B1F0C;
        inline constexpr uintptr_t BG_MovementNotetrack_lookup = 0x5B2035;
        inline constexpr uintptr_t BG_MovementNotetrack_done = 0x5B2063;
        inline constexpr uintptr_t GScr_AreTexturesLoaded = 0xA56D90;
        inline constexpr uintptr_t Demo_Start = 0x10E3A10;
        inline constexpr uintptr_t BG_AddWeapon_slot = 0x119637D;
        inline constexpr uintptr_t BG_AddWeapon_none = 0x11963A9;
    }

    namespace memory
    {
        inline constexpr uintptr_t mainPoolSize = 0xB89A7B8;
        inline constexpr uintptr_t directMemoryMegabytes = 0xB8DE600;
        inline constexpr uintptr_t PMem_Init = 0xECB500;
        inline constexpr uintptr_t PMem_Init_renderTargetPool = 0xECDAC7;
        inline constexpr uintptr_t pmemStacks = 0xB8778F0;
        inline constexpr uintptr_t PMem_Alloc = 0xEB5B40;
        inline constexpr uintptr_t PMem_Free = 0xEB5600;
        inline constexpr uintptr_t pmemFreePages = 0x8BFEA30;
        inline constexpr uintptr_t pmemPageBudget = 0x8BFEA28;
        inline constexpr uintptr_t pmemPageTable = 0xB626250;
        inline constexpr uintptr_t pmemPageListHead = 0xB826250;
        inline constexpr uintptr_t pmemPageListFree = 0xB826258;
        inline constexpr uintptr_t pmemPageLock = 0xCF60BF0;
        inline constexpr uintptr_t pmemBudgetLock = 0xCF60A68;
        inline constexpr uintptr_t PMem_TakePages = 0xBE7D00;
        inline constexpr uintptr_t pmemMapFence = 0xB866760;
        inline constexpr uintptr_t PMem_WaitFence = 0xFB23A0;
        inline constexpr uintptr_t pmemMapBatch = 0xB8768E8;
        inline constexpr uintptr_t pmemMapBatchCount = 0xB8778E8;
        inline constexpr uintptr_t zoneReadChunks = 0x57E8420;
        inline constexpr uintptr_t zoneReadDone = 0x57E8440;
        inline constexpr uintptr_t zoneReadIndex = 0x57E8450;
        inline constexpr uintptr_t Com_Init_luiPoolSize = 0xEFF2CF;
        inline constexpr uintptr_t Com_Init_luiPoolAlloc = 0xEFF2E9;
        inline constexpr uintptr_t LUI_CoD_Init_poolSize = 0xDE2BE5;
    }

    namespace sound
    {
        inline constexpr uintptr_t snd_codecTable = 0xD4B4F28;
        inline constexpr uintptr_t snd_voices = 0xD66E400;
        inline constexpr uintptr_t snd_mp3DecodeState = 0xDB99400;
        inline constexpr uintptr_t SND_CreateVoice_formatCheck = 0x10A7A90;
        inline constexpr uintptr_t snd_banks = 0xD477E00;
        inline constexpr uintptr_t SND_Init_memorySize = 0xEFE655;
        inline constexpr uintptr_t SND_Init_memoryAlloc = 0xEFE665;
        inline constexpr uintptr_t SND_Init_memoryClear = 0xEFE670;
        inline constexpr uintptr_t SND_Init_memoryLimit = 0xEFE6AD;
        inline constexpr uintptr_t SND_AddBank = 0x109D390;
        inline constexpr uintptr_t SND_RemoveBank = 0x109D720;
        inline constexpr uintptr_t SND_UpdateBankLoads = 0x109A700;
        inline constexpr uintptr_t SND_LoadBankEntries = 0x109F8D0;
    }

    namespace physics
    {
        inline constexpr uintptr_t physicsWorld = 0x164B870;
        inline constexpr uintptr_t physicsArena = 0x164BD20;
        inline constexpr uintptr_t physicsArenaBlock = 0xD1A7EB0;
        inline constexpr uintptr_t Phys_StepWorld = 0x100FDF0;
        inline constexpr uintptr_t Phys_AddVehicleBody = 0xFF0CC0;
        inline constexpr uintptr_t Phys_AddBody = 0x100B950;
        inline constexpr uintptr_t Phys_AddObject = 0xFF89F0;
        inline constexpr uintptr_t sceFiosFHPreadStub = 0x121C5F0;
        inline constexpr uintptr_t sceKernelPreadStub = 0x121B550;
        inline constexpr uintptr_t sceKernelReadStub = 0x121BD70;
        inline constexpr uintptr_t importMapDirectMemory = 0x1600D88;
        inline constexpr uintptr_t importAllocateDirectMemory = 0x1600D90;
        inline constexpr uintptr_t importReleaseDirectMemory = 0x16014F8;
        inline constexpr uintptr_t importBatchMap = 0x1601500;
    }

    namespace stream
    {
        inline constexpr uintptr_t DB_OpenXPak = 0x10EAD90;
        inline constexpr uintptr_t KeyValue_Next = 0xF13A80;
        inline constexpr uintptr_t fileTable = 0xC8C1D30;
        inline constexpr uintptr_t importFiosFHPread = 0x16018F0;
        inline constexpr uintptr_t importFiosOpGetActualCount = 0x16018D0;
        inline constexpr uintptr_t sceFiosFHOpenSyncStub = 0x121C600;
        inline constexpr uintptr_t sceFiosFHCloseSyncStub = 0x121C620;
        inline constexpr uintptr_t Stream_ResolveXPakItems = 0x10EBBD0;
        inline constexpr uintptr_t Stream_CommitItem = 0xBEE100;
        inline constexpr uintptr_t Stream_DecodeJob_lz4Copy = 0xBEB3C0;
        inline constexpr uintptr_t Stream_DecodeJob_rawCopy = 0xBEB3D6;
        inline constexpr uintptr_t Stream_DecodeJob_inflateReturn = 0xBEB388;
        inline constexpr uintptr_t Zip_Inflate = 0xFB4040;
        inline constexpr uintptr_t xpakSlots = 0xE720490;
        inline constexpr uintptr_t xpakItemsDirty = 0xE7262A0;
        inline constexpr uintptr_t streamImages = 0x45863A0;
        inline constexpr uintptr_t streamMeshes = 0x41A8B90;
        inline constexpr uintptr_t streamWrapped = 0x90396C0;
        inline constexpr uintptr_t streamMemory = 0x705D9B8;
        inline constexpr uintptr_t clientConnectionState = 0x35E7DE8;
        inline constexpr uintptr_t CL_GetLoadProgress = 0x7FA2D0;
        inline constexpr uintptr_t Stream_GetLoadProgress = 0xBEF080;
        inline constexpr uintptr_t fastfileTotals = 0x57E8420;
        inline constexpr uintptr_t fastfileCount = 0x57E8430;
        inline constexpr uintptr_t fastfileLoaded = 0x57E8440;
        inline constexpr uintptr_t soundLoadProgress = 0xD4B147C;
    }

    namespace bgcache
    {
        inline constexpr uintptr_t BG_Cache_RegisterList = 0x549390;
        inline constexpr uintptr_t BG_Cache_RegisterListB = 0x549530;
        inline constexpr uintptr_t BG_Cache_RegisterListC = 0x5496D0;
        inline constexpr uintptr_t BG_Cache_RegisterListD = 0x549870;
        inline constexpr uintptr_t bgCache = 0x1667AE0;
        inline constexpr uintptr_t BG_Cache_Init = 0x5482E0;
        inline constexpr uintptr_t BG_Cache_Configstring = 0x549B60;
        inline constexpr uintptr_t Scr_PrecacheAnimationTree = 0x766170;
        inline constexpr uintptr_t Scr_PrecacheAnimationTree_end = 0x768DEB;
        inline constexpr uintptr_t BG_AnimParseAnimScript = 0x10F7A50;
        inline constexpr uintptr_t BG_AnimParseAnimScript_end = 0x10FC4BF;
        inline constexpr uintptr_t BG_AnimScriptBundles = 0x10FD440;
        inline constexpr uintptr_t BG_AnimScriptBundles_end = 0x10FE8B6;
        inline constexpr uintptr_t BG_Cache_RegisterWeapon = 0x53E750;
        inline constexpr uintptr_t BG_Cache_RegisterWeapon_find = 0x53E9A1;
    }

    namespace lobby
    {
        inline constexpr uintptr_t LobbyServerRefreshLocalServers = 0xDB92E0;
        inline constexpr uintptr_t LanQueryModeCheck = 0x7C62A9;
        inline constexpr uintptr_t LobbyMsg_HandlePacket = 0x7C4BC0;
        inline constexpr uintptr_t LobbyServerListJoinServer = 0xDB9AA0;
        inline constexpr uintptr_t lanServerCount = 0xB0FA038;
        inline constexpr uintptr_t lanServers = 0xB0FA040;
        inline constexpr uintptr_t lanServerPublishAt = 0xB11C040;
        inline constexpr uintptr_t lanServerMainMode = 0x1613194;
        inline constexpr uintptr_t clientSessions = 0xA605850;
        inline constexpr uintptr_t hostSessions = 0xA60C520;
        inline constexpr uintptr_t migrateWaitDvar = 0xA6DBD68;
        inline constexpr uintptr_t taskList = 0xCD68BF0;
        inline constexpr uintptr_t launchTaskDefinition = 0x15D70B0;
        inline constexpr uintptr_t LobbyUser_CanHost = 0xCC2640;
        inline constexpr uintptr_t LobbySession_CanMigrate = 0xD8F880;
        inline constexpr uintptr_t LobbyHost_MigrateTo = 0xD8FE80;
        inline constexpr uintptr_t LobbyClient_HandleMigrate = 0xD98F20;
    }

    namespace demonware
    {
        inline constexpr uintptr_t IsSignedInToDemonware = 0xE44130;
        inline constexpr uintptr_t OnlineReadiness = 0xCC0F50;
        inline constexpr uintptr_t DWNetStart_onlineFlag = 0x8791EF;
        inline constexpr uintptr_t DWNetStart_restartFlag = 0x8792A6;
        inline constexpr uintptr_t HostCreate_onlineLevel = 0xD850E6;
        inline constexpr uintptr_t SigninLocalClient_waitBranch = 0xCC2DD9;
        inline constexpr uintptr_t SigninLocalClient_errorBranch = 0xCC2EBC;
        inline constexpr uintptr_t Live_OnDWDisconnect = 0xCC0470;
        inline constexpr uintptr_t DWConnect_failPopupCall = 0xC91C05;
        inline constexpr uintptr_t LobbyHostAddLocal_onlineBranch = 0xDBF7B6;
        inline constexpr uintptr_t LocalClientsReady_onlineBranch = 0xD74F5C;
        inline constexpr uintptr_t LiveUpdate_errorBranchA = 0xCA1B10;
        inline constexpr uintptr_t LiveUpdate_errorBranchB = 0xCA209D;
    }

    namespace unlock
    {
        inline constexpr uintptr_t IsItemPurchased = 0x115A9C0;
        inline constexpr uintptr_t IsItemAttachmentLocked = 0x1158AF0;
        inline constexpr uintptr_t IsAttachmentSlotLocked = 0xE6DBF0;
        inline constexpr uintptr_t ItemOptionLocked = 0x115A070;
        inline constexpr uintptr_t EmblemBackgroundIsLocked = 0x1102120;
        inline constexpr uintptr_t IncentiveGranted = 0xCCD3E0;
        inline constexpr uintptr_t CharacterCustomizationItemLocked = 0x115C420;
        inline constexpr uintptr_t GetCustomClassCount = 0x1159A30;
        inline constexpr uintptr_t IsItemLocked = 0x11578A0;
        inline constexpr uintptr_t IsItemLockedNative = 0xE6D840;
        inline constexpr uintptr_t IsItemAttachmentLockedNative = 0xE60FD0;
        inline constexpr uintptr_t IsItemOptionLockedNative = 0xE6D060;
        inline constexpr uintptr_t GetItemOptionLockedNative = 0xE6CE50;
        inline constexpr uintptr_t IsEmblemBackgroundLockedNative = 0xE6AE90;
        inline constexpr uintptr_t IsCharacterCustomizationItemLockedNative = 0xE7AB30;
        inline constexpr uintptr_t IsItemPurchasedNative = 0xE6D6A0;
        inline constexpr uintptr_t GetCustomClassCountNative = 0xE6CB80;
        inline constexpr uintptr_t IsWeaponOptionLockedEntitlementNative = 0xE6D220;
        inline constexpr uintptr_t HasEntitlementNative = 0xDECB40;
        inline constexpr uintptr_t HasEntitlementByOwnershipNative = 0xDECC20;
        inline constexpr uintptr_t EntitlementExistsNative = 0xDECD00;
        inline constexpr uintptr_t WeaponOptionCounts = 0xE96FF50;
        inline constexpr uintptr_t WeaponOptionTable = 0xE96FF70;
        inline constexpr uintptr_t StatsReadyTable = 0x16120F0;
        inline constexpr uintptr_t StorageSlots = 0xCC1CD00;
        inline constexpr uintptr_t Dvar_GetBool = 0xFB7200;
        inline constexpr uintptr_t ItemStatsFor = 0xD376C0;
        inline constexpr uintptr_t ItemLockedByStats = 0x1157610;
        inline constexpr uintptr_t ItemUnlockedByPrestigeToken = 0x1157410;
        inline constexpr uintptr_t ItemTable = 0xE9308C0;
        inline constexpr uintptr_t GetGunCurrentRank = 0x1157BE0;
    }

    namespace playlists
    {
        inline constexpr uintptr_t Playlists_Parse = 0xF91CA0;
        inline constexpr uintptr_t Playlists_Parse_invalidLine = 0xF9A105;
        inline constexpr uintptr_t Com_ParseThread = 0xF3C400;
        inline constexpr uintptr_t parseThreads = 0xCF61100;
        inline constexpr uintptr_t Playlists_fetched = 0x1612708;
        inline constexpr uintptr_t Playlists_source = 0xCE5EE18;
        inline constexpr uintptr_t Playlists_SetRules_gametype = 0xF9E223;
        inline constexpr uintptr_t Playlists_SetRules_category = 0xF9E303;
        inline constexpr uintptr_t Playlists_SetRules_config = 0xF9E38C;
        inline constexpr uintptr_t playlistCategories = 0xCD0D870;
    }

    namespace storage
    {
        inline constexpr uintptr_t Storage_Pump = 0xF7DAA0;
        inline constexpr uintptr_t Storage_Complete = 0xF7CFB0;
        inline constexpr uintptr_t Storage_dwuserBackend = 0x1620A80;
        inline constexpr uintptr_t LiveStats_SetStatChangedNoCache = 0xD1C020;
    }

    namespace loot
    {
        inline constexpr uintptr_t Loot_Inventory = 0x9A24D70;
        inline constexpr uintptr_t Loot_Slots = 0x9BA2F60;
        inline constexpr uintptr_t Loot_Request = 0xCF8BB0;
        inline constexpr uintptr_t Loot_Consume = 0xCBF190;
        inline constexpr uintptr_t Inventory_SetItem = 0xCBF570;
        inline constexpr uintptr_t Inventory_SetCurrency = 0xCBF6F0;
        inline constexpr uintptr_t Inventory_CurrencyId = 0xCBF880;
        inline constexpr uintptr_t Inventory_ItemId = 0xCBF940;
        inline constexpr uintptr_t SpendZMVials = 0xDDCD70;
        inline constexpr uintptr_t BuyLootCrate = 0xDD9BF0;
        inline constexpr uintptr_t PurchaseSku = 0xCBED70;
        inline constexpr uintptr_t Json_Parse = 0xC89400;
        inline constexpr uintptr_t Json_Release = 0x50A330;
    }

    namespace assets
    {
        inline constexpr uintptr_t DB_GetLoadedFraction = 0x7FA2D0;
        inline constexpr uintptr_t databaseReadyFlag = 0xC97F1C8;
        inline constexpr uintptr_t StringTable_Get = 0xFAD8A0;
        inline constexpr uintptr_t DB_FindXAssetHeader = 0x8591B0;
        inline constexpr uintptr_t DB_FindXAssetHeader_waiting = 0x859205;
        inline constexpr uintptr_t DB_FindXAssetHeader_missing = 0x859784;
        inline constexpr uintptr_t DB_FindXAssetHeader_report = 0x8599D0;
        inline constexpr uintptr_t DB_EnumXAssets = 0xFAC0B0;
        inline constexpr uintptr_t DB_XAssetGetNameHandler = 0x15C38C0;
        inline constexpr uintptr_t DB_LoadXAssets = 0x85B5C0;
        inline constexpr uintptr_t DB_LinkXAssetEntry = 0x857A10;
        inline constexpr uintptr_t DB_AllocXAssetEntry = 0x8583B0;
        inline constexpr uintptr_t DB_FreeXAssetHeader = 0x858CB0;
        inline constexpr uintptr_t DB_CloneXAssetInternal = 0x8587B0;
        inline constexpr uintptr_t DB_GetAllXAssetOfType = 0xFABEF0;
        inline constexpr uintptr_t DB_GetPatchZones = 0x866090;
        inline constexpr uintptr_t g_assetPools = 0x37C83F0;
        inline constexpr uintptr_t g_assetEntryPool = 0x587E710;
        inline constexpr uintptr_t g_freeAssetEntryHead = 0x5D26718;
        inline constexpr uintptr_t DB_ValidateXFileHeader = 0x7FCC60;
        inline constexpr uintptr_t Com_LoadCommonFastFile_start = 0xEF0F13;
        inline constexpr uintptr_t Com_IsCommonFastFileLoaded = 0xEF13D0;
        inline constexpr uintptr_t DB_LoadXFile = 0x7FD560;
        inline constexpr uintptr_t DB_LoadXFile_xpaksStart = 0x7FF9EB;
        inline constexpr uintptr_t DB_LoadXFile_xpaksEnd = 0x7FFB21;
        inline constexpr uintptr_t DB_LoadXFile_soundsStart = 0x7FFD0E;
        inline constexpr uintptr_t DB_LinkXAssetEntry_redundant = 0x857C4D;
        inline constexpr uintptr_t DB_FastFilePriority = 0x858DC0;
        inline constexpr uintptr_t DB_ReadBlockJob = 0x7F9EA0;
        inline constexpr uintptr_t g_readRing = 0x57E79D8;
        inline constexpr uintptr_t DB_LinkXAssetEntry_end = 0x858234;
        inline constexpr uintptr_t DB_TryLoadXFileInternal = 0x865270;
        inline constexpr uintptr_t DB_UnloadXZone = 0x862760;
        inline constexpr uintptr_t g_zoneNames = 0x5D268F0;
        inline constexpr uintptr_t g_zoneCount = 0x5D45D68;
        inline constexpr uintptr_t g_zones = 0x5D45D70;
        inline constexpr uintptr_t db_hashTable = 0x57E9710;
        inline constexpr uintptr_t g_keepAssetsInUse = 0x35E7DF0;
        inline constexpr uintptr_t R_SyncRenderThread = 0xF3C270;
        inline constexpr uintptr_t DB_LoadXFileData = 0x7FBFD0;
        inline constexpr uintptr_t DB_LoadXFileString = 0x865E40;
        inline constexpr uintptr_t g_streamPosIndex = 0x5D4A170;
        inline constexpr uintptr_t g_streamPos = 0x5D5A188;
        inline constexpr uintptr_t DB_LoadXFile_headerSignatureFail = 0x7FF2B1;
        inline constexpr uintptr_t DB_LoadXFile_patchSignatureFail = 0x7FF65C;
        inline constexpr uintptr_t FS_FileOpen = 0xF29960;
        inline constexpr uintptr_t zoneFolder = 0xCD5CB60;
        inline constexpr uintptr_t g_assetNames = 0x15C3560;
        inline constexpr uintptr_t archiveChecksum = 0x12ACE80;
        inline constexpr uintptr_t inflateInit2_ = 0x3C00;
        inline constexpr uintptr_t inflate = 0x3E90;
        inline constexpr uintptr_t inflateEnd = 0x5B70;
        inline constexpr uintptr_t soundBankFailedErrorCall = 0x109F8AD;
    }

    namespace process
    {
        inline constexpr uintptr_t threadId = 0xC97EC70;
        inline constexpr uintptr_t Sys_Error = 0xECB290;
        inline constexpr uintptr_t sysErrorText = 0xB8DA160;
        inline constexpr uintptr_t ffotdVersion = 0x9FC7C28;
        inline constexpr uintptr_t ui_currMenuNameList = 0xCD01EA0;
        inline constexpr uintptr_t backendThread = 0xC97ED08;
        inline constexpr uintptr_t streamThread = 0xC97ED38;
    }

    namespace lua
    {
        inline constexpr uintptr_t LUI_Render = 0xDDE450;
        inline constexpr uintptr_t LUI_AddMenu = 0x11CDD10;
        inline constexpr uintptr_t LUI_LoadModule = 0xDB5320;
        inline constexpr uintptr_t Parser_LocalVarLimitBranch = 0xC2A896;
        inline constexpr uintptr_t Code_RegisterLimitImmediates[] = {
            0xC2A50F, 0xC2AD4D, 0xC2B3D2, 0xC2B576, 0xC2B80D, 0xC2B859, 0xC2B8E8, 0xC2D70D,
            0xC2D7CB, 0xC2DA35, 0xC2E79D, 0xC30AE6, 0xC3142E, 0xC31FB9, 0xC32939,
        };
        inline constexpr uintptr_t luiNotifyNames = 0x1E2F818;
        inline constexpr uintptr_t menuNames = 0x1B19210;
        inline constexpr uintptr_t luaState = 0xE9831D0;
        inline constexpr uintptr_t luaUiReady = 0xF7969C8;
        inline constexpr uintptr_t luaLockWords = 0xCF60A50;
        inline constexpr uintptr_t Hks_Load = 0xC41D70;
        inline constexpr uintptr_t Hks_BufferReader = 0xC41D50;
        inline constexpr uintptr_t Lua_Pcall = 0xC27C40;
        inline constexpr uintptr_t Lua_GrowStack = 0xC1BC40;
        inline constexpr uintptr_t Lua_UiError = 0xDB4050;
        inline constexpr uintptr_t lua_tolstring = 0xC1A9B0;
        inline constexpr uintptr_t LUI_EventBegin = 0x11CC0A0;
        inline constexpr uintptr_t LUI_EventEnd = 0x11CE220;
        inline constexpr uintptr_t LUI_FindRoot = 0x11C7060;
        inline constexpr uintptr_t LUI_FieldString = 0xDA7820;
        inline constexpr uintptr_t LUI_FieldFloat = 0xDA7710;
        inline constexpr uintptr_t LUI_FieldInt = 0xDA73E0;
        inline constexpr uintptr_t LUI_FieldBool = 0xDA6FD0;
        inline constexpr uintptr_t luiRootSplit = 0x16132C0;
        inline constexpr uintptr_t luiRootShared = 0xB23349C;
        inline constexpr uintptr_t luiRootPerPlayer = 0xB2334C0;

        inline constexpr uintptr_t IsAnyEmblemIconNew = 0xE13480;
        inline constexpr uintptr_t IsAnyEmblemBackgroundNew = 0xE13570;
        inline constexpr uintptr_t IsEmblemBackgroundNew = 0xE136C0;
        inline constexpr uintptr_t IsEmblemIconNew = 0xE13AF0;
        inline constexpr uintptr_t SetEmblemIconAsOld = 0xE137E0;
        inline constexpr uintptr_t SetEmblemBackgroundAsOld = 0xE138E0;
        inline constexpr uintptr_t SetEmblemIconOld = 0xE13C00;
    }

    namespace images
    {
        inline constexpr uintptr_t RegisterImage = 0x11C9610;
        inline constexpr uintptr_t Rank_GetRankIconName = 0x7DF850;
        inline constexpr uintptr_t setImage = 0x11BE470;
        inline constexpr uintptr_t Image_CreateDynamic = 0xB61430;
        inline constexpr uintptr_t uiElements = 0xE9831E8;
        inline constexpr uintptr_t uiElementGenerations = 0xF14B4E8;
        inline constexpr uintptr_t streamedImageDraw = 0x11DECE0;
        inline constexpr uintptr_t gpuHeap = 0x705D9C0;
        inline constexpr uintptr_t gpuHeapTable = 0x705D9B8;
        inline constexpr uintptr_t imageFrame = 0x73C9F30;
    }

    namespace drawing
    {
        inline constexpr uintptr_t SCR_FlushDrawQueue = 0xF76D40;
        inline constexpr uintptr_t rgp_sortedMaterials = 0x73A2280;
        inline constexpr uintptr_t R_StreamModelDistances_limit = 0xBF80A7;
        inline constexpr uintptr_t R_StreamMaterialDistances_image = 0xBF81BF;
        inline constexpr uintptr_t R_StreamResetMeshes_start = 0x10EBCE6;
        inline constexpr uintptr_t R_StreamResetMeshes_loop = 0x10EBCF0;
        inline constexpr uintptr_t R_StreamResetMeshes_first = 0x41A8BE0;
        inline constexpr uintptr_t R_StreamClosePackMeshes_start = 0x863151;
        inline constexpr uintptr_t renderCmdBufferInfo = 0x8320AB0;
        inline constexpr uintptr_t uiVisibilityBits = 0xCD01A40;
        inline constexpr uintptr_t SplitScreen_NarrowBranch = 0x6FD739;
        inline constexpr uintptr_t splitScreenLayouts = 0x16094F0;
        inline constexpr uintptr_t UI_DrawText = 0xF8D6D0;
        inline constexpr uintptr_t UI_DrawHandlePic = 0xF8ACC0;
        inline constexpr uintptr_t scrPlaceFull = 0x3792D20;
        inline constexpr uintptr_t whiteMaterial = 0xCCED840;
        inline constexpr uintptr_t devTtf = 0xCCED878;
        inline constexpr uintptr_t Font_dev16 = 0x160EDD8;
        inline constexpr uintptr_t Font_default20 = 0x160EE48;
        inline constexpr uintptr_t Font_default48 = 0x160ED68;
        inline constexpr uintptr_t textWidth = 0xB7CC90;
        inline constexpr uintptr_t textLayout_toStringCall = 0x11CB8CA;
        inline constexpr uintptr_t textDrawA_toStringCall = 0x11DE63D;
        inline constexpr uintptr_t textDrawB_toStringCall = 0x11DF35D;
        inline constexpr uintptr_t gfxSamplerStates = 0x747C850;
        inline constexpr uintptr_t R_SetCodeImageTexture = 0xBD3FD0;
        inline constexpr uintptr_t R_SetTexture = 0xBDE8C0;
        inline constexpr uintptr_t rgBlackImage = 0x73C8A90;
        inline constexpr uintptr_t rgClearImage = 0x73C8AC0;
        inline constexpr uintptr_t samplerAnisotropy = 0x1342B90;
        inline constexpr uintptr_t aaTechniqueManaged = 0x717F3F0;
        inline constexpr uintptr_t aaTechnique = 0x717F3E8;
        inline constexpr uintptr_t R_GetSceneResolutionSlot = 0xBAEA80;
        inline constexpr uintptr_t CG_SceneResolutionReturn = 0x6F4D23;
        inline constexpr uintptr_t R_Init_displaySize = 0xB86573;
        inline constexpr uintptr_t outputHeight = 0x73A200E;
        inline constexpr uintptr_t r_uhdMode = 0x717F3F8;
        inline constexpr uintptr_t R_CreateRenderTarget = 0xBAEE60;
        inline constexpr uintptr_t CG_SpotShadowsReturn = 0x64EA3C;
        inline constexpr uintptr_t CG_OmniShadowsReturn = 0x64EA9D;
        inline constexpr uintptr_t freeMemoryPages = 0x8BFEA30;
        inline constexpr uintptr_t lightingGpuPoolUsed = 0xB87E4E0;
        inline constexpr uintptr_t lightingGpuPool = 0xB87F410;
    }
}
