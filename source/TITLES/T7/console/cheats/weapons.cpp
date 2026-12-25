#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
using get_weapon_t = uint64_t (*)(const char*, uint8_t, uint64_t);
using give_weapon_t = uint32_t (*)(uintptr_t, uintptr_t, uint64_t, uint64_t, uint64_t, int32_t);
using init_ammo_t = void (*)(uintptr_t, uint64_t);
using stock_ammo_t = int (*)(uintptr_t, uint64_t);
using clip_slot_t = int32_t* (*)(uintptr_t, uint64_t);

static constexpr const char* GIVE_ALL_SKIP[] = { "perk_bottle", "knuckle_crack", "flourish", "zombie_fists", "zombie_builder", "bgb_" };
static constexpr char UPGRADED_SUFFIX[] = "_upgraded";
static constexpr char SHORT_UPGRADED_SUFFIX[] = "_up";
static constexpr char PAP_CAMO_FIELD[] = "pack_a_punch_camo_index";
static constexpr char PAP_VARIANTS_FIELD[] = "pack_a_punch_camo_index_number_variants";
static constexpr size_t CLIENT_WEAPON_SLOTS = 888;
static constexpr size_t WEAPON_SLOT_STRIDE = 48;
static constexpr size_t WEAPON_SLOT_OPTIONS = 8;
static constexpr size_t WEAPON_VARIANT_DEF = 24;
static constexpr size_t WEAPON_DEF_MODE_NAME = 8;
static constexpr size_t WEAPON_DEF_CLASS = 112;
static constexpr size_t WEAPON_INVENTORY_TYPE = 124;
static constexpr size_t WEAPON_DEF_AMMO_A = 144;
static constexpr size_t WEAPON_DEF_AMMO_B = 148;
static constexpr int32_t WEAPON_CLASS_TURRET = 7;
static constexpr int32_t WEAPON_CLASS_NON_PLAYER = 8;
static constexpr int32_t INVENTORY_PRIMARY = 0;
static constexpr int32_t INVENTORY_ABILITY = 6;
static constexpr int32_t INVENTORY_HEAVY = 7;
static constexpr uint64_t OPTIONS_CAMO_MASK = 0xFF;
static constexpr uint64_t OPTIONS_OWNER_MASK = 0x1F;
static constexpr int OPTIONS_OWNER_SHIFT = 32;
static constexpr int32_t PAP_CAMO_DEFAULT = 42;
static constexpr int32_t RELIABLE_COMMAND = 1;
static constexpr int SWITCH_WEAPON_COMMAND = 'h';

static int32_t g_pap_camo = PAP_CAMO_DEFAULT;
static char g_pap_camo_map[64] = {};

uint64_t slot_weapon(uintptr_t client, int slot)
{
    return *(const uint64_t*)(client + CLIENT_WEAPON_SLOTS + WEAPON_SLOT_STRIDE * (size_t)slot);
}

bool holds(uintptr_t client, uint64_t weapon)
{
    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
        if ((slot_weapon(client, i) & WEAPON_INDEX_MASK) == (weapon & WEAPON_INDEX_MASK))
            return true;

    return false;
}

const char* weapon_name(uint64_t weapon)
{
    const uint32_t count = *(const uint32_t*)game_offset(t7_addr::server::bg_weaponCount);
    const uint64_t index = weapon & WEAPON_INDEX_MASK;

    if (!index || index > count)
        return "?";

    const uintptr_t def = ((const uintptr_t*)game_offset(t7_addr::server::bg_weaponVariants))[index];

    if (!def || !readable(def, sizeof(uintptr_t)))
        return "?";

    const uintptr_t name = *(const uintptr_t*)def;

    return name && readable(name, 1) ? (const char*)name : "?";
}

uint64_t weapon_named(const char* name)
{
    char text[WEAPON_NAME_SIZE];

    str_copy(text, sizeof(text), name);

    const uint64_t found = ((get_weapon_t)game_offset(t7_addr::server::BG_GetWeapon))(text, 1, 0);

    if (found & WEAPON_INDEX_MASK)
        return found;

    const uint32_t count = *(const uint32_t*)game_offset(t7_addr::server::bg_weaponCount);

    for (uint32_t index = 1; index <= count; ++index)
    {
        const char* const loaded = weapon_name(index);

        if (loaded && !strcasecmp(loaded, name))
            return index;
    }

    return found;
}

int stock(uintptr_t client, uint64_t weapon)
{
    return ((stock_ammo_t)game_offset(t7_addr::server::BG_GetTotalAmmoReserve))(client, weapon);
}

void add_ammo(int entity, uint64_t weapon, int amount)
{
    if ((weapon & WEAPON_INDEX_MASK) && amount)
        ((add_ammo_t)game_offset(t7_addr::server::Add_Ammo))(player_entity(entity), weapon, amount, 1);
}

int32_t* clip_of(uintptr_t client, uint64_t weapon)
{
    return ((clip_slot_t)game_offset(t7_addr::server::BG_GetClipSlot))(client, weapon);
}

void remove_ammo(int entity, uintptr_t client, uint64_t weapon, int amount)
{
    if (!(weapon & WEAPON_INDEX_MASK))
        return;

    const int left = stock(client, weapon) - amount;

    add_ammo(entity, weapon, -amount);

    if (left < 0)
    {
        int32_t* const clip = clip_of(client, weapon);

        if (clip)
            *clip = *clip + left > 0 ? *clip + left : 0;

        add_ammo(entity, weapon, -stock(client, weapon));
    }
}

bool can_have(const char* name)
{
    if (name[0] == '?')
        return false;

    for (const char* const skip : GIVE_ALL_SKIP)
        if (strstr(name, skip))
            return false;

    return true;
}

int32_t inventory_type(uint64_t weapon)
{
    const uint32_t count = *(const uint32_t*)game_offset(t7_addr::server::bg_weaponCount);
    const uint64_t index = weapon & WEAPON_INDEX_MASK;

    if (!index || index > count)
        return -1;

    const uintptr_t variant = ((const uintptr_t*)game_offset(t7_addr::server::bg_weaponVariants))[index];

    if (!variant || !readable(variant + WEAPON_VARIANT_DEF, sizeof(uintptr_t)))
        return -1;

    const uintptr_t def = *(const uintptr_t*)(variant + WEAPON_VARIANT_DEF);

    return def && readable(def + WEAPON_INVENTORY_TYPE, sizeof(int32_t)) ? *(const int32_t*)(def + WEAPON_INVENTORY_TYPE) : -1;
}

bool player_can_have(uint64_t weapon)
{
    const uint32_t count = *(const uint32_t*)game_offset(t7_addr::server::bg_weaponCount);
    const uint64_t index = weapon & WEAPON_INDEX_MASK;

    if (!index || index > count)
        return false;

    const uintptr_t variant = ((const uintptr_t*)game_offset(t7_addr::server::bg_weaponVariants))[index];

    if (!variant || !readable(variant + WEAPON_VARIANT_DEF, sizeof(uintptr_t)))
        return false;

    const uintptr_t def = *(const uintptr_t*)(variant + WEAPON_VARIANT_DEF);

    if (!def || !readable(def, WEAPON_DEF_AMMO_B + sizeof(int32_t)))
        return false;

    const int32_t type = *(const int32_t*)(def + WEAPON_DEF_CLASS);

    if (type == WEAPON_CLASS_TURRET || type == WEAPON_CLASS_NON_PLAYER)
        return false;

    return *(const uintptr_t*)(def + WEAPON_DEF_MODE_NAME) || (*(const int32_t*)(def + WEAPON_DEF_AMMO_A) && *(const int32_t*)(def + WEAPON_DEF_AMMO_B));
}

bool gun_slot(uint64_t weapon)
{
    const char* const name = (weapon & WEAPON_INDEX_MASK) ? weapon_name(weapon) : nullptr;

    return name && can_have(name) && inventory_type(weapon) != INVENTORY_ITEM;
}

bool primary(uint64_t weapon)
{
    return inventory_type(weapon) == INVENTORY_PRIMARY;
}

bool specialist(uint64_t weapon)
{
    const int32_t type = inventory_type(weapon);

    return type == INVENTORY_ABILITY || type == INVENTORY_HEAVY;
}

static bool short_upgraded(const char* name)
{
    const size_t length = strlen(name);
    const size_t suffix = sizeof(SHORT_UPGRADED_SUFFIX) - 1;

    return length > suffix && !strcmp(name + length - suffix, SHORT_UPGRADED_SUFFIX);
}

bool upgraded(uint64_t weapon)
{
    const char* const name = weapon_name(weapon);

    return name && (strstr(name, UPGRADED_SUFFIX) || short_upgraded(name));
}

void stock_name(uint64_t weapon, char* out, size_t size)
{
    const char* const name = weapon_name(weapon);
    const char* const mark = strstr(name, UPGRADED_SUFFIX);

    if (!mark && short_upgraded(name))
    {
        snprintf(out, size, "%.*s", (int)(strlen(name) - (sizeof(SHORT_UPGRADED_SUFFIX) - 1)), name);
        return;
    }

    if (!mark)
    {
        snprintf(out, size, "%s", name);
        return;
    }

    snprintf(out, size, "%.*s%s", (int)(mark - name), name, mark + sizeof(UPGRADED_SUFFIX) - 1);
}

void fill_clip(uintptr_t client, uint64_t weapon)
{
    int32_t* const clip = clip_of(client, weapon);
    const int size = ((clip_size_t)game_offset(t7_addr::server::BG_GetClipSize))(weapon);

    if (clip && size > 0)
        *clip = size;
}

void fill_reserve(int entity, uintptr_t client, uint64_t weapon)
{
    if (!(weapon & WEAPON_INDEX_MASK))
        return;

    const int maximum = ((max_ammo_t)game_offset(t7_addr::server::BG_GetAmmoPlayerMax))(client, weapon, 0);
    const int current = stock(client, weapon);

    if (maximum > current)
        add_ammo(entity, weapon, maximum - current);
}

const uint64_t* slot_options(uintptr_t client, uint64_t weapon)
{
    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
        if ((slot_weapon(client, i) & WEAPON_INDEX_MASK) == (weapon & WEAPON_INDEX_MASK))
            return (const uint64_t*)(client + CLIENT_WEAPON_SLOTS + WEAPON_SLOT_STRIDE * (size_t)i + WEAPON_SLOT_OPTIONS);

    return nullptr;
}

static const char* current_map()
{
    const char* const map = t7_dvar_text("mapname");

    return map ? map : "";
}

void learn_pap_camo(uintptr_t client)
{
    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
    {
        const uint64_t weapon = slot_weapon(client, i);

        if (!(weapon & WEAPON_INDEX_MASK) || !upgraded(weapon))
            continue;

        const uint64_t* const options = (const uint64_t*)(client + CLIENT_WEAPON_SLOTS + WEAPON_SLOT_STRIDE * (size_t)i + WEAPON_SLOT_OPTIONS);
        const int32_t camo = (int32_t)(options[0] & OPTIONS_CAMO_MASK);

        if (camo && (camo != g_pap_camo || strcmp(g_pap_camo_map, current_map())))
        {
            g_pap_camo = camo;
            str_copy(g_pap_camo_map, sizeof(g_pap_camo_map), current_map());
        }
    }
}

static int32_t pap_camo()
{
    int32_t camo = 0;

    if (g_pap_camo_map[0] && !strcmp(g_pap_camo_map, current_map()))
        return g_pap_camo;

    if (!t7_level_int(PAP_CAMO_FIELD, &camo) || camo <= 0)
        return PAP_CAMO_DEFAULT;

    int32_t variants = 0;

    t7_level_int(PAP_VARIANTS_FIELD, &variants);

    if (variants > 1)
    {
        uint32_t roll = 0;

        random_bytes(&roll, sizeof(roll));
        camo += (int32_t)(roll % (uint32_t)variants);
    }

    return camo;
}

bool give_with_options(int entity, uintptr_t client, uint64_t weapon, uint64_t first, uint64_t second)
{
    if (!((give_weapon_t)game_offset(t7_addr::server::G_GivePlayerWeapon))(player_entity(entity), client, weapon, first, second, 0))
        return false;

    ((init_ammo_t)game_offset(t7_addr::server::G_InitializeAmmo))(client, weapon);
    return true;
}

bool give_into_slot(int entity, uintptr_t client, uint64_t weapon)
{
    uint64_t first = 0;

    if (upgraded(weapon))
        first = (uint64_t)(uint8_t)pap_camo() | ((uint64_t)((entity + 1) & OPTIONS_OWNER_MASK) << OPTIONS_OWNER_SHIFT);

    if (!((give_weapon_t)game_offset(t7_addr::server::G_GivePlayerWeapon))(player_entity(entity), client, weapon, first, 0, 0))
        return false;

    ((init_ammo_t)game_offset(t7_addr::server::G_InitializeAmmo))(client, weapon);
    return true;
}

void switch_to(int entity, uintptr_t client, uint64_t weapon)
{
    const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);
    uint64_t value = weapon;

    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
        if ((slot_weapon(client, i) & WEAPON_INDEX_MASK) == (weapon & WEAPON_INDEX_MASK))
            value = slot_weapon(client, i);

    if (clients)
        ((send_command_t)game_offset(t7_addr::server::SV_GameSendServerCommand))(clients + SERVER_CLIENT_SIZE * (uintptr_t)entity, RELIABLE_COMMAND, "%c %ld", SWITCH_WEAPON_COMMAND, (long)value);
}
}
