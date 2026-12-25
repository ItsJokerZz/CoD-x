#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
static constexpr char DEFAULT_WEAPON[] = "defaultweapon";
static constexpr char BASE_WEAPON[] = "baseweapon";
static constexpr uintptr_t SERVER_CLIENT_CMD = 0x5050;
static constexpr uintptr_t CMD_WEAPON = 0x20;
static constexpr const char* MELEE_PARTS[] = { "melee_", "bowie", "sickle", "spork", "galvaknuckles", "one_inch_punch", "tazer_knuckles", "knife_zm", "zombie_knuckle" };
static constexpr const char* WONDER_PARTS[] = { "ray_gun", "raygun", "thundergun", "tesla", "staff_", "idgun", "microwavegun", "shrink_ray", "blundergat", "sliquifier",
    "black_hole", "annihilator", "dragon_gauntlet", "skull_gun", "slipgun", "elemental_bow", "hero_", "wonder", "shrinkray", "freezegun", "paralyzer", "jetgun" };

cycle_t g_cycle[LOCAL_PLAYERS] = {};

static uint64_t g_last_weapon[LOCAL_PLAYERS] = {};

int cycle_find(int entity, uint64_t weapon)
{
    const cycle_t& c = g_cycle[entity];
    const uint16_t index = (uint16_t)(weapon & WEAPON_INDEX_MASK);

    for (int i = 0; i < c.count; ++i)
        if (c.list[i] == index)
            return i;

    return -1;
}

void cycle_add(int entity, uint64_t weapon)
{
    cycle_t& c = g_cycle[entity];

    if (c.count < CYCLE_MAX && cycle_find(entity, weapon) < 0)
        c.list[c.count++] = (uint16_t)(weapon & WEAPON_INDEX_MASK);
}

void cycle_clear(int entity)
{
    memset(&g_cycle[entity], 0, sizeof(g_cycle[entity]));
}

static void park(int entity, uintptr_t client, uint64_t weapon)
{
    cycle_t& c = g_cycle[entity];
    const uint32_t index = (uint32_t)(weapon & WEAPON_INDEX_MASK);
    int32_t* const clip = clip_of(client, weapon);

    c.saved[index] = true;
    c.clip[index] = clip ? *clip : 0;
    c.stock[index] = stock(client, weapon);

    const uint64_t* const options = slot_options(client, weapon);

    c.options[index][0] = options ? options[0] : 0;
    c.options[index][1] = options ? options[1] : 0;
    take_weapon(client, weapon);
}

static bool unpark(int entity, uintptr_t client, uint64_t weapon)
{
    cycle_t& c = g_cycle[entity];
    const uint32_t index = (uint32_t)(weapon & WEAPON_INDEX_MASK);

    if (holds(client, weapon))
        return true;

    const bool given = c.saved[index] && (c.options[index][0] || c.options[index][1])
        ? give_with_options(entity, client, weapon, c.options[index][0], c.options[index][1])
        : give_into_slot(entity, client, weapon);

    if (!given)
        return false;

    if (!c.saved[index])
    {
        fill_clip(client, weapon);
        fill_reserve(entity, client, weapon);
        return true;
    }

    int32_t* const clip = clip_of(client, weapon);

    if (clip)
        *clip = c.clip[index];

    add_ammo(entity, weapon, c.stock[index] - stock(client, weapon));
    return true;
}

void cycle_start(int entity, uintptr_t client)
{
    cycle_t& c = g_cycle[entity];

    if (c.count < 2)
        return;

    const uint64_t current = *(const uint64_t*)(client + PS_WEAPON);
    const uint64_t fallback = weapon_named(DEFAULT_WEAPON);
    const int start = (fallback & WEAPON_INDEX_MASK) ? cycle_find(entity, fallback) : -1;
    const int at = cycle_find(entity, current);

    c.cursor = start >= 0 ? start : (at >= 0 ? at : 0);

    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
    {
        const uint64_t weapon = slot_weapon(client, i);

        if ((weapon & WEAPON_INDEX_MASK) && primary(weapon) && cycle_find(entity, weapon) != c.cursor)
            park(entity, client, weapon);
    }

    unpark(entity, client, c.list[c.cursor]);
    unpark(entity, client, c.list[(c.cursor + 1) % c.count]);
    g_last_weapon[entity] = c.list[c.cursor];

    if (start >= 0)
        switch_to(entity, client, c.list[c.cursor]);
}

static void take_into_order(cycle_t& c, int i, uint16_t* ordered, bool* used, int& count)
{
    if (used[i])
        return;

    used[i] = true;
    ordered[count++] = c.list[i];

    char base[WEAPON_NAME_SIZE];

    stock_name(c.list[i], base, sizeof(base));

    for (int j = 0; j < c.count; ++j)
    {
        if (used[j] || !upgraded(c.list[j]))
            continue;

        char other[WEAPON_NAME_SIZE];

        stock_name(c.list[j], other, sizeof(other));

        if (!strcasecmp(base, other))
        {
            used[j] = true;
            ordered[count++] = c.list[j];
        }
    }
}

static int weapon_group(uint16_t index)
{
    const char* const name = weapon_name(index);

    if (!name)
        return 0;

    for (const char* const part : WONDER_PARTS)
        if (strstr(name, part))
            return 2;

    for (const char* const part : MELEE_PARTS)
        if (strstr(name, part))
            return 1;

    return 0;
}

void cycle_order(int entity)
{
    cycle_t& c = g_cycle[entity];
    static uint16_t ordered[CYCLE_MAX];
    static bool used[CYCLE_MAX];
    int count = 0;

    memset(used, 0, sizeof(used));

    const uint64_t fallback = weapon_named(DEFAULT_WEAPON);

    if ((fallback & WEAPON_INDEX_MASK) && cycle_find(entity, fallback) < 0 && c.count < CYCLE_MAX)
        c.list[c.count++] = (uint16_t)(fallback & WEAPON_INDEX_MASK);

    const int first = (fallback & WEAPON_INDEX_MASK) ? cycle_find(entity, fallback) : -1;

    if (first >= 0)
        take_into_order(c, first, ordered, used, count);

    const uint64_t base = weapon_named(BASE_WEAPON);

    if ((base & WEAPON_INDEX_MASK) && (base & WEAPON_INDEX_MASK) != (fallback & WEAPON_INDEX_MASK) && cycle_find(entity, base) < 0 && c.count < CYCLE_MAX)
        c.list[c.count++] = (uint16_t)(base & WEAPON_INDEX_MASK);

    const int second = (base & WEAPON_INDEX_MASK) ? cycle_find(entity, base) : -1;

    if (second >= 0 && !used[second])
        take_into_order(c, second, ordered, used, count);

    for (int group = 0; group < 3; ++group)
    {
        for (int i = 0; i < c.count; ++i)
            if (!used[i] && weapon_group(c.list[i]) == group && !upgraded(c.list[i]))
                take_into_order(c, i, ordered, used, count);

        for (int i = 0; i < c.count; ++i)
            if (!used[i] && weapon_group(c.list[i]) == group)
                take_into_order(c, i, ordered, used, count);
    }

    for (int i = 0; i < c.count; ++i)
        if (!used[i])
            take_into_order(c, i, ordered, used, count);

    memcpy(c.list, ordered, sizeof(c.list[0]) * (size_t)count);
}

void cycle_remove(int entity, int at)
{
    cycle_t& c = g_cycle[entity];

    if (at < 0 || at >= c.count)
        return;

    memmove(&c.list[at], &c.list[at + 1], sizeof(c.list[0]) * (size_t)(c.count - at - 1));
    --c.count;

    if (c.cursor > at)
        --c.cursor;

    c.cursor = c.count ? c.cursor % c.count : 0;
}

static void rotate(int entity, uintptr_t client, uint64_t left, uint64_t now)
{
    cycle_t& c = g_cycle[entity];

    if (c.count < 2 || !(now & WEAPON_INDEX_MASK) || (left & WEAPON_INDEX_MASK) == (now & WEAPON_INDEX_MASK))
        return;

    int at = cycle_find(entity, now);

    if (at < 0)
    {
        if (!primary(now) || c.count >= CYCLE_MAX)
            return;

        at = (c.cursor + 1) % (c.count + 1);
        memmove(&c.list[at + 1], &c.list[at], sizeof(c.list[0]) * (size_t)(c.count - at));
        c.list[at] = (uint16_t)(now & WEAPON_INDEX_MASK);
        ++c.count;
    }

    learn_pap_camo(client);
    c.cursor = at;

    int next = (c.cursor + 1) % c.count;

    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
    {
        const uint64_t held = slot_weapon(client, i);
        const int held_at = (held & WEAPON_INDEX_MASK) ? cycle_find(entity, held) : -1;

        if (held_at >= 0 && held_at != c.cursor && held_at != next)
            park(entity, client, held);
    }

    for (int tries = 0; tries < c.count && c.count >= 2; ++tries)
    {
        if (unpark(entity, client, c.list[next]))
            break;

        log_warning("give", "Couldn't give %s back to player %d.", weapon_name(c.list[next]), entity + 1);
        cycle_remove(entity, next);
        c.cursor = cycle_find(entity, now) >= 0 ? cycle_find(entity, now) : 0;
        next = c.count ? (c.cursor + 1) % c.count : 0;
    }
}

static uint64_t wanted_weapon(int entity)
{
    const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);

    return clients ? *(const uint64_t*)(clients + SERVER_CLIENT_SIZE * (uintptr_t)entity + SERVER_CLIENT_CMD + CMD_WEAPON) : 0;
}

void track_weapon(int entity, uintptr_t client)
{
    const uint64_t now = *(const uint64_t*)(client + PS_WEAPON);
    const uint64_t wanted = wanted_weapon(entity);
    uint64_t target = 0;

    if ((wanted & WEAPON_INDEX_MASK) && cycle_find(entity, wanted) >= 0 && holds(client, wanted))
        target = wanted;
    else if ((now & WEAPON_INDEX_MASK) && holds(client, now))
        target = now;

    if (!(target & WEAPON_INDEX_MASK) || (target & WEAPON_INDEX_MASK) == (g_last_weapon[entity] & WEAPON_INDEX_MASK))
        return;

    rotate(entity, client, g_last_weapon[entity], target);
    g_last_weapon[entity] = target;
}
}
