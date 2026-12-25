#include "TITLES/H1/includes.hpp"

static constexpr uint64_t DVAR_SOURCE_SERVER_COMMAND = 3;
static constexpr uint64_t DVAR_SOURCE_SERVER = 4;
static constexpr uint32_t DVAR_SAVED = 0x1;
static const char* const PLAYER_FOV_DVARS[] = { "cg_fov", "cg_fovScale", "cg_fovMin" };
static constexpr int PLAYER_FOV_COUNT = (int)(sizeof(PLAYER_FOV_DVARS) / sizeof(PLAYER_FOV_DVARS[0]));

static constexpr char RED_DOT_DVAR[] = "r_redDotBrightnessScale";
static constexpr char RED_DOT_DEFAULT[] = "1";
static constexpr char LATENCY_DVAR[] = "cg_infobar_ping";
static constexpr char LATENCY_DEFAULT[] = "0";
static constexpr char MAP_DVAR[] = "mapname";
static constexpr float RED_DOT_MIN = 0.2f;
static constexpr float RED_DOT_MAX = 4.0f;
static constexpr float RED_DOT_RANGE = 16.0f;

struct red_dot_map_t
{
    const char* map;
    float range;
};

static const red_dot_map_t RED_DOT_MAPS[] = {
    { "mp_convoy", 22.0f },
    { "mp_backlot", 20.0f },
    { "mp_bog", 12.0f },
    { "mp_bloc", 30.0f },
    { "mp_countdown", 20.0f },
    { "mp_crash", 20.0f },
    { "mp_creek", 20.0f },
    { "mp_crossfire", 26.0f },
    { "mp_citystreets", 30.0f },
    { "mp_farm", 20.0f },
    { "mp_overgrown", 22.0f },
    { "mp_pipeline", 26.0f },
    { "mp_shipment", 20.0f },
    { "mp_showdown", 24.0f },
    { "mp_strike", 24.0f },
    { "mp_vacant", 20.0f },
    { "mp_cargoship", 14.0f },
    { "mp_crash_snow", 24.0f },
    { "mp_bog_summer", 24.0f },
};

static volatile uint32_t g_red_dot_bits = 0;
static volatile bool g_red_dot_ready = false;
static void* Dvar_SetVariant_s = nullptr;
static uintptr_t g_fov_dvars[PLAYER_FOV_COUNT] = {};
static bool g_saved = false;

static bool read_value(const char* name, char* out, size_t size)
{
    const uintptr_t dvar = iw_dvar_find(name);

    return dvar && iw_dvar_text(dvar, IW_DVAR_CURRENT, out, size);
}

static void save_fov_dvars()
{
    int found = 0;

    for (int i = 0; i < PLAYER_FOV_COUNT; ++i)
    {
        if (!g_fov_dvars[i])
            g_fov_dvars[i] = iw_dvar_find(PLAYER_FOV_DVARS[i]);

        if (!g_fov_dvars[i])
            continue;

        *(uint32_t*)(g_fov_dvars[i] + iw_dvar_flags_at()) |= DVAR_SAVED;
        ++found;
    }

    g_saved = found == PLAYER_FOV_COUNT;
}

static bool player_fov_dvar(uintptr_t dvar)
{
    for (int i = 0; i < PLAYER_FOV_COUNT; ++i)
    {
        if (!g_fov_dvars[i])
            g_fov_dvars[i] = iw_dvar_find(PLAYER_FOV_DVARS[i]);

        if (g_fov_dvars[i] && g_fov_dvars[i] == dvar)
            return true;
    }

    return false;
}

static uint64_t Dvar_SetVariant_d(HOOK_ARGS)
{
    if (!g_saved)
        save_fov_dvars();

    if (a1 && (uintptr_t)__builtin_return_address(0) == (uintptr_t)get_base_address() + h1_addr::drawing::CG_RegisterDvars_fovReset && player_fov_dvar((uintptr_t)a1))
        return 0;

    if ((a3 == DVAR_SOURCE_SERVER_COMMAND || a3 == DVAR_SOURCE_SERVER) && a1 && player_fov_dvar((uintptr_t)a1))
        return 0;

    return ((hook_passthrough_t)Dvar_SetVariant_s)(HOOK_FORWARD);
}

static uintptr_t red_dot_range(hook_context_t* context)
{
    if (g_red_dot_ready)
        context->rax = g_red_dot_bits;

    return 0;
}

static void update_red_dot()
{
    char value[IW_GRAPHICS_VALUE];

    if (!read_value(RED_DOT_DVAR, value, sizeof(value)))
        return;

    float scale = (float)atof(value);

    if (scale < RED_DOT_MIN)
        scale = RED_DOT_MIN;

    if (scale > RED_DOT_MAX)
        scale = RED_DOT_MAX;

    float range = RED_DOT_RANGE;
    char map[IW_GRAPHICS_VALUE];

    if (read_value(MAP_DVAR, map, sizeof(map)))
        for (const red_dot_map_t& entry : RED_DOT_MAPS)
            if (!strcmp(entry.map, map))
                range = entry.range;

    const float result = range * scale;
    uint32_t bits = 0;
    memcpy(&bits, &result, sizeof(bits));
    g_red_dot_bits = bits;
    g_red_dot_ready = true;
}

static const iw_graphics_t GRAPHICS = { 0, 0, nullptr, update_red_dot };

bool h1_graphics_install()
{
    iw_graphics_use(&GRAPHICS);

    if (!hook_mid("redDotHighlightRange", (uintptr_t)get_base_address() + h1_addr::drawing::redDotHighlightRange, red_dot_range))
        log_warning("graphics", "red dot brightness cannot be changed");

    if (!patch_jump((uintptr_t)get_base_address() + h1_addr::drawing::RB_CopyCompressedScene_pickShader, (uintptr_t)get_base_address() + h1_addr::drawing::RB_CopyCompressedScene_fallback))
        log_warning("graphics", "render resolutions other than 100%% may crash");

    h1_render_scale_install();

    if (!HOOK(Dvar_SetVariant, (uintptr_t)get_base_address() + h1_addr::console::Dvar_SetVariant))
    {
        log_warning("graphics", "servers can change your field of view, the dvar setter could not be hooked");
        return false;
    }

    return true;
}

void h1_graphics_load()
{
    char path[256];
    const bool found = iw_graphics_path(path, sizeof(path)) && file_exists(path);

    iw_graphics_own_dvar(found ? path : nullptr, RED_DOT_DVAR, RED_DOT_DEFAULT);
    iw_graphics_own_dvar(found ? path : nullptr, LATENCY_DVAR, LATENCY_DEFAULT);
    iw_graphics_own_dvar(found ? path : nullptr, IW_RENDER_SCALE_DVAR, IW_RENDER_SCALE_DEFAULT);

    iw_graphics_load(found ? path : nullptr);
}
