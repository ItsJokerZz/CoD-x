#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
bool g_sustain = false;

static int32_t g_match_start = 0;
static int32_t g_match_time = 0;
static bool g_match_seen = false;
static void* ClientThink_real_s = nullptr;
static void* ClientSpawn_s = nullptr;

static void reset_cheats_for_new_match()
{
    const int32_t start = *(const int32_t*)game_offset(t7_addr::server::levelStartTime);
    const int32_t now = *(const int32_t*)game_offset(t7_addr::server::levelTime);
    const bool changed = !g_match_seen || start != g_match_start || now < g_match_time;

    g_match_start = start;
    g_match_time = now;

    if (!changed)
        return;

    const bool first = !g_match_seen;

    g_match_seen = true;
    g_reset_cheat_dvars = true;

    if (first)
        return;

    for (int entity = 0; entity < CLIENT_SLOTS; ++entity)
    {
        if (const uintptr_t client = entity_client(entity))
            *(uint32_t*)(client + CLIENT_OTHER_FLAGS) &= ~OTHER_FLAG_GOD;

        g_god_before[entity] = false;
        g_demigod[entity] = false;
        g_notarget[entity] = false;
        g_notarget_clear[entity] = false;
        g_kill_pending[entity] = false;
        g_move[entity] = MOVE_NORMAL;
        g_move_god[entity] = false;
    }
}

static void sustain_player(int entity, uintptr_t client)
{
    for (int i = 0; i < WEAPON_SLOT_COUNT; ++i)
    {
        const uint64_t weapon = slot_weapon(client, i);

        if (!gun_slot(weapon))
            continue;

        int32_t* const clip = clip_of(client, weapon);
        const int size = ((clip_size_t)game_offset(t7_addr::server::BG_GetClipSize))(weapon);

        if (clip && size > 0 && *clip < size)
            *clip = size;

        const int maximum = ((max_ammo_t)game_offset(t7_addr::server::BG_GetAmmoPlayerMax))(client, weapon, 0);
        const int current = stock(client, weapon);

        if (maximum > current)
            ((add_ammo_t)game_offset(t7_addr::server::Add_Ammo))(player_entity(entity), weapon, maximum - current, 0);
    }
}

void players_tick()
{
    const bool running = server_running();
    const bool cheats = cheats_on();

    if (!running || !cheats)
        g_sustain = false;

    if (!running && !t7_join_in_match())
        clear_move_mirror();

    for (int entity = 0; entity < CLIENT_SLOTS; ++entity)
        if (!running || !cheats || !entity_client(entity))
        {
            g_move[entity] = MOVE_NORMAL;

            const uintptr_t client = entity_client(entity);

            if (g_move_god[entity] && running && client)
                *(uint32_t*)(client + CLIENT_OTHER_FLAGS) &= ~OTHER_FLAG_GOD;

            g_move_god[entity] = false;

            if ((!running || !client) && entity < LOCAL_PLAYERS)
                cycle_clear(entity);
        }
}

static uint64_t ClientThink_real_d(HOOK_ARGS)
{
    const uintptr_t ent = (uintptr_t)a1;
    const uintptr_t first = game_offset(t7_addr::server::g_entities);
    const int entity = ent >= first ? (int)((ent - first) / ENTITY_SIZE) : -1;

    if (entity < 0 || entity >= CLIENT_SLOTS)
        return ((hook_passthrough_t)ClientThink_real_s)(HOOK_FORWARD);

    reset_cheats_for_new_match();
    send_message(entity);
    apply_notarget(entity);
    apply_kill(entity);
    send_move_state(entity);

    const uintptr_t client = entity_client(entity);

    if (!client || entity >= LOCAL_PLAYERS)
        return ((hook_passthrough_t)ClientThink_real_s)(HOOK_FORWARD);

    run_pending(entity, client);
    run_drop(entity, client);

    if (entity == 0)
        run_bots();

    const uint64_t result = ((hook_passthrough_t)ClientThink_real_s)(HOOK_FORWARD);

    track_weapon(entity, client);

    if (g_sustain)
        sustain_player(entity, client);

    return result;
}

static uint64_t ClientSpawn_d(HOOK_ARGS)
{
    const uintptr_t ent = (uintptr_t)a1;
    const uintptr_t first = game_offset(t7_addr::server::g_entities);
    const int entity = ent >= first ? (int)((ent - first) / ENTITY_SIZE) : -1;

    if (entity >= 0 && entity < CLIENT_SLOTS)
    {
        const uintptr_t client = entity_client(entity);

        if (client && g_move_god[entity] && !g_god_before[entity])
            *(uint32_t*)(client + CLIENT_OTHER_FLAGS) &= ~OTHER_FLAG_GOD;

        g_move[entity] = MOVE_NORMAL;
        g_move_god[entity] = false;

        if (entity < LOCAL_PLAYERS)
            cycle_clear(entity);

        if (entity == 0)
            g_sustain = false;
    }

    return ((hook_passthrough_t)ClientSpawn_s)(HOOK_FORWARD);
}

bool think_install()
{
    return HOOK(ClientThink_real, game_offset(t7_addr::server::ClientThink_real)) && HOOK(ClientSpawn, game_offset(t7_addr::server::ClientSpawn));
}
}
