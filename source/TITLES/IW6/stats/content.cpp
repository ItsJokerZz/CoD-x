#include "TITLES/IW6/includes.hpp"

using have_pack_t = char (*)(int64_t mask, int32_t* out);
using map_count_t = int64_t (*)();
using pack_by_name_t = uint8_t (*)(int32_t user, const char* name);
using entitlement_t = char (*)(int32_t user, int32_t id);
using clan_value_t = int64_t (*)(void* clan);
using ucd_registered_t = char (*)(int32_t user, void* out);
using store_ready_t = char (*)();
using column_value_t = const char* (*)(int64_t table, int32_t row, int32_t column);
using item_available_t = bool (*)(int32_t user, int64_t table, int32_t row);
using meets_requirements_t = char (*)(int64_t profile, int64_t table, uint32_t row);
using camo_unlocked_t = bool (*)(int64_t weapons, int64_t weapon, int64_t camo, int64_t profile);

static constexpr uint32_t ALL_PACKS = 0xFFu;
static constexpr int32_t PAST_TITLE_COLUMN_FIRST = 16;
static constexpr int32_t PAST_TITLE_COLUMN_LAST = 19;
static constexpr int64_t CLAN_LEVEL = 25;
static constexpr int64_t CLAN_REWARDS = 128;
static constexpr int64_t CLAN_POINTS = 1000000;
static constexpr int64_t CLAN_NODES = 64;
static constexpr int64_t CLAN_POSITION = 1;
static constexpr int64_t CLAN_DIVISION = 5;

struct unlock_type_t
{
    const char*  type;
    iw6_unlock_t toggle;
};

static constexpr int32_t UNLOCK_TYPE_COLUMN = 1;

static const unlock_type_t UNLOCK_TYPES[] = {
    { "weapon", IW6_UNLOCK_WEAPONS_MP },
    { "weaponAttachment", IW6_UNLOCK_ATTACHMENTS_MP },
    { "weaponBuff", IW6_UNLOCK_ATTACHMENTS_MP },
    { "weaponCamo", IW6_UNLOCK_CAMOS_MP },
    { "weaponReticle", IW6_UNLOCK_RETICLES_MP },
    { "killstreak", IW6_UNLOCK_KILLSTREAKS_MP },
    { "perk", IW6_UNLOCK_PERKS_MP },
};

static uintptr_t g_base = 0;

static void* Content_HavePack_s = nullptr;
static void* Content_PartyPacks_s = nullptr;
static void* Content_PartyHasPack_s = nullptr;
static void* Content_MapCountGate_s = nullptr;
static void* Content_HavePackByName_s = nullptr;
static void* Entitlement_IsIdUnlocked_s = nullptr;
static void* UCD_IsRegistered_s = nullptr;
static void* Store_IsReady_s = nullptr;
static void* StringTable_GetColumnValueForRow_s = nullptr;
static void* Unlock_IsItemAvailable_s = nullptr;
static void* Unlock_MeetsRequirements_s = nullptr;
static void* Camo_IsUnlocked_s = nullptr;
static void* Clan_GetLevel_s = nullptr;
static void* ClanWars_GetRewardCount_s = nullptr;
static void* ClanWars_GetPoints_s = nullptr;
static void* ClanWars_GetHeldNodes_s = nullptr;
static void* ClanWars_GetPosition_s = nullptr;
static void* ClanWars_GetDivision_s = nullptr;

static bool caller_in(uintptr_t caller, uintptr_t low, uintptr_t high)
{
    return caller >= g_base + low && caller < g_base + high;
}

static char Content_HavePack_d(int64_t mask, int32_t* out)
{
    return 1;
}

static int64_t Content_MapCountGate_d()
{
    return 1;
}

static uint32_t Content_PartyPacks_d()
{
    return ALL_PACKS;
}

static bool Content_PartyHasPack_d()
{
    return true;
}

static uint8_t Content_HavePackByName_d(int32_t user, const char* name)
{
    return 1;
}

static char Entitlement_IsIdUnlocked_d(int32_t user, int32_t id)
{
    return 1;
}

static char UCD_IsRegistered_d(int32_t user, void* out)
{
    const char result = ((ucd_registered_t)UCD_IsRegistered_s)(user, out);

    if (result || !caller_in((uintptr_t)__builtin_return_address(0), iw6_addr::content::Unlock_IsItemAvailable, iw6_addr::content::Unlock_IsItemAvailable_end))
        return result;

    return 1;
}

static char Store_IsReady_d()
{
    const char result = ((store_ready_t)Store_IsReady_s)();

    if (result || !caller_in((uintptr_t)__builtin_return_address(0), iw6_addr::content::loadoutSlotsLow, iw6_addr::content::loadoutSlotsHigh))
        return result;

    return 1;
}

static const char* StringTable_GetColumnValueForRow_d(int64_t table, int32_t row, int32_t column)
{
    if (column >= PAST_TITLE_COLUMN_FIRST && column <= PAST_TITLE_COLUMN_LAST
        && caller_in((uintptr_t)__builtin_return_address(0), iw6_addr::content::Unlock_MeetsRequirements_pastTitlesLow, iw6_addr::content::Unlock_MeetsRequirements_pastTitlesHigh))
        return (const char*)(g_base + iw6_addr::content::emptyString);

    return ((column_value_t)StringTable_GetColumnValueForRow_s)(table, row, column);
}

static iw6_unlock_t unlock_for_row(int64_t table, int32_t row)
{
    const column_value_t column = StringTable_GetColumnValueForRow_s ? (column_value_t)StringTable_GetColumnValueForRow_s
                                                                     : (column_value_t)(g_base + iw6_addr::content::StringTable_GetColumnValueForRow);
    const char* const type = table ? column(table, row, UNLOCK_TYPE_COLUMN) : nullptr;

    if (!type)
        return IW6_UNLOCK_ITEMS_MP;

    for (const unlock_type_t& entry : UNLOCK_TYPES)
        if (!strcmp(type, entry.type))
            return entry.toggle;

    return IW6_UNLOCK_ITEMS_MP;
}

static bool Unlock_IsItemAvailable_d(int32_t user, int64_t table, int32_t row)
{
    return iw6_unlock_on(unlock_for_row(table, row)) || ((item_available_t)Unlock_IsItemAvailable_s)(user, table, row);
}

static char Unlock_MeetsRequirements_d(int64_t profile, int64_t table, uint32_t row)
{
    return iw6_unlock_on(unlock_for_row(table, (int32_t)row)) ? 1 : ((meets_requirements_t)Unlock_MeetsRequirements_s)(profile, table, row);
}

static bool Camo_IsUnlocked_d(int64_t weapons, int64_t weapon, int64_t camo, int64_t profile)
{
    return iw6_unlock_on(IW6_UNLOCK_CAMOS_MP) || ((camo_unlocked_t)Camo_IsUnlocked_s)(weapons, weapon, camo, profile);
}

static int64_t clan_value(void* original, void* clan, int64_t floor)
{
    const int64_t real = ((clan_value_t)original)(clan);

    return real < floor ? floor : real;
}

static int64_t Clan_GetLevel_d(void* clan)
{
    return clan_value(Clan_GetLevel_s, clan, CLAN_LEVEL);
}

static int64_t ClanWars_GetRewardCount_d(void* clan)
{
    return clan_value(ClanWars_GetRewardCount_s, clan, CLAN_REWARDS);
}

static int64_t ClanWars_GetPoints_d(void* clan)
{
    return clan_value(ClanWars_GetPoints_s, clan, CLAN_POINTS);
}

static int64_t ClanWars_GetHeldNodes_d(void* clan)
{
    return clan_value(ClanWars_GetHeldNodes_s, clan, CLAN_NODES);
}

static int64_t ClanWars_GetPosition_d(void* clan)
{
    return CLAN_POSITION;
}

static int64_t ClanWars_GetDivision_d(void* clan)
{
    return clan_value(ClanWars_GetDivision_s, clan, CLAN_DIVISION);
}

bool iw6_content_install()
{
    g_base = (uintptr_t)get_base_address();

    int hooked = 0;
    int total = 0;

    const auto count = [&](bool ok) {
        ++total;
        hooked += ok ? 1 : 0;
    };

    count(HOOK(Content_HavePack, g_base + iw6_addr::content::Content_HavePack));
    count(HOOK(Content_MapCountGate, g_base + iw6_addr::content::Content_MapCountGate));
    count(HOOK(Content_HavePackByName, g_base + iw6_addr::content::Content_HavePackByName));
    count(HOOK(Content_PartyPacks, g_base + iw6_addr::content::Content_PartyPacks));
    count(HOOK(Content_PartyHasPack, g_base + iw6_addr::content::Content_PartyHasPack));
    count(HOOK(Entitlement_IsIdUnlocked, g_base + iw6_addr::content::Entitlement_IsIdUnlocked));
    count(HOOK(UCD_IsRegistered, g_base + iw6_addr::content::UCD_IsRegistered));
    count(HOOK(Store_IsReady, g_base + iw6_addr::content::Store_IsReady));
    count(HOOK(StringTable_GetColumnValueForRow, g_base + iw6_addr::content::StringTable_GetColumnValueForRow));
    count(HOOK(Unlock_IsItemAvailable, g_base + iw6_addr::content::Unlock_IsItemAvailable));
    count(HOOK(Unlock_MeetsRequirements, g_base + iw6_addr::content::Unlock_MeetsRequirements));
    count(HOOK(Camo_IsUnlocked, g_base + iw6_addr::content::Camo_IsUnlocked));
    count(HOOK(Clan_GetLevel, g_base + iw6_addr::content::Clan_GetLevel));
    count(HOOK(ClanWars_GetRewardCount, g_base + iw6_addr::content::ClanWars_GetRewardCount));
    count(HOOK(ClanWars_GetPoints, g_base + iw6_addr::content::ClanWars_GetPoints));
    count(HOOK(ClanWars_GetHeldNodes, g_base + iw6_addr::content::ClanWars_GetHeldNodes));
    count(HOOK(ClanWars_GetPosition, g_base + iw6_addr::content::ClanWars_GetPosition));
    count(HOOK(ClanWars_GetDivision, g_base + iw6_addr::content::ClanWars_GetDivision));

    printf("[content] %d of %d content hooks on; DLC, class slots and Clan Wars always owned, the rest follow their unlock toggle (weapons_mp, attachments_mp, camos_mp, reticles_mp, killstreaks_mp, perks_mp, class_slots_mp, items_mp, challenges_mp), off by default like BO3\n", hooked, total);

    return hooked == total;
}
