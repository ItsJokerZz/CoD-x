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
    void (*cursor_draw)(float x, float y);

    int  bind_commands;
    int  bind_last_held;
    int  bind_togglescores;
    int  (*controller_index)();
    int  (*client_of_controller)(int controller);
    bool (*lui_event)(const char* name, int controller, bool immediate, bool dispatch_children);
    bool (*key_name)(int key, char* out, size_t size);
    void (*open_menu)(int client, const char* menu);
};

struct iw_picture_t
{
    const char*    name;
    const uint8_t* png;
    const uint8_t* png_end;
    int            width;
    int            height;
};

struct iw_material_t
{
    uintptr_t materialPoolFree;
    uintptr_t imagePoolFree;
    uintptr_t materialStreamInfo;
    uintptr_t Image_StreamReset;
    uint32_t  asset;
    size_t    size;
    size_t    texture_count;
    size_t    textures;
};

struct iw_cheats_t
{
    uintptr_t SV_RunFrame;
    uintptr_t scrVmPub_top;
    uintptr_t Scr_AddString;
    uintptr_t RemoveRefToValue;
    uintptr_t SL_ConvertToString;
    uintptr_t scrMemTreeBuffer;
    uintptr_t g_entities;
    uintptr_t BG_GetWeaponName;
    uintptr_t BG_GetWeaponField;
    uintptr_t bg_weaponCompleteDefs;
    uintptr_t PlayerCmd_giveWeapon;
    uintptr_t PlayerCmd_takeWeapon;
    uintptr_t PlayerCmd_takeAllWeapons;
    uintptr_t PlayerCmd_getCurrentWeapon;
    uintptr_t PlayerCmd_hasWeapon;
    uintptr_t PlayerCmd_switchToWeapon;
    uintptr_t PlayerCmd_setWeaponAmmoClip;
    uintptr_t PlayerCmd_setWeaponAmmoStock;
    uintptr_t PlayerCmd_getWeaponAmmoStock;
    uintptr_t PlayerCmd_dropItem;
    uintptr_t PlayerCmd_Suicide;
    uintptr_t PM_WeaponUseAmmo_subtract;
    size_t    string_size;
    size_t    string_text;
    size_t    entity_size;
    size_t    entity_client;
    size_t    entity_flags;
    size_t    entity_health;
    size_t    client_flags;
    size_t    client_weapons;
    size_t    weapon_inventory;
    uint32_t  weapon_mask;
    bool      weapon_name_alt;
};

struct iw_assets_t
{
    uintptr_t DB_EnumXAssets;
    uintptr_t DB_GetAllXAssetOfType;
    uintptr_t DB_GetXAssetName;
    uintptr_t DB_XAssetGetNameHandler;
    int       types;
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
    uintptr_t Com_Error;
    uintptr_t Sys_Error;
    uintptr_t DB_OpenZoneFile;
    uintptr_t DB_LoadXFile_zoneName;
    uintptr_t DB_LoadXFile;
    uintptr_t DB_UnloadXZone;
    uintptr_t DB_CreateDefaultEntry;
    uintptr_t g_assetTypeNames;
    uintptr_t Cmd_Exec_f;
    uintptr_t Dvar_FindVar;
    uintptr_t dvarHashTable;
    uintptr_t Dvar_SetStringByName;
    uintptr_t Dvar_SetString;
    uintptr_t Dvar_SetBoolFromSource;
    uintptr_t Dvar_SetVariant;
    uintptr_t Dvar_Reset;
    uintptr_t Dvar_RegisterBool;
    uintptr_t Dvar_RegisterString;
    uintptr_t keyNames;
    uintptr_t playerKeys;
    bool      player_keys_array;
    bool      binds_keep_defaults;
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
    uintptr_t luiRoots;
    uintptr_t luiFullscreenOnly;
    uintptr_t UIRootFull;
    uintptr_t LUI_GetRootData;
    uintptr_t cmd_args;
    uintptr_t CG_DeployServerCommand;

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

    uintptr_t controllerClients;
    uintptr_t gamepadTable;
    uintptr_t liveUsers;

    size_t      gamepad_stride;
    size_t      gamepad_user;
    size_t      live_stride;
    size_t      live_xuid_text;
    bool        live_xuid_fill;
    size_t      zone_name;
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
    int         chat_font_size;
    int         chat_text_style;
    const char* sl_prefix;
    const char* default_name;
    const char* example_rotation;
    const char* const* uncheated_dvars;
    int         uncheated_count;
    bool        map_from_lobby;
    bool        bots_clamp_connected;

    uint32_t (*user_id)();
    bool (*user_local)();
    bool (*user_folder)(char* out, size_t size);
    const char* (*online_name)(int controller);
    void (*name_changed)();
    char* (*clan_tag)(int user);
    void (*clan_tag_apply)(int user, const char* tag);
    bool (*profile_ready)();
    bool (*unlock_ready)();
    void (*unlock)(const char* name, const char* value);
    void (*unlockall)(const char* value);
    void (*unlock_stats)();
    void (*stats_save)();
    bool (*stats_fresh_start)();
    void (*lui_restart)();
    void (*lui_open)(const char* menu);
    void (*graphics_prepare)();
    void (*graphics_load)();
    bool        join_while_connected;
    int32_t (*connection_state)();
    bool (*join_refused)(bool other_client, const char* mod);
    bool (*hosting_match)();
    bool (*in_match)();
    void (*map_restart)(bool load_scripts);
    void (*start_party_map)(const char* map, bool hosting);
    bool (*scripts_blocked)();
    int32_t (*load_script)(const char* name);
    uint16_t (*exec_thread)(int32_t handle, uint32_t params);
    void (*set_dvar_string)(const char* name, const char* value);
    uintptr_t (*register_bool)(const char* name, bool value, uint32_t flags);
    uintptr_t (*register_string)(const char* name, const char* value, uint32_t flags);
    void (*send_server_command)(int client, int type, const char* text);
    int (*bot_limit_get)(int team);
    void (*bot_limit_set)(int team, int limit);
    void (*bot_connect_set)(uint32_t type);
    void (*hud_draw)();
    bool (*browser_map_info)(const char* map, const char** longname, const char** image);
    bool        browser_connects;

    iw_kbm_t kbm;
    iw_material_t material;
    iw_cheats_t cheats;
    iw_assets_t assets;

    const iw_picture_t* pictures;
    int         picture_count;

    const char* console_font;
    int         console_font_arg;
    float       console_title[4];
    float       console_slider[4];
    void (*draw_text)(const char* text, int max_chars, void* font, const float* color, int style, int cursor, float x, float y, float x_scale, float y_scale, float rotation, char cursor_char);
    void* (*register_material)(const char* name);
    void (*draw_pic)(const float* color, void* material, float x, float y, float w, float h, float s0, float t0, float s1, float t1);
    bool        end_frame_inline;
    bool        dvar_hashed;
    const char* (*dvar_name)(uintptr_t dvar);
    bool (*dvar_text)(uintptr_t dvar, size_t slot, char* out, size_t size);
};

inline const iw_engine_t* g_iw = nullptr;

inline constexpr size_t IW_ARGS_COUNT = 17;
inline constexpr size_t IW_ARGS_VALUES = 13;

inline const char* iw_command_arg(uintptr_t args, int index)
{
    const int nesting = *(const int32_t*)args;

    if (*(const int32_t*)(args + sizeof(int32_t) * (nesting + IW_ARGS_COUNT)) <= index)
        return nullptr;

    const char* const* const values = *(const char* const* const*)(args + sizeof(uintptr_t) * (nesting + IW_ARGS_VALUES));

    return values ? values[index] : nullptr;
}

inline uintptr_t iw_player_keys(uintptr_t base)
{
    return g_iw->player_keys_array ? base + g_iw->playerKeys : *(const uintptr_t*)(base + g_iw->playerKeys);
}

using iw_cbuf_add_text_t = void (*)(int client, const char* text);

inline void iw_cbuf_add_for(int client, const char* text)
{
    ((iw_cbuf_add_text_t)((uintptr_t)get_base_address() + g_iw->Cbuf_AddText))(client, text);
}

inline void iw_cbuf_add(const char* text)
{
    iw_cbuf_add_for(0, text);
}

using iw_register_bool_t = uintptr_t (*)(const char* name, uint8_t value, uint32_t flags);

inline uintptr_t iw_register_bool(const char* name, bool value, uint32_t flags)
{
    if (g_iw->register_bool)
        return g_iw->register_bool(name, value, flags);

    return ((iw_register_bool_t)((uintptr_t)get_base_address() + g_iw->Dvar_RegisterBool))(name, value ? 1 : 0, flags);
}

using iw_set_dvar_t = void (*)(const char* name, const char* value);

inline void iw_set_dvar(const char* name, const char* value)
{
    if (g_iw->set_dvar_string)
        g_iw->set_dvar_string(name, value);
    else
        ((iw_set_dvar_t)((uintptr_t)get_base_address() + g_iw->Dvar_SetStringByName))(name, value);
}
