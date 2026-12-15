#include "TITLES/S1/includes.hpp"

static constexpr size_t DLC_ENTRY_SIZE = 0x34;
static constexpr size_t DLC_ENTRY_MOUNTED = 4;
static constexpr size_t DLC_ENTRY_PATH = 0x24;
static constexpr size_t DLC_PATH_MAX = 16;
static constexpr int DLC_ENTRIES_MAX = 256;
static constexpr uint32_t WEAPON_INDEX_MASK = 0x3FF;
static constexpr uint32_t WEAPON_ASSET_TYPE = 39;
static constexpr size_t WEAPON_DEF_ALTERNATE = 3510;
static constexpr char STAND_IN_WEAPON[] = "defaultweapon_mp";
static constexpr int STAND_INS_MAX = 64;
static constexpr size_t WEAPON_NAME_MAX = 64;
static constexpr uint32_t RAWFILE_ASSET_TYPE = 48;
static constexpr char RUMBLE_INFO[] = "rumble info file";
static constexpr char STAND_IN_RUMBLE[] = "rumble/damage_light";

using find_dlc_t = uintptr_t (*)(uint32_t prefix, const char* name, const char* suffix);
using zone_prefix_t = const char* (*)(uint32_t prefix);
using file_exists_t = bool (*)(const char* path);
using weapon_index_t = uint32_t (*)(const char* name, void* on_register);
using find_asset_t = uintptr_t (*)(uint32_t type, const char* name, int wait);
using setup_weapon_t = void (*)(uint32_t index, bool skip_alternate);
using is_default_t = int32_t (*)(uint32_t type, const char* name);
using load_info_t = void (*)(const char* name, const char* what, const char* ident, char* out);

struct stand_in_t
{
    char name[WEAPON_NAME_MAX];
    uint32_t index;
};

static void* Content_FindDlcForFile_s = nullptr;
static void* BG_GetWeaponIndexForName_s = nullptr;
static void* CG_RegisterWeapon_s = nullptr;
static void* Com_LoadInfoString_s = nullptr;
static uint32_t g_server_slot = 0;
static void* CG_GetWeaponAnimTree_s = nullptr;
static stand_in_t g_stand_ins[STAND_INS_MAX];
static int g_stand_in_count = 0;

static uintptr_t game(uintptr_t offset)
{
    return (uintptr_t)get_base_address() + offset;
}

static uintptr_t Content_FindDlcForFile_d(uint32_t prefix, const char* name, const char* suffix)
{
    const uintptr_t found = ((find_dlc_t)Content_FindDlcForFile_s)(prefix, name, suffix);

    if (found || !name || !name[0])
        return found;

    const char* const folder = ((zone_prefix_t)game(s1_addr::content::FS_ZonePrefix))(prefix);
    int count = *(const int32_t*)game(s1_addr::content::contentPackageCount);

    if (count > DLC_ENTRIES_MAX)
        count = DLC_ENTRIES_MAX;

    for (int i = 0; i < count; ++i)
    {
        const uintptr_t entry = game(s1_addr::content::contentDlcTable) + i * DLC_ENTRY_SIZE;

        if (!*(const int32_t*)entry)
            continue;

        char mount[DLC_PATH_MAX + 1];

        memcpy(mount, (const void*)(entry + DLC_ENTRY_PATH), DLC_PATH_MAX);
        mount[DLC_PATH_MAX] = 0;

        if (!mount[0])
            continue;

        char path[256];

        snprintf(path, sizeof(path), "%s/%s%s%s", mount, folder ? folder : "", name, suffix ? suffix : "");

        if (!((file_exists_t)game(s1_addr::content::FS_FileExists))(path))
            continue;

        *(uint8_t*)(entry + DLC_ENTRY_MOUNTED) = 1;
        return entry;
    }

    return 0;
}

static bool stand_in_valid(const stand_in_t& stand_in, uintptr_t header)
{
    const uint32_t count = *(const uint32_t*)game(s1_addr::content::bg_numWeapons);
    const uintptr_t* const defs = (const uintptr_t*)game(s1_addr::content::bg_weaponDefs);

    return stand_in.index && stand_in.index <= count && defs[stand_in.index] == header;
}

static uint32_t append_weapon(uintptr_t header)
{
    uint32_t* const count = (uint32_t*)game(s1_addr::content::bg_numWeapons);
    uintptr_t* const defs = (uintptr_t*)game(s1_addr::content::bg_weaponDefs);
    const uint32_t index = (*count + 1) & WEAPON_INDEX_MASK;

    if (!index)
        return 0;

    *count = *count + 1;
    defs[index] = header;
    ((setup_weapon_t)game(s1_addr::content::BG_SetupWeaponDef))(index, *(const uint8_t*)(header + WEAPON_DEF_ALTERNATE) == 0);
    return index;
}

static bool fill_to_server_slot(uintptr_t stand_in)
{
    const uint32_t* const count = (const uint32_t*)game(s1_addr::content::bg_numWeapons);

    while (g_server_slot > *count + 1)
    {
        if (!append_weapon(stand_in))
            return false;
    }

    return true;
}

static uint32_t stand_in_weapon(const char* name, uintptr_t header)
{
    for (int i = 0; i < g_stand_in_count; ++i)
        if (!strcmp(g_stand_ins[i].name, name) && stand_in_valid(g_stand_ins[i], header))
            return g_stand_ins[i].index;

    int slot = -1;

    for (int i = 0; i < g_stand_in_count && slot < 0; ++i)
        if (!stand_in_valid(g_stand_ins[i], header))
            slot = i;

    if (slot < 0)
    {
        if (g_stand_in_count >= STAND_INS_MAX)
            return 0;

        slot = g_stand_in_count++;
    }

    const uint32_t index = append_weapon(header);

    if (!index)
        return 0;

    str_copy(g_stand_ins[slot].name, sizeof(g_stand_ins[slot].name), name);
    g_stand_ins[slot].index = index;

    printf("[content] the server's weapon %s is not on this console, %s stands in\n", name, STAND_IN_WEAPON);
    return index;
}

static uint32_t server_weapon(const char* name)
{
    const find_asset_t find = (find_asset_t)game(s1_addr::drawing::DB_FindXAssetHeader);
    const uintptr_t stand_in = find(WEAPON_ASSET_TYPE, STAND_IN_WEAPON, 0);

    if (!stand_in || !fill_to_server_slot(stand_in))
        return 0;

    const uintptr_t header = find(WEAPON_ASSET_TYPE, name, 0);

    if (!header)
        return stand_in_weapon(name, stand_in);

    uintptr_t* const defs = (uintptr_t*)game(s1_addr::content::bg_weaponDefs);

    if (g_server_slot && g_server_slot <= *(const uint32_t*)game(s1_addr::content::bg_numWeapons) && defs[g_server_slot] == stand_in)
    {
        defs[g_server_slot] = header;
        ((setup_weapon_t)game(s1_addr::content::BG_SetupWeaponDef))(g_server_slot, *(const uint8_t*)(header + WEAPON_DEF_ALTERNATE) == 0);
        return g_server_slot;
    }

    return append_weapon(header);
}

static uint32_t move_to_server_slot(const char* name, uint32_t index)
{
    const uint32_t count = *(const uint32_t*)game(s1_addr::content::bg_numWeapons);
    uintptr_t* const defs = (uintptr_t*)game(s1_addr::content::bg_weaponDefs);
    const uintptr_t header = defs[index];

    if (!header || g_server_slot > WEAPON_INDEX_MASK)
        return index;

    if (g_server_slot > count)
    {
        const find_asset_t find = (find_asset_t)game(s1_addr::drawing::DB_FindXAssetHeader);
        const uintptr_t stand_in = find(WEAPON_ASSET_TYPE, STAND_IN_WEAPON, 0);

        if (!stand_in || !fill_to_server_slot(stand_in))
            return index;

        const uint32_t placed = append_weapon(header);

        return placed ? placed : index;
    }

    defs[g_server_slot] = header;
    ((setup_weapon_t)game(s1_addr::content::BG_SetupWeaponDef))(g_server_slot, *(const uint8_t*)(header + WEAPON_DEF_ALTERNATE) == 0);

    return g_server_slot;
}

static uint32_t BG_GetWeaponIndexForName_d(const char* name, void* on_register)
{
    const uint32_t index = ((weapon_index_t)BG_GetWeaponIndexForName_s)(name, on_register);
    const uintptr_t at = (uintptr_t)__builtin_return_address(0);

    if (!name || !name[0] || at < game(s1_addr::content::CG_RegisterWeapon) || at >= game(s1_addr::content::CG_RegisterWeapon_end))
        return index;

    if (index & WEAPON_INDEX_MASK)
        return g_server_slot && (index & WEAPON_INDEX_MASK) != g_server_slot ? move_to_server_slot(name, index & WEAPON_INDEX_MASK) : index;

    const uint32_t placed = server_weapon(name);

    return placed ? placed : index;
}

static uint64_t CG_RegisterWeapon_d(uint64_t client, uint32_t slot)
{
    g_server_slot = slot;
    const uint64_t result = ((uint64_t (*)(uint64_t, uint32_t))CG_RegisterWeapon_s)(client, slot);
    g_server_slot = 0;
    return result;
}

static bool rawfile_present(const char* name)
{
    return ((find_asset_t)game(s1_addr::drawing::DB_FindXAssetHeader))(RAWFILE_ASSET_TYPE, name, 0) &&
           !((is_default_t)game(s1_addr::gsc::DB_IsXAssetDefault))(RAWFILE_ASSET_TYPE, name);
}

static void Com_LoadInfoString_d(const char* name, const char* what, const char* ident, char* out)
{
    if (name && what && !strcmp(what, RUMBLE_INFO) && !rawfile_present(name) && rawfile_present(STAND_IN_RUMBLE))
    {
        printf("[content] the server's rumble %s is not on this console, %s plays instead\n", name, STAND_IN_RUMBLE);
        name = STAND_IN_RUMBLE;
    }

    ((load_info_t)Com_LoadInfoString_s)(name, what, ident, out);
}

static void fill_weapon_slot(uint32_t index)
{
    uintptr_t* const defs = (uintptr_t*)game(s1_addr::content::bg_weaponDefs);
    const uint32_t count = *(const uint32_t*)game(s1_addr::content::bg_numWeapons);
    const uintptr_t stand_in = ((find_asset_t)game(s1_addr::drawing::DB_FindXAssetHeader))(WEAPON_ASSET_TYPE, STAND_IN_WEAPON, 0);

    if (!index || defs[index] || !stand_in)
        return;

    if (index <= count)
    {
        defs[index] = stand_in;
        ((setup_weapon_t)game(s1_addr::content::BG_SetupWeaponDef))(index, *(const uint8_t*)(stand_in + WEAPON_DEF_ALTERNATE) == 0);
    }
    else
    {
        const uint32_t saved = g_server_slot;

        g_server_slot = index;

        if (fill_to_server_slot(stand_in))
            append_weapon(stand_in);

        g_server_slot = saved;
    }
}

static uint64_t CG_GetWeaponAnimTree_d(HOOK_ARGS)
{
    const uint32_t index = (uint32_t)a1 & WEAPON_INDEX_MASK;

    fill_weapon_slot(index);

    if (!((const uintptr_t*)game(s1_addr::content::bg_weaponDefs))[index])
        return 0;

    return ((hook_passthrough_t)CG_GetWeaponAnimTree_s)(HOOK_FORWARD);
}

bool s1_content_install()
{
    const bool files = HOOK(Content_FindDlcForFile, game(s1_addr::content::Content_FindDlcForFile)) && HOOK(Com_LoadInfoString, game(s1_addr::content::Com_LoadInfoString));
    const bool weapons = HOOK(BG_GetWeaponIndexForName, game(s1_addr::mode::BG_GetWeaponIndexForName)) && HOOK(CG_RegisterWeapon, game(s1_addr::content::CG_RegisterWeapon)) &&
                         HOOK(CG_GetWeaponAnimTree, game(s1_addr::content::CG_GetWeaponAnimTree));

    if (!files || !weapons)
        printf("[content] owned DLC map files %s, server weapon slots %s\n", files ? "on" : "FAILED", weapons ? "on" : "FAILED");

    return files && weapons;
}
