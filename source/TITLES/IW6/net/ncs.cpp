#include "TITLES/IW6/includes.hpp"

struct ncs_asset_t
{
    const char*        name;
    uint32_t           type;
    uint32_t           order;
    uint32_t           count;
    const char* const* strings;
};

using all_of_type_t = uint32_t (*)(int64_t type, uintptr_t* out);

static constexpr int64_t NCS_ASSET_TYPE = 51;
static constexpr uint32_t NCS_LIST_MAX = 128;

static const char* const PC_NCS_0[] = {
    "mp_fullbody_wolf_b",
    "mp_fullbody_wolf_b_fur",
    "mp_fullbody_wolf_c",
    "mp_fullbody_wolf_c_fur",
};

static const char* const PC_NCS_1[] = {
    "mp_fullbody_dog_a_fur",
};

static const char* const PC_NCS_2[] = {
    "vfx/apex/nv_dog_a",
    "vfx/apex/nv_dog_b",
    "vfx/apex/nv_dog_c",
    "vfx/apex/nv_wolf_a",
    "vfx/apex/nv_wolf_b",
    "vfx/apex/nv_wolf_c",
    "vfx/apex/smokegrenade_dualfx",
};

static const char* const PC_NCS_3[] = {
    "ALIENS_BLOCKER_HIVE_DRILL_HINT",
    "ALIENS_BLOCKER_HIVE_HINT",
    "ALIENS_PRESTIGE_NO_DEPLOYABLES_PICKUP",
    "ALIENS_PRESTIGE_PISTOLS_ONLY_AMMO_DIST",
    "GAME_OBJECTIVECOMPLETED",
    "GAME_OBJECTIVEFAILED",
    "LUA_MENU_ACQUIRING_INTEL",
    "MPUI_BEING_REVIVED",
    "MPUI_COMMANDER_HINT",
    "MPUI_MAX_XP",
    "MPUI_MAX_XP_DESC",
    "MPUI_REVIVING",
    "MP_BOMBSITE_IN_USE",
    "MP_BOMB_A_TIMER",
    "MP_BOMB_B_TIMER",
    "MP_BOMB_DEFUSED",
    "MP_BREACH",
    "MP_BREACHING",
    "MP_CANT_PLANT_WITHOUT_BOMB",
    "MP_CHALLENGE_COMPLETED",
    "MP_CHANGE_CLASS_NEXT_SPAWN",
    "MP_DEFEAT",
    "MP_DEFUSING_EXPLOSIVE",
    "MP_DOM_NEUTRAL_FLAG_CAPTURED",
    "MP_DOOR_USE_CLOSE",
    "MP_DOOR_USE_OPEN",
    "MP_DRAW",
    "MP_ELEVATOR_USE",
    "MP_ENDED_GAME",
    "MP_ENEMIES_ELIMINATED",
    "MP_ENEMY_FLAG_CAPTURED_BY",
    "MP_EXPLOSIVES_DEFUSED_BY",
    "MP_EXPLOSIVES_DROPPED_BY",
    "MP_EXPLOSIVES_PLANTED_BY",
    "MP_EXPLOSIVES_RECOVERED_BY",
    "MP_FEDERATION_ELIMINATED",
    "MP_FEDERATION_FORFEITED",
    "MP_FEDERATION_NAME",
    "MP_FEDERATION_SHORT_NAME",
    "MP_FIRSTPLACE_NAME",
    "MP_FIRST_BLOOD",
    "MP_FRIENDLY_FIRE_WILL_NOT",
    "MP_GHOSTS_ELIMINATED",
    "MP_GHOSTS_FORFEITED",
    "MP_GHOSTS_NAME",
    "MP_GHOSTS_SHORT_NAME",
    "MP_GRABBED_FLAG_FIRST",
    "MP_HALFTIME",
    "MP_HORDE_BLEED_OUT",
    "MP_HORDE_NEXT_AIR_DROP",
    "MP_HORDE_ROUND_NUM",
    "MP_HORDE_ROUND_START_TIMER",
    "MP_HORDE_SPECIAL_ROUND_TIME",
    "MP_HORDE_WEAPON_LEVEL",
    "MP_HOST_ENDED_GAME",
    "MP_HOST_ENDGAME_RESPONSE",
    "MP_INTERMISSION",
    "MP_MATCH_BONUS_IS",
    "MP_MATCH_RESUMING_IN",
    "MP_MATCH_STARTING",
    "MP_MATCH_STARTING_IN",
    "MP_MATCH_TIE",
    "MP_NEUTRAL_FLAG_CAPTURED_BY",
    "MP_NEXT_DROP_ZONE_IN",
    "MP_NO_RESPAWN",
    "MP_OBITUARY_ENEMY",
    "MP_OBITUARY_FRIENDLY",
    "MP_OBITUARY_NEUTRAL",
    "MP_OPPONENT_FORFEITING_IN",
    "MP_OVERTIME",
    "MP_PATCH_PICKUP_PORTABLE_RADAR",
    "MP_PATCH_PICKUP_SCRAMBLER",
    "MP_PATCH_USING",
    "MP_PICKUP_BOUNCING_BETTY",
    "MP_PICKUP_C4",
    "MP_PICKUP_CLAYMORE",
    "MP_PICKUP_MOTION_SENSOR",
    "MP_PICKUP_PROXIMITY_EXPLOSIVE",
    "MP_PICKUP_TROPHY",
    "MP_PLANTING_EXPLOSIVE",
    "MP_PLAYERS_FORFEITED",
    "MP_PLUS",
    "MP_ROUNDEND",
    "MP_ROUND_DRAW",
    "MP_ROUND_LIMIT_REACHED",
    "MP_ROUND_LOSS",
    "MP_ROUND_WIN",
    "MP_SCORE_LIMIT_REACHED",
    "MP_SECONDPLACE_NAME",
    "MP_SECURING_POSITION",
    "MP_SETTING_TRAP",
    "MP_SET_TRAP",
    "MP_SOTF_CRATE_MULTIPLE",
    "MP_SOTF_CRATE_SINGLE",
    "MP_SPAWN_FLAG_WAIT",
    "MP_SPAWN_NEXT_ROUND",
    "MP_SPAWN_TAG_WAIT",
    "MP_SUDDEN_DEATH",
    "MP_SWITCHING_SIDES",
    "MP_TARGET_DESTROYED",
    "MP_TEAM_0_NAME",
    "MP_TEAM_1_NAME",
    "MP_THIRDPLACE_NAME",
    "MP_TIME_LIMIT_REACHED",
    "MP_TIME_TILL_SPAWN",
    "MP_VICTORY",
    "MP_WAITING_FOR_MORE_PLAYERS",
    "MP_WAITING_FOR_PLAYERS",
    "MP_WAITING_FOR_TEAMS",
    "MP_WAITING_TO_SAFESPAWN",
    "MP_WAITING_TO_SPAWN",
    "PERKS_ALL",
    "PERKS_ASSASSIN",
    "PERKS_BLASTSHIELD",
    "PERKS_BLINDEYE",
    "PERKS_BOMB_SQUAD",
    "PERKS_DEADSILENCE",
    "PERKS_DEEP_IMPACT",
    "PERKS_EXPLOSIVE_DAMAGE",
    "PERKS_HARDLINE",
    "PERKS_IRON_LUNGS",
    "PERKS_LONGERSPRINT",
    "PERKS_PAINT",
    "PERKS_QUICKDRAW",
    "PERKS_SCAVENGER",
    "PERKS_SLEIGHT_OF_HAND",
    "PERKS_STALKER",
    "PERKS_STEADY_AIM",
    "PERKS_UNLIMITED_SPRINT",
    "PLATFORM_CALL_NUKE",
    "PLATFORM_COWARDS_WAY_OUT",
    "PLATFORM_GET_KILLSTREAK",
    "PLATFORM_GET_RANDOM",
    "PLATFORM_HOLD_TO_DEFUSE_EXPLOSIVES",
    "PLATFORM_HOLD_TO_DROP",
    "PLATFORM_HOLD_TO_PLANT_EXPLOSIVES",
    "PLATFORM_HOLD_TO_USE",
    "PLATFORM_PRESS_TO_RESPAWN",
    "PLATFORM_PRESS_TO_SKIP",
    "PLATFORM_PRESS_TO_SPAWN",
    "PLATFORM_REVIVE",
    "WEAPON_MORTAR_SHELL",
};

static const char* const PC_NCS_4[] = {
    "ac130timer",
    "blood_effect_center",
    "blood_effect_left",
    "blood_effect_right",
    "changeclass",
    "changeclass_marines",
    "changeclass_opfor",
    "class",
    "class_marines",
    "class_opfor",
    "dev_vision_exec",
    "dirt_effect_center",
    "dirt_effect_left",
    "dirt_effect_right",
    "endgameupdate",
    "killedby_card_display",
    "killedby_card_hide",
    "perk_display",
    "perk_hide",
    "remotetank_timer",
    "team_marinesopfor",
    "team_mt_options",
    "youkilled_card_display",
};

static const char* const PC_NCS_5[] = {
    "dev_vision_noloc",
};

static const ncs_asset_t PC_NCS[] = {
    { "ncs_mdl_common_core_dlc_updated_mp", 0, 2, 4, PC_NCS_0 },
    { "ncs_mdl_patch_common_bots_mp", 0, 1, 1, PC_NCS_1 },
    { "ncs_vfx_code_nvidia_mp", 4, 2, 7, PC_NCS_2 },
    { "ncs_loc_eng_patch_code_post_gfx_mp", 5, 2, 142, PC_NCS_3 },
    { "ncs_mnu_common_mp", 9, 2, 23, PC_NCS_4 },
    { "ncs_mnu_common_core_mp", 9, 2, 1, PC_NCS_5 },
};

static constexpr uint32_t PC_NCS_COUNT = sizeof(PC_NCS) / sizeof(PC_NCS[0]);

static constexpr uint32_t NCS_INDEXED_GROUPS = 0x47FFBF;
static constexpr uint32_t NCS_GROUP_COUNT = 23;
static constexpr size_t NCS_GROUP_LIST_STRIDE = 16;
static constexpr size_t NCS_GROUP_LIST_USED = 8;

static uintptr_t g_base = 0;
static void* DB_GetAllXAssetOfType_s = nullptr;
static void* NCS_AddList_s = nullptr;
static ncs_asset_t g_trimmed[NCS_LIST_MAX] = {};
static const ncs_asset_t* g_trimmed_from[NCS_LIST_MAX] = {};
static uint32_t g_trimmed_count = 0;
static uint32_t g_trim_logged = 0;

static const ncs_asset_t* trimmed_copy(const ncs_asset_t* list, uint32_t keep)
{
    uint32_t slot = 0;

    while (slot < g_trimmed_count && g_trimmed_from[slot] != list)
        ++slot;

    if (slot == g_trimmed_count)
    {
        if (g_trimmed_count >= NCS_LIST_MAX)
            return nullptr;

        ++g_trimmed_count;
    }

    g_trimmed_from[slot] = list;
    g_trimmed[slot] = *list;
    g_trimmed[slot].count = keep;
    return &g_trimmed[slot];
}

static uint64_t NCS_AddList_d(const ncs_asset_t* list)
{
    using add_list_t = uint64_t (*)(const ncs_asset_t*);

    if (!list || list->type >= NCS_GROUP_COUNT || !((NCS_INDEXED_GROUPS >> list->type) & 1))
        return ((add_list_t)NCS_AddList_s)(list);

    const uint64_t range = *(const uint64_t*)(g_base + iw6_addr::net::ncsGroupRanges + 8 * (size_t)list->type);
    const uint32_t room = (uint32_t)(range >> 32) ? (uint32_t)(range >> 32) - 1 : 0;
    const uint32_t used = *(const uint32_t*)(g_base + iw6_addr::net::ncsGroupLists + NCS_GROUP_LIST_STRIDE * list->type + NCS_GROUP_LIST_USED);

    if (list->count + used <= room)
        return ((add_list_t)NCS_AddList_s)(list);

    const uint32_t keep = used < room ? room - used : 0;
    const ncs_asset_t* const trimmed = trimmed_copy(list, keep);

    if (!trimmed)
        return ((add_list_t)NCS_AddList_s)(list);

    if (!((g_trim_logged >> list->type) & 1))
    {
        g_trim_logged |= 1u << list->type;
        printf("[ncs] %s has %u more strings than this console has room for, they are left out\n", list->name ? list->name : "a net constant list", list->count - keep);
    }

    return ((add_list_t)NCS_AddList_s)(trimmed);
}

static const char* const EXTINCTION_LISTS[] = {
    "ncs_vfx_code_nvidia_mp",
    "ncs_mnu_common_mp",
};

static bool in_extinction(const char* name)
{
    for (const char* list : EXTINCTION_LISTS)
        if (!strcmp(list, name))
            return true;

    return false;
}

static uint32_t DB_GetAllXAssetOfType_d(int64_t type, uintptr_t* out)
{
    uint32_t count = ((all_of_type_t)DB_GetAllXAssetOfType_s)(type, out);

    if (type != NCS_ASSET_TYPE || !iw6_protocol_pc_on())
        return count;

    const bool extinction = *(const volatile uint8_t*)(g_base + iw6_addr::net::aliensMode) != 0;

    if (!out)
        return count + PC_NCS_COUNT;

    for (uint32_t p = 0; p < PC_NCS_COUNT; ++p)
    {
        uint32_t i = 0;

        while (i < count && strcmp(*(const char* const*)out[i], PC_NCS[p].name))
            ++i;

        if (i < count)
            out[i] = (uintptr_t)&PC_NCS[p];
        else if ((!extinction || in_extinction(PC_NCS[p].name)) && count < NCS_LIST_MAX)
            out[count++] = (uintptr_t)&PC_NCS[p];
    }

    return count;
}

bool iw6_ncs_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool lists = HOOK(DB_GetAllXAssetOfType, g_base + iw6_addr::net::DB_GetAllXAssetOfType);

    if (!lists)
        printf("[ncs] the PC net constant lists could not be hooked\n");

    const bool room = HOOK(NCS_AddList, g_base + iw6_addr::net::NCS_AddList);

    if (!room)
        printf("[ncs] net constant lists that overflow the console's room still end the join\n");

    return lists && room;
}
