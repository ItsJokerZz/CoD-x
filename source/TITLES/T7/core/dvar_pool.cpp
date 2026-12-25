#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr int32_t DVAR_LIMIT = 4096;
static constexpr int POOL_SIZE = 4096;
static constexpr uint32_t BUCKET_MASK = 0x3FF;
static constexpr size_t STRING_ENTRY = 28;
static constexpr size_t STRING_TEXT = 4;
static constexpr int YIELD_EVERY = 16;

static constexpr size_t FIELD_HASH = 0x00;
static constexpr size_t FIELD_DESCRIPTION = 0x08;
static constexpr size_t FIELD_RESET_SLOT = 0x50;
static constexpr size_t FIELD_LATCHED_SLOT = 0x38;
static constexpr size_t FIELD_MODIFIED = 0x18;
static constexpr size_t FIELD_DOMAIN_LOW = 0x68;
static constexpr size_t FIELD_DOMAIN_HIGH = 0x70;

struct dvar_value_t
{
    uint64_t words[3];
};

struct dvar_limits_t
{
    uint64_t low;
    uint64_t high;
};

struct alignas(16) pool_dvar_t
{
    uint8_t bytes[T7_DVAR_SIZE];
};

using variant_register_t = uintptr_t (*)(uint32_t, const char*, int32_t, uint32_t, dvar_limits_t, dvar_value_t, const char*, bool);
using sl_string_t = uint32_t (*)(const char*, uint32_t, uint32_t);

static void* Dvar_SetByName_s = nullptr;
static void* Dvar_RegisterVariant_s = nullptr;
static uintptr_t g_base = 0;
static pool_dvar_t g_pool[POOL_SIZE];
static volatile int32_t g_pool_used = 0;
static volatile bool g_pool_full_reported = false;

static int32_t dvar_count()
{
    return *(const int32_t*)(g_base + t7_addr::console::g_dvarCount);
}

static uintptr_t* bucket_of(uint32_t hash)
{
    return (uintptr_t*)(g_base + t7_addr::console::dvarHashTable) + (hash & BUCKET_MASK);
}

static uintptr_t chain_find(uint32_t hash)
{
    for (uintptr_t dvar = *bucket_of(hash); dvar; dvar = *(const uintptr_t*)(dvar + T7_DVAR_NEXT))
        if (*(const uint32_t*)(dvar + FIELD_HASH) == hash)
            return dvar;

    return 0;
}

static void writer_lock()
{
    volatile int32_t* const readers = (volatile int32_t*)(g_base + t7_addr::console::dvarReaders);
    volatile int32_t* const writer = (volatile int32_t*)(g_base + t7_addr::console::dvarWriter);
    uint32_t spins = 1;

    while (true)
    {
        if (!*readers)
        {
            if (!__sync_fetch_and_add(writer, 1) && !*readers)
                return;

            __sync_fetch_and_sub(writer, 1);
        }

        if ((spins++ % YIELD_EVERY) == 0)
            scePthreadYield();
    }
}

static void writer_unlock()
{
    __sync_fetch_and_sub((volatile int32_t*)(g_base + t7_addr::console::dvarWriter), 1);
}

static uint64_t game_string(const char* text)
{
    const uint32_t id = ((sl_string_t)(g_base + t7_addr::console::SL_GetStringOfSize))(text, 0, (uint32_t)strlen(text) + 1);

    if (!id)
        return 0;

    return *(const uint64_t*)(g_base + t7_addr::console::scrStringBase) + (uint64_t)id * STRING_ENTRY + STRING_TEXT;
}

static void put_value(uint8_t* dvar, size_t at, int32_t type, const dvar_value_t& value)
{
    switch (type)
    {
        case T7_DVAR_VEC2:
            memcpy(dvar + at, &value.words[0], sizeof(uint64_t));
            break;
        case T7_DVAR_VEC3:
        case T7_DVAR_LINEAR_COLOR:
        case T7_DVAR_COLOR_XYZ:
        case T7_DVAR_COLOR_LAB:
            memcpy(dvar + at, &value.words[0], sizeof(uint64_t));
            memcpy(dvar + at + sizeof(uint64_t), &value.words[1], sizeof(uint32_t));
            break;
        case T7_DVAR_VEC4:
            memcpy(dvar + at, value.words, sizeof(uint64_t) * 2);
            break;
        default:
            memcpy(dvar + at, value.words, sizeof(value.words));
            break;
    }
}

static uintptr_t pool_create(uint32_t hash, int32_t type, uint32_t flags, dvar_limits_t limits, dvar_value_t value, const char* description)
{
    writer_lock();

    if (const uintptr_t raced = chain_find(hash))
    {
        writer_unlock();
        return raced;
    }

    if (g_pool_used >= POOL_SIZE)
    {
        writer_unlock();
        return 0;
    }

    uint8_t* const dvar = g_pool[g_pool_used].bytes;
    memset(dvar, 0, T7_DVAR_SIZE);

    if (type == T7_DVAR_STRING)
    {
        const uint64_t text = game_string(value.words[0] ? (const char*)value.words[0] : "");
        value.words[0] = text;
        value.words[1] = 0;
        value.words[2] = 0;
        memcpy(dvar + T7_DVAR_CURRENT, &text, sizeof(text));
        memcpy(dvar + FIELD_LATCHED_SLOT, &text, sizeof(text));
        memcpy(dvar + FIELD_RESET_SLOT, &text, sizeof(text));
    }
    else
    {
        put_value(dvar, T7_DVAR_CURRENT, type, value);
        put_value(dvar, FIELD_LATCHED_SLOT, type, value);
        put_value(dvar, FIELD_RESET_SLOT, type, value);
    }

    *(uint32_t*)(dvar + FIELD_HASH) = hash;
    *(int32_t*)(dvar + T7_DVAR_TYPE) = type;
    *(uint32_t*)(dvar + T7_DVAR_FLAGS) = flags;
    dvar[FIELD_MODIFIED] = 0;
    *(uint64_t*)(dvar + FIELD_DOMAIN_LOW) = limits.low;
    *(uint64_t*)(dvar + FIELD_DOMAIN_HIGH) = limits.high;
    *(const char**)(dvar + FIELD_DESCRIPTION) = description;

    uintptr_t* const bucket = bucket_of(hash);
    *(uintptr_t*)(dvar + T7_DVAR_NEXT) = *bucket;
    __sync_synchronize();
    *bucket = (uintptr_t)dvar;
    g_pool_used = g_pool_used + 1;

    writer_unlock();

    return (uintptr_t)dvar;
}

static uintptr_t Dvar_RegisterVariant_d(uint32_t hash, const char* name, int32_t type, uint32_t flags, dvar_limits_t limits, dvar_value_t value, const char* description,
    bool external)
{
    if (dvar_count() >= DVAR_LIMIT && !chain_find(hash))
    {
        if (const uintptr_t made = pool_create(hash, type, flags, limits, value, description))
            return made;

        if (!g_pool_full_reported)
        {
            g_pool_full_reported = true;
            log_warning("dvars", "no room left for more dvars, '%s' and later ones may be missing", name ? name : "?");
        }
    }

    return ((variant_register_t)Dvar_RegisterVariant_s)(hash, name, type, flags, limits, value, description, external);
}

static uint64_t Dvar_SetByName_d(HOOK_ARGS)
{
    if (a1 && a2 && !strcasecmp((const char*)a1, "sv_cheats") && !t7_cmd::server_running())
    {
        const uint32_t on = atoi((const char*)a2) != 0 ? 1 : 0;

        t7_cmd::g_cheats = on != 0;
        t7_cmd::force_cheats(on);
    }

    return ((hook_passthrough_t)Dvar_SetByName_s)(HOOK_FORWARD);
}

static constexpr uint32_t DVAR_CHEAT = 0x100;
static constexpr int UNFLAG_EVERY_FRAMES = 120;
static const char* const VISUAL_DVARS[] = {
    "cg_thirdPerson", "cg_thirdPersonAngle", "cg_thirdPersonCamLerpScale", "cg_thirdPersonCamOffsetUp", "cg_thirdPersonFocusDist",
    "cg_thirdPersonFocusOffsetUp", "cg_thirdPersonMode", "cg_thirdPersonRange", "cg_thirdPersonRoll", "cg_thirdPersonSideOffset",
    "cg_thirdPersonUpOffset", "cg_drawGun", "cg_draw2D", "cg_drawCrosshair", "cg_crosshairAlpha", "cg_crosshairAlphaMin",
    "cg_crosshairDynamic", "cg_centertime", "cg_gun_move_f", "cg_gun_move_minspeed", "cg_gun_move_r", "cg_gun_move_rate",
    "cg_gun_move_u", "cg_gun_ofs_f", "cg_gun_ofs_r", "cg_gun_ofs_u", "cg_gun_pitch", "cg_gun_roll", "cg_gun_rot_minspeed",
    "cg_gun_rot_p", "cg_gun_rot_r", "cg_gun_rot_rate", "cg_gun_rot_y", "cg_gun_x", "cg_gun_y", "cg_gun_yaw", "cg_gun_z",
    "cg_viewZSmoothingMax", "cg_viewZSmoothingMin", "cg_viewZSmoothingTime", "r_dof_enable", "r_dof_farBlur", "r_dof_farEnd",
    "r_dof_farStart", "r_dof_nearBlur", "r_dof_nearEnd", "r_dof_nearStart", "r_dof_viewModelEnd", "r_dof_viewModelStart",
    "r_dof_tweak", "r_blur", "ui_hud_visible"
};
static const char* const GAMEPLAY_DVARS[] = { "g_speed", "jump_height" };

struct dvar_pair_t
{
    const char* alias;
    const char* real;
    bool        make_alias;
    char        alias_seen[64];
    char        real_seen[64];
    bool        started;
};

static constexpr float PAIR_FLOAT_LIMIT = 100000.0f;
static constexpr int PAIR_EVERY_FRAMES = 10;

static dvar_pair_t g_pairs[] = {
    { "g_gravity", "bg_gravity", true, "", "", false },
    { "player_meleeRange", "player_meleeRangeDefault", true, "", "", false }
};

static int g_pair_frames = 0;
static constexpr char DRAW_FPS_DVAR[] = "cg_drawFPS";
static const char* DRAW_FPS_CHOICES[] = { "Off", "On" };
static constexpr int32_t DRAW_FPS_CHOICE_COUNT = 2;

static void draw_fps_on_off()
{
    const uintptr_t dvar = chain_find(t7_dvar_hash(DRAW_FPS_DVAR));

    if (!dvar || *(const int32_t*)(dvar + T7_DVAR_TYPE) != T7_DVAR_ENUM)
        return;

    int32_t* const count = (int32_t*)(dvar + FIELD_DOMAIN_LOW);
    const char*** const strings = (const char***)(dvar + FIELD_DOMAIN_HIGH);

    if (*count != DRAW_FPS_CHOICE_COUNT || *strings != DRAW_FPS_CHOICES)
    {
        *count = DRAW_FPS_CHOICE_COUNT;
        *strings = DRAW_FPS_CHOICES;
    }

    if (*(const int32_t*)(dvar + T7_DVAR_CURRENT) >= DRAW_FPS_CHOICE_COUNT)
        t7_dvar_set(DRAW_FPS_DVAR, "1");
}

static const char* pair_text(uintptr_t dvar)
{
    const char* const text = dvar ? t7_dvar_checked(dvar) : nullptr;

    return text ? text : "";
}

static void sync_pair(dvar_pair_t& pair)
{
    const uintptr_t real = chain_find(t7_dvar_hash(pair.real));

    if (!real)
        return;

    uintptr_t alias = chain_find(t7_dvar_hash(pair.alias));

    if (!alias && pair.make_alias)
        alias = t7_dvar_register_float(pair.alias, (float)atof(pair_text(real)), -PAIR_FLOAT_LIMIT, PAIR_FLOAT_LIMIT);

    if (!alias)
        return;

    uint32_t* const alias_flags = (uint32_t*)(alias + T7_DVAR_FLAGS);
    const uint32_t real_cheat = *(const uint32_t*)(real + T7_DVAR_FLAGS) & DVAR_CHEAT;

    if (pair.make_alias && (*alias_flags & DVAR_CHEAT) != real_cheat)
        *alias_flags = (*alias_flags & ~DVAR_CHEAT) | real_cheat;

    const char* const alias_text = pair_text(alias);
    const char* const real_text = pair_text(real);

    if (!pair.started)
    {
        pair.started = true;
    }
    else if (strcmp(alias_text, pair.alias_seen))
    {
        if (strcmp(alias_text, real_text))
            t7_dvar_set(pair.real, alias_text);
    }
    else if (strcmp(real_text, pair.real_seen))
    {
        if (strcmp(alias_text, real_text))
            t7_dvar_set(pair.alias, real_text);
    }

    str_copy(pair.alias_seen, sizeof(pair.alias_seen), pair_text(alias));
    str_copy(pair.real_seen, sizeof(pair.real_seen), pair_text(real));
}

static void sync_pairs()
{
    if (!g_base || ++g_pair_frames % PAIR_EVERY_FRAMES)
        return;

    for (dvar_pair_t& pair : g_pairs)
        sync_pair(pair);

    draw_fps_on_off();
}

static int g_unflag_frames = 0;

static void set_cheat_flag(const char* name, bool on)
{
    const uintptr_t dvar = chain_find(t7_dvar_hash(name));

    if (!dvar)
        return;

    uint32_t* const flags = (uint32_t*)(dvar + T7_DVAR_FLAGS);

    *flags = on ? *flags | DVAR_CHEAT : *flags & ~DVAR_CHEAT;
}

static void unflag_visual_dvars()
{
    if (!g_base || ++g_unflag_frames % UNFLAG_EVERY_FRAMES != 1)
        return;

    for (const char* const name : VISUAL_DVARS)
        set_cheat_flag(name, false);

    for (const char* const name : GAMEPLAY_DVARS)
        set_cheat_flag(name, true);
}

void t7_dvarlimit_frame()
{
    unflag_visual_dvars();
    sync_pairs();
}

bool t7_dvarlimit_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool registered = HOOK(Dvar_RegisterVariant, g_base + t7_addr::console::Dvar_RegisterVariant);
    const bool set = HOOK(Dvar_SetByName, g_base + t7_addr::console::Dvar_SetByName);

    return registered && set;
}
