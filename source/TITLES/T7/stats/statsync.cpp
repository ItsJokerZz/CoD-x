#include "TITLES/T7/includes.hpp"

static constexpr int CONTROLLERS = 4;
static constexpr size_t USER_STATE = 48;
static constexpr size_t USER_FLAG = 41;
static constexpr uint64_t USER_ONLINE_STATE = 0x600000002ull;
static constexpr uint32_t ONLINE_GATE_MASK = 0x3C0;
static constexpr uint32_t ONLINE_GATE = 0x80;
static constexpr char PATCHED_DVAR[] = "codx_patched";
static constexpr char UPLOAD_DVAR[] = "codx_loadout_upload";

static constexpr uint32_t SESSION_MODE_BITS = 0xF;
static constexpr uint32_t SESSION_MODE_ZM = 0;
static constexpr uint32_t SESSION_MODE_MP = 1;
static constexpr uint8_t LOADOUT_FILE_CP = 0xA;
static constexpr uint8_t LOADOUT_FILE_MP = 0xE;
static constexpr uint8_t LOADOUT_FILE_ZM = 0x13;
static constexpr uint8_t LOADOUT_MODE_CP = 2;
static constexpr uint8_t LOADOUT_MODE_MP = 1;
static constexpr uint8_t LOADOUT_MODE_ZM = 0;

static void* LiveStats_SetStatChangedNoCache_s = nullptr;
static void* CL_LoadoutChanged_s = nullptr;

static uintptr_t g_base = 0;
static uint32_t g_patched = 0;

static uint64_t LiveStats_SetStatChangedNoCache_d(HOOK_ARGS)
{
    const uint32_t controller = (uint32_t)a2;
    uintptr_t user = 0;
    uint64_t saved = 0;
    bool forced = false;

    if (controller < CONTROLLERS && (*(const uint32_t*)(g_base + t7_addr::client::sessionModes) & ONLINE_GATE_MASK) == ONLINE_GATE)
    {
        const uintptr_t* const users = (const uintptr_t*)(g_base + t7_addr::account::platformUsers);
        uint32_t effective = controller;

        if (users[controller] && readable(users[controller] + USER_FLAG, 1) && *(const uint8_t*)(users[controller] + USER_FLAG))
            effective = 0;

        user = users[effective];

        if (user && writable(user + USER_STATE, sizeof(uint64_t)))
        {
            saved = *(const uint64_t*)(user + USER_STATE);

            if (saved != USER_ONLINE_STATE)
            {
                *(uint64_t*)(user + USER_STATE) = USER_ONLINE_STATE;
                forced = true;
            }
        }
    }

    const uint64_t result = ((hook_passthrough_t)LiveStats_SetStatChangedNoCache_s)(HOOK_FORWARD);

    if (forced)
        *(uint64_t*)(user + USER_STATE) = saved;

    char count[16];

    snprintf(count, sizeof(count), "%u", ++g_patched);
    t7_lua_dvar(PATCHED_DVAR, count);

    return result;
}

static uint64_t CL_LoadoutChanged_d(HOOK_ARGS)
{
    const uint32_t mode = *(const uint32_t*)(g_base + t7_addr::client::sessionModes) & SESSION_MODE_BITS;

    if (mode != SESSION_MODE_MP && mode != SESSION_MODE_ZM)
        return ((hook_passthrough_t)CL_LoadoutChanged_s)(HOOK_FORWARD);

    const bool zombies = mode == SESSION_MODE_ZM;

    if (patch_value<uint8_t>(g_base + t7_addr::client::CL_LoadoutChanged_fileType, zombies ? LOADOUT_FILE_ZM : LOADOUT_FILE_MP))
        patch_value<uint8_t>(g_base + t7_addr::client::CL_LoadoutChanged_modeCheck, zombies ? LOADOUT_MODE_ZM : LOADOUT_MODE_MP);

    const uint64_t result = ((hook_passthrough_t)CL_LoadoutChanged_s)(HOOK_FORWARD);

    patch_value<uint8_t>(g_base + t7_addr::client::CL_LoadoutChanged_fileType, LOADOUT_FILE_CP);
    patch_value<uint8_t>(g_base + t7_addr::client::CL_LoadoutChanged_modeCheck, LOADOUT_MODE_CP);

    return result;
}

void t7_statsync_frame()
{
    if (!g_base)
        return;

    const uintptr_t dvar = t7_dvar_find(UPLOAD_DVAR);
    const char* const text = dvar ? t7_dvar_string(dvar) : nullptr;

    if (!text || !text[0])
        return;

    const int client = atoi(text);

    t7_dvar_set(UPLOAD_DVAR, "");

    if (client < 0 || client >= LOCAL_PLAYERS)
        return;

    ((void (*)(int, int))(g_base + t7_addr::client::CL_LoadoutChanged))(client, 0);
    log_info("statsync", "The edited class of player %d was sent to the server.", client + 1);
}

void t7_statsync_reset()
{
    g_patched = 0;
    t7_lua_dvar(PATCHED_DVAR, "0");
}

bool t7_statsync_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(LiveStats_SetStatChangedNoCache, g_base + t7_addr::storage::LiveStats_SetStatChangedNoCache);
    const bool loadouts = HOOK(CL_LoadoutChanged, g_base + t7_addr::client::CL_LoadoutChanged);

    if (!loadouts)
        log_warning("statsync", "Class edits in a match only apply next match, a hook failed.");

    if (!hooked)
        log_warning("statsync", "Stats from servers are not kept, a hook failed.");

    return hooked;
}
