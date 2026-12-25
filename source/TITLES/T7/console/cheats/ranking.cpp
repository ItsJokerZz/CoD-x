#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
static void* GScr_GameModeIsUsingXP_s = nullptr;
static void* GScr_GameModeIsUsingStats_s = nullptr;
static void* PlayerCmd_AddRankXP_s = nullptr;
static void* PlayerCmd_AddRankXPValue_s = nullptr;
static void* PlayerCmd_AddWeaponStat_s = nullptr;

static bool unranked_host()
{
    return server_running() && cheated_match();
}

static uint64_t push_unranked(void* original, HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)original)(HOOK_FORWARD);

    if (unranked_host())
    {
        const uintptr_t top = *(const uintptr_t*)(game_offset(t7_addr::server::scrVmPub) + VM_TOP);

        if (top && readable(top, sizeof(int32_t)))
            *(int32_t*)top = 0;
    }

    return result;
}

static uint64_t GScr_GameModeIsUsingXP_d(HOOK_ARGS)
{
    return push_unranked(GScr_GameModeIsUsingXP_s, HOOK_FORWARD);
}

static uint64_t GScr_GameModeIsUsingStats_d(HOOK_ARGS)
{
    return push_unranked(GScr_GameModeIsUsingStats_s, HOOK_FORWARD);
}

static uint64_t PlayerCmd_AddRankXP_d(HOOK_ARGS)
{
    return unranked_host() ? 0 : ((hook_passthrough_t)PlayerCmd_AddRankXP_s)(HOOK_FORWARD);
}

static uint64_t PlayerCmd_AddRankXPValue_d(HOOK_ARGS)
{
    return unranked_host() ? 0 : ((hook_passthrough_t)PlayerCmd_AddRankXPValue_s)(HOOK_FORWARD);
}

static uint64_t PlayerCmd_AddWeaponStat_d(HOOK_ARGS)
{
    return unranked_host() ? 0 : ((hook_passthrough_t)PlayerCmd_AddWeaponStat_s)(HOOK_FORWARD);
}

bool ranking_install()
{
    return HOOK(GScr_GameModeIsUsingXP, game_offset(t7_addr::server::GScr_GameModeIsUsingXP)) &&
        HOOK(GScr_GameModeIsUsingStats, game_offset(t7_addr::server::GScr_GameModeIsUsingStats)) &&
        HOOK(PlayerCmd_AddRankXP, game_offset(t7_addr::server::PlayerCmd_AddRankXP)) &&
        HOOK(PlayerCmd_AddRankXPValue, game_offset(t7_addr::server::PlayerCmd_AddRankXPValue)) &&
        HOOK(PlayerCmd_AddWeaponStat, game_offset(t7_addr::server::PlayerCmd_AddWeaponStat));
}
}
