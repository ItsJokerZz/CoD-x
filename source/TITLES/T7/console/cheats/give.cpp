#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
using update_weapons_t = void (*)(uintptr_t);
using take_weapon_t = void (*)(uintptr_t, uint64_t, uint32_t);
using drop_weapon_t = uintptr_t (*)(uintptr_t, uint64_t, uint32_t);

static constexpr char DEFAULT_WEAPON[] = "defaultweapon";
static constexpr char DUAL_OPTIC[] = "dualoptic_";
static constexpr const char* HANDS_WEAPONS[] = { "bare_hands", "zombie_fists", "defaultweapon" };
static constexpr size_t PS_WEAPON_PENDING = 93008;

pending_t g_pending[LOCAL_PLAYERS] = {};
volatile bool g_pending_ready[LOCAL_PLAYERS] = {};
volatile int g_drop_ready[LOCAL_PLAYERS] = {};

void take_weapon(uintptr_t client, uint64_t weapon)
{
    ((take_weapon_t)game_offset(t7_addr::server::BG_TakePlayerWeapon))(client, weapon, 0);
}

static void update_weapons(int entity)
{
    ((update_weapons_t)game_offset(t7_addr::server::G_UpdatePlayerWeapons))(player_entity(entity));
}

static void give_weapons(int entity, uintptr_t client)
{
    const uint32_t count = *(const uint32_t*)game_offset(t7_addr::server::bg_weaponCount);
    int others = 0;

    learn_pap_camo(client);

    const uint64_t hand = *(const uint64_t*)(client + PS_WEAPON);
    const uint64_t fallback = weapon_named(DEFAULT_WEAPON);

    if ((hand & WEAPON_INDEX_MASK) && (hand & WEAPON_INDEX_MASK) != (fallback & WEAPON_INDEX_MASK) && holds(client, hand))
        take_weapon(client, hand);

    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
        if ((slot_weapon(client, i) & WEAPON_INDEX_MASK) && primary(slot_weapon(client, i)))
            cycle_add(entity, slot_weapon(client, i));

    for (uint32_t index = 1; index <= count; ++index)
    {
        if (inventory_type(index) == INVENTORY_ITEM || !player_can_have(index) || !can_have(weapon_name(index)) || specialist(index) || !strncmp(weapon_name(index), DUAL_OPTIC, sizeof(DUAL_OPTIC) - 1))
            continue;

        if (primary(index))
        {
            cycle_add(entity, index);
            continue;
        }

        if (!holds(client, index) && give_into_slot(entity, client, index))
        {
            fill_clip(client, index);
            ++others;
        }
    }

    cycle_order(entity);
    cycle_start(entity, client);
    log_info("give", "Player %d got %d guns and %d other items.", entity + 1, g_cycle[entity].count, others);
}

static uint64_t hands_weapon()
{
    for (const char* const name : HANDS_WEAPONS)
    {
        const uint64_t weapon = weapon_named(name);

        if (weapon & WEAPON_INDEX_MASK)
            return weapon;
    }

    return 0;
}

static void give_hands(int entity, uintptr_t client)
{
    const uint64_t hands = hands_weapon();

    if (!(hands & WEAPON_INDEX_MASK))
        return;

    if (!holds(client, hands) && !give_into_slot(entity, client, hands))
        return;

    *(uint64_t*)(client + PS_WEAPON) = hands;
    update_weapons(entity);
    switch_to(entity, client, hands);
}

static void drop_hands(int entity, uintptr_t client, uint64_t kept)
{
    const uint64_t hands = hands_weapon();

    if (!(hands & WEAPON_INDEX_MASK) || (hands & WEAPON_INDEX_MASK) == (kept & WEAPON_INDEX_MASK) || !holds(client, hands))
        return;

    take_weapon(client, hands);
    update_weapons(entity);
}

static void give_weapon(int entity, uintptr_t client, const char* name)
{
    const uint64_t weapon = weapon_named(name);

    if (!(weapon & WEAPON_INDEX_MASK))
    {
        log_info("give", "Unknown weapon '%s'.", name);
        return;
    }

    if (g_cycle[entity].count >= 2 && primary(weapon))
    {
        cycle_add(entity, weapon);
        return;
    }

    if (!holds(client, weapon))
    {
        if (!give_into_slot(entity, client, weapon))
            return;

        fill_clip(client, weapon);
        fill_reserve(entity, client, weapon);
    }

    if (primary(weapon))
    {
        drop_hands(entity, client, weapon);
        switch_to(entity, client, weapon);
    }
}

static void switch_to_any(int entity, uintptr_t client)
{
    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
    {
        const uint64_t weapon = slot_weapon(client, i);

        if ((weapon & WEAPON_INDEX_MASK) && primary(weapon))
        {
            switch_to(entity, client, weapon);
            return;
        }
    }

    *(uint64_t*)(client + PS_WEAPON) = 0;
    *(uint64_t*)(client + PS_WEAPON_PENDING) = 0;
    update_weapons(entity);
    give_hands(entity, client);
}

static void run_give(int entity, uintptr_t client, const char* name, int amount)
{
    const bool all = !strcasecmp(name, "all");

    if (all || !strncasecmp(name, "health", 6))
    {
        int32_t* const health = health_of(entity);

        const int32_t maximum = *(const int32_t*)(player_entity(entity) + ENTITY_MAX_HEALTH);

        if (amount)
            *health += amount;
        else
            *health = maximum > 0 ? maximum : *health;

        if (!all)
            return;
    }

    if (all)
        give_weapons(entity, client);

    if (all || !strncasecmp(name, "ammo", 4))
    {
        if (amount)
            add_ammo(entity, *(const uint64_t*)(client + PS_WEAPON), amount);
        else
            for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
                if (gun_slot(slot_weapon(client, i)))
                {
                    fill_clip(client, slot_weapon(client, i));
                    fill_reserve(entity, client, slot_weapon(client, i));
                }

        return;
    }

    if (!strncasecmp(name, "allammo", 7))
    {
        if (amount)
            for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
                if (gun_slot(slot_weapon(client, i)))
                    add_ammo(entity, slot_weapon(client, i), amount);

        return;
    }

    give_weapon(entity, client, name);
}

static void run_take(int entity, uintptr_t client, const char* name, int amount)
{
    const bool all = !strcasecmp(name, "all");

    if (!name[0])
    {
        const uint64_t hand = *(const uint64_t*)(client + PS_WEAPON);

        if (!(hand & WEAPON_INDEX_MASK) || !holds(client, hand))
        {
            log_info("take", "Player %d holds no weapon.", entity + 1);
            return;
        }

        take_weapon(client, hand);
        update_weapons(entity);

        const int at = cycle_find(entity, hand);

        if (at >= 0)
            cycle_remove(entity, at);

        switch_to_any(entity, client);
        log_info("take", "Took %s from player %d.", weapon_name(hand), entity + 1);
        return;
    }

    if (all || !strncasecmp(name, "health", 6))
    {
        int32_t* const health = health_of(entity);

        *health = amount && *health - amount >= 1 ? *health - amount : 1;

        if (!all)
            return;
    }

    if (all || !strcasecmp(name, "weapons"))
    {
        *(uint64_t*)(client + PS_WEAPON) = 0;
        *(uint64_t*)(client + PS_WEAPON_PENDING) = 0;

        for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
        {
            const uint64_t weapon = slot_weapon(client, i);

            if ((weapon & WEAPON_INDEX_MASK) && !specialist(weapon))
            {
                take_weapon(client, weapon);
                update_weapons(entity);
            }
        }

        cycle_clear(entity);
        give_hands(entity, client);

        if (!all)
            return;
    }

    if (all || !strncasecmp(name, "ammo", 4))
    {
        if (amount)
            remove_ammo(entity, client, *(const uint64_t*)(client + PS_WEAPON), amount);
        else
            for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
            {
                const uint64_t weapon = slot_weapon(client, i);

                if (!(weapon & WEAPON_INDEX_MASK))
                    continue;

                add_ammo(entity, weapon, -stock(client, weapon));

                int32_t* const clip = clip_of(client, weapon);

                if (clip)
                    *clip = 0;
            }

        if (!all)
            return;
    }

    if (!strncasecmp(name, "allammo", 7) || all)
    {
        if (amount)
            for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
                remove_ammo(entity, client, slot_weapon(client, i), amount);

        return;
    }

    const uint64_t weapon = weapon_named(name);

    if (!(weapon & WEAPON_INDEX_MASK))
    {
        log_info("take", "Unknown weapon '%s'.", name);
        return;
    }

    const int at = cycle_find(entity, weapon);

    if (at >= 0)
    {
        cycle_t& c = g_cycle[entity];

        memmove(&c.list[at], &c.list[at + 1], sizeof(c.list[0]) * (size_t)(c.count - at - 1));
        --c.count;
        c.cursor = c.count ? c.cursor % c.count : 0;
    }

    const bool in_hand = (*(const uint64_t*)(client + PS_WEAPON) & WEAPON_INDEX_MASK) == (weapon & WEAPON_INDEX_MASK);

    if (holds(client, weapon))
    {
        take_weapon(client, weapon);
        update_weapons(entity);
    }

    if (in_hand)
        switch_to_any(entity, client);
}

void run_pending(int entity, uintptr_t client)
{
    if (!g_pending_ready[entity])
        return;

    const console_reply_t reply;

    if (g_pending[entity].give)
        run_give(entity, client, g_pending[entity].name, g_pending[entity].amount);
    else
        run_take(entity, client, g_pending[entity].name, g_pending[entity].amount);

    __sync_synchronize();
    g_pending_ready[entity] = false;
}

static void drop_one(int entity, uintptr_t client, uint64_t weapon)
{
    const uint32_t tag = *(const uint32_t*)game_offset(t7_addr::server::scrConstDefaultTag);
    ((drop_weapon_t)game_offset(t7_addr::server::Drop_Weapon))(player_entity(entity), weapon, tag);

    if (holds(client, weapon))
    {
        take_weapon(client, weapon);
        update_weapons(entity);
    }

    const int at = cycle_find(entity, weapon);

    if (at >= 0)
        cycle_remove(entity, at);
}

void run_drop(int entity, uintptr_t client)
{
    const int mode = g_drop_ready[entity];

    if (!mode)
        return;

    const console_reply_t reply;
    const uint64_t hands = hands_weapon();

    if (mode == DROP_ALL)
    {
        int dropped = 0;

        for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
        {
            const uint64_t weapon = slot_weapon(client, i);

            if (!(weapon & WEAPON_INDEX_MASK) || !primary(weapon) || specialist(weapon) || (weapon & WEAPON_INDEX_MASK) == (hands & WEAPON_INDEX_MASK))
                continue;

            drop_one(entity, client, weapon);
            ++dropped;
        }

        cycle_clear(entity);
        switch_to_any(entity, client);
        log_info("drop", "Player %d dropped %d weapons.", entity + 1, dropped);
    }
    else
    {
        const uint64_t weapon = *(const uint64_t*)(client + PS_WEAPON);

        if ((weapon & WEAPON_INDEX_MASK) && holds(client, weapon) && (weapon & WEAPON_INDEX_MASK) != (hands & WEAPON_INDEX_MASK))
        {
            drop_one(entity, client, weapon);
            switch_to_any(entity, client);
            log_info("drop", "Player %d dropped %s.", entity + 1, weapon_name(weapon));
        }
        else
            log_info("drop", "Player %d holds no weapon.", entity + 1);
    }

    __sync_synchronize();
    g_drop_ready[entity] = 0;
}
}
