#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
using g_damage_t = void (*)(uintptr_t, uintptr_t, uintptr_t, const float*, const float*, int64_t, double, int32_t, int32_t, uint64_t, uint32_t, void*, uint32_t, int32_t, int32_t, int16_t, int32_t, void*);
using get_entity_num_t = int32_t (*)(uint32_t, uint32_t);

static constexpr char IGNORE_FIELD[] = "ignoreme";
static constexpr char LAUGH_SOUND[] = "zmb_laugh_child";
static constexpr char OOB_FIELD[] = "out_of_bounds";
static constexpr int32_t MOD_SUICIDE = 14;
static constexpr int32_t KILL_DAMAGE = 100000;
static constexpr uintptr_t VALUE_TYPE = 8;
static constexpr int32_t VALUE_OBJECT = 1;
static constexpr int32_t VALUE_STRING = 2;
static constexpr uint64_t STRING_ENTRY = 28;
static constexpr uint64_t STRING_TEXT = 4;

bool g_move_god[CLIENT_SLOTS] = {};
bool g_god_before[CLIENT_SLOTS] = {};
bool g_demigod[CLIENT_SLOTS] = {};
bool g_notarget[CLIENT_SLOTS] = {};
bool g_notarget_clear[CLIENT_SLOTS] = {};
bool g_kill_pending[CLIENT_SLOTS] = {};

static bool g_killing = false;
static void* G_Damage_s = nullptr;
static void* player_die_s = nullptr;
static void* ScrCmd_DoDamage_s = nullptr;
static void* PlayerCmd_PlayLocalSound_s = nullptr;
static void* PlayerCmd_Suicide_s = nullptr;
static void* GScr_CodeSetPlayerStateClientField_s = nullptr;
static void* PlayerCmd_FinishPlayerDamage_s = nullptr;

static bool shielded(int entity)
{
    if (entity < 0 || entity >= CLIENT_SLOTS)
        return false;

    if (g_move[entity] != MOVE_NORMAL)
        return true;

    const uintptr_t client = entity_client(entity);

    return client && (*(const uint32_t*)(client + CLIENT_OTHER_FLAGS) & OTHER_FLAG_GOD);
}

void apply_notarget(int entity)
{
    if (g_notarget[entity])
        t7_player_int_field(entity, IGNORE_FIELD, 1);
    else if (g_notarget_clear[entity] && t7_player_int_field(entity, IGNORE_FIELD, 0))
        g_notarget_clear[entity] = false;
}

void apply_kill(int entity)
{
    if (!g_kill_pending[entity])
        return;

    g_kill_pending[entity] = false;

    const uintptr_t self = player_entity(entity);
    static const float none[3] = {};

    if (!self || *health_of(entity) <= 0)
        return;

    const uintptr_t client = entity_client(entity);
    const bool had_god = client && (*(const uint32_t*)(client + CLIENT_OTHER_FLAGS) & OTHER_FLAG_GOD);

    if (client)
        *(uint32_t*)(client + CLIENT_OTHER_FLAGS) &= ~OTHER_FLAG_GOD;

    g_god_before[entity] = false;
    g_demigod[entity] = false;

    if (had_god)
        game_message(entity, "god", "godmode OFF");

    const int32_t damage = *health_of(entity) + KILL_DAMAGE;

    g_killing = true;
    ((g_damage_t)game_offset(t7_addr::server::G_Damage))(self, self, self, none, none, damage, (double)damage, 0, MOD_SUICIDE, 0, 0, nullptr, 0, 0, 0, 0, 0, nullptr);
    g_killing = false;
}

static uint64_t G_Damage_d(HOOK_ARGS)
{
    const uintptr_t target = (uintptr_t)a1;

    if (target && readable(target, sizeof(int32_t)) && shielded(*(const int32_t*)target) && !g_killing)
        return 0;

    const int32_t entity = target && readable(target, sizeof(int32_t)) ? *(const int32_t*)target : -1;

    if (!g_killing && entity >= 0 && entity < CLIENT_SLOTS && g_demigod[entity])
    {
        const int32_t health = *health_of(entity);

        if ((int64_t)a6 >= health)
        {
            if (health <= 1)
                return 0;

            a6 = (uint64_t)(int64_t)(health - 1);
            x0 = (double)(int64_t)a6;
        }
    }

    return ((hook_passthrough_t)G_Damage_s)(HOOK_FORWARD);
}

static uint64_t player_die_d(HOOK_ARGS)
{
    const uintptr_t target = (uintptr_t)a1;

    if (!target || !readable(target, ENTITY_MAX_HEALTH + sizeof(int32_t)))
        return ((hook_passthrough_t)player_die_s)(HOOK_FORWARD);

    const int32_t entity = *(const int32_t*)target;

    if (g_killing)
        return ((hook_passthrough_t)player_die_s)(HOOK_FORWARD);

    if (!shielded(entity) && entity >= 0 && entity < CLIENT_SLOTS && g_demigod[entity])
    {
        *(int32_t*)(target + ENTITY_HEALTH) = 1;
        return 0;
    }

    if (!shielded(entity))
        return ((hook_passthrough_t)player_die_s)(HOOK_FORWARD);

    const int32_t maximum = *(const int32_t*)(target + ENTITY_MAX_HEALTH);

    *(int32_t*)(target + ENTITY_HEALTH) = maximum > 0 ? maximum : 100;

    return 0;
}

static uint64_t ScrCmd_DoDamage_d(HOOK_ARGS)
{
    if ((uint16_t)a3 == 0 && shielded((int)(int32_t)a2))
        return 0;

    return ((hook_passthrough_t)ScrCmd_DoDamage_s)(HOOK_FORWARD);
}

static const char* script_string(uint32_t param, size_t size)
{
    const uintptr_t vm = game_offset(t7_addr::server::scrVmPub);

    if (*(const uint32_t*)(vm + VM_PARAMS) <= param)
        return nullptr;

    const uintptr_t value = *(const uintptr_t*)(vm + VM_TOP) - VALUE_SIZE * param;

    if (!readable(value, VALUE_TYPE + sizeof(int32_t)) || *(const int32_t*)(value + VALUE_TYPE) != VALUE_STRING)
        return nullptr;

    const uintptr_t table = *(const uintptr_t*)game_offset(t7_addr::server::scrStringTable);
    const uint32_t index = *(const uint32_t*)value;

    if (!table || !index)
        return nullptr;

    const char* const text = (const char*)(table + STRING_ENTRY * index + STRING_TEXT);

    return readable((uintptr_t)text, size) ? text : nullptr;
}

static uint64_t PlayerCmd_PlayLocalSound_d(HOOK_ARGS)
{
    if ((uint16_t)a3 == 0 && shielded((int)(int32_t)a2))
    {
        const char* const sound = script_string(0, sizeof(LAUGH_SOUND));

        if (sound && !strcmp(sound, LAUGH_SOUND))
            return 0;
    }

    return ((hook_passthrough_t)PlayerCmd_PlayLocalSound_s)(HOOK_FORWARD);
}

static bool script_param_is_object(uint32_t param)
{
    const uintptr_t vm = game_offset(t7_addr::server::scrVmPub);

    if (*(const uint32_t*)(vm + VM_PARAMS) <= param)
        return false;

    const uintptr_t value = *(const uintptr_t*)(vm + VM_TOP) - VALUE_SIZE * param;

    return readable(value, VALUE_TYPE + sizeof(int32_t)) && *(const int32_t*)(value + VALUE_TYPE) == VALUE_OBJECT;
}

static uint64_t GScr_CodeSetPlayerStateClientField_d(HOOK_ARGS)
{
    const char* const field = script_param_is_object(0) ? script_string(1, sizeof(OOB_FIELD)) : nullptr;

    if (field && !strcmp(field, OOB_FIELD))
    {
        const int32_t entity = ((get_entity_num_t)game_offset(t7_addr::server::Scr_GetEntityNum))(0, 0);

        if (shielded(entity) || (server_running() && cheats_on()))
            return 0;
    }

    return ((hook_passthrough_t)GScr_CodeSetPlayerStateClientField_s)(HOOK_FORWARD);
}

static uint64_t PlayerCmd_FinishPlayerDamage_d(HOOK_ARGS)
{
    if ((uint16_t)a3 == 0 && shielded((int)(int32_t)a2))
        return 0;

    return ((hook_passthrough_t)PlayerCmd_FinishPlayerDamage_s)(HOOK_FORWARD);
}

static uint64_t PlayerCmd_Suicide_d(HOOK_ARGS)
{
    if ((uint16_t)a3 == 0 && shielded((int)(int32_t)a2))
        return 0;

    return ((hook_passthrough_t)PlayerCmd_Suicide_s)(HOOK_FORWARD);
}

bool damage_install()
{
    return HOOK(G_Damage, game_offset(t7_addr::server::G_Damage)) && HOOK(player_die, game_offset(t7_addr::server::player_die)) &&
        HOOK(ScrCmd_DoDamage, game_offset(t7_addr::server::ScrCmd_DoDamage)) &&
        HOOK(PlayerCmd_PlayLocalSound, game_offset(t7_addr::server::PlayerCmd_PlayLocalSound)) && HOOK(PlayerCmd_Suicide, game_offset(t7_addr::server::PlayerCmd_Suicide)) &&
        HOOK(GScr_CodeSetPlayerStateClientField, game_offset(t7_addr::server::GScr_CodeSetPlayerStateClientField)) &&
        HOOK(PlayerCmd_FinishPlayerDamage, game_offset(t7_addr::server::PlayerCmd_FinishPlayerDamage));
}
}
