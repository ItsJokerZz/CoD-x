#pragma once

inline constexpr float IW_SCREEN_WIDTH = 1920.0f;
inline constexpr float IW_SCREEN_HEIGHT = 1080.0f;

struct iw_kbm_t
{
    size_t catchers_stride;
    size_t client_active_stride;
    size_t ca_flags;
    size_t ca_sensitivity_scale;
    size_t ca_pitch_cap;
    size_t ca_yaw_cap;
    size_t ca_pitch;
    size_t ca_yaw;
    size_t ca_stance_held;
    size_t ca_stance;
    size_t ca_stance_previous;
    float  cursor_tip_y;
    bool   gamepad_boolean;

    void (*key_event)(int key, bool down);
    void (*cursor_send)(float x, float y);
    bool (*cursor_move)(float* x, float* y, int dx, int dy);
    bool (*cursor_screen)(float x, float y, float* screen_x, float* screen_y);
};

struct iw_engine_t
{
    game        id;
    const char* tag;
    const char* name;
    const char* game_name;

    uintptr_t Cbuf_AddText;
    uintptr_t cmd_textArray;
    uintptr_t cmd_functions;
    uintptr_t Dvar_FindVar;
    uintptr_t dvarHashTable;
    uintptr_t Dvar_SetStringByName;
    uintptr_t Dvar_SetBoolFromSource;
    uintptr_t Dvar_SetVariant;
    uintptr_t Dvar_Reset;
    uintptr_t Dvar_RegisterBool;
    uintptr_t Dvar_RegisterString;
    uintptr_t keyNames;
    uintptr_t playerKeys;
    uintptr_t bindCommands;
    uintptr_t DB_FindXAssetHeader;
    uintptr_t DB_IsXAssetDefault;

    uintptr_t CL_ExecBinding;
    uintptr_t CL_CharEvent;
    uintptr_t CL_ControllerIndexFromClientNum;
    uintptr_t CL_LocalClientNumFromControllerIndex;
    uintptr_t clientUIActives;
    uintptr_t clientActive;
    uintptr_t luiClients;
    uintptr_t kButtons;
    uintptr_t frameTime;
    uintptr_t frameMsec;
    uintptr_t luaVM;
    uintptr_t LUI_BeginEvent;
    uintptr_t LUI_SetTableInt;
    uintptr_t LUI_SetTableBool;
    uintptr_t LUI_EndEvent;
    uintptr_t LUI_OpenMenu;
    uintptr_t Key_KeynumToString;
    uintptr_t Key_GetCommandAssignmentInternal;
    uintptr_t Com_SetLocalizedErrorMessage;
    uintptr_t IsGamepadEnabled_slot;
    uintptr_t Sys_ShowKeyboard;
    uintptr_t scePadSetVibration;

    uintptr_t R_EndFrame;
    uintptr_t R_AddCmdDrawText;
    uintptr_t R_AddCmdDrawStretchPic;
    uintptr_t R_RegisterFont;
    uintptr_t R_TextWidth;
    uintptr_t Material_RegisterHandle;
    uintptr_t R_SetTeamColors;
    uintptr_t colorTable;
    uintptr_t teamColors;

    uintptr_t sv_running;
    uintptr_t svs_clientCount;
    uintptr_t svs_clients;
    uintptr_t sv_cmd_args;
    uintptr_t SV_KickClientNum;
    uintptr_t SV_GameSendServerCommand;
    uintptr_t ClientCommand;
    uintptr_t BotSettings_GetTeamLimit;
    uintptr_t BotSettings_SetTeamLimit;
    uintptr_t BotSettings_SetConnectType;

    uintptr_t scrVarPub;
    uintptr_t Scr_LoadScript;
    uintptr_t Scr_GetFunctionHandle;
    uintptr_t Scr_ExecThread;
    uintptr_t Scr_FreeThread;
    uintptr_t Scr_LoadLevel;
    uintptr_t GScr_LoadGameTypeScript;
    uintptr_t G_LoadStructs;
    uintptr_t PMem_AllocFromSource_NoDebug;

    int         dvar_hash_buckets;
    uint32_t    asset_localize;
    uint32_t    asset_scriptfile;
    uint32_t    token_main;
    uint32_t    token_init;
    uint32_t    scr_checksum_at;
    size_t      client_stride;
    size_t      client_name;
    size_t      client_bot;
    const char* chat_font;
    const char* sl_prefix;
    const char* example_map;
    const char* example_rotation;
    const char* const* uncheated_dvars;
    int         uncheated_count;
    bool        map_from_lobby;
    bool        bots_clamp_connected;

    bool (*user_ready)();
    bool (*user_file)(const char* leaf, char* out, size_t size);
    bool (*config_ready)();
    bool (*config_path)(char* out, size_t size);
    void (*config_before)();
    void (*config_after)();
    bool (*hosting_match)();
    bool (*in_match)();
    void (*map_restart)(bool load_scripts);
    void (*start_party_map)(const char* map, bool hosting);
    bool (*scripts_blocked)();
    void (*hud_draw)();
    bool (*browser_file)(const char* leaf, char* out, size_t size);
    bool (*browser_map_info)(const char* map, const char** longname, const char** image);
    void (*browser_connect)(const char* address, const char* password);

    iw_kbm_t kbm;
};

inline const iw_engine_t* g_iw = nullptr;
