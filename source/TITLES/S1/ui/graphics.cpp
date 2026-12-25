#include "TITLES/S1/includes.hpp"

static const char* const VIDEO_DVARS[] = {
    "r_vsync",
    "cg_fov",
    "r_texFilterAnisoMin",
    "sm_enable",
    "sm_cacheSunShadow",
    "sm_cacheSpotShadows",
    "r_dof_enable",
    "r_ssao",
    "r_mdao",
    "r_depthPrepass",
    "r_postAA",
    "fx_marks",
    "r_dlightLimit",
    "cg_drawFPS",
    "r_texFilterMipBias",
    "r_normalMap",
    "r_specularMap",
    "sm_qualitySpotShadow",
    "sm_maxLightsWithShadows",
    "r_sssPreset",
    "r_forceLod",
    "r_tessellation",
    "r_volumeLightScatterUseTweaks",
    "r_distortion",
    "r_fxaaSubpixel",
    "r_tonemap"
};
static constexpr char FOV_DVAR[] = "cg_fov";
static constexpr char MAP_DVAR[] = "mapname";
static constexpr char LOBBY_MAP_PREFIX[] = "mp_vlobby";
static constexpr float LOBBY_FOV = 65.0f;
static constexpr uint32_t CG_CLIENTS_MAX = 2;
static constexpr size_t CG_CLIENT_SIZE = 1595008;
static constexpr size_t CG_FOV_OVERRIDE = 614432;
static constexpr size_t CG_ADS_FRACTION = 1484;

static float g_chosen_fov = 0.0f;
static bool g_prepared = false;
static uintptr_t g_fov_dvar = 0;
static uintptr_t g_map_dvar = 0;
static void* CG_CalcFov_s = nullptr;
static void* CG_PlayBoltedEffect_s = nullptr;
static uintptr_t g_view_effect_return = 0;
static void* CG_ExoMoveEvent_s = nullptr;
static bool g_exo_first_person = false;

using calc_fov_t = float (*)(uint32_t local_client);

static bool in_lobby_map()
{
    if (!g_map_dvar)
        g_map_dvar = iw_dvar_find(MAP_DVAR);

    char map[64];

    if (!g_map_dvar || !iw_dvar_text(g_map_dvar, IW_DVAR_CURRENT, map, sizeof(map)))
        return false;

    return strncmp(map, LOBBY_MAP_PREFIX, sizeof(LOBBY_MAP_PREFIX) - 1) == 0;
}

static bool fov_override_active(uint32_t local_client)
{
    const uintptr_t clients = *(const uintptr_t*)((uintptr_t)get_base_address() + s1_addr::client::cgArray);

    return clients && local_client < CG_CLIENTS_MAX && *(const int32_t*)(clients + local_client * CG_CLIENT_SIZE + CG_FOV_OVERRIDE) != 0;
}

static void hold_chosen_fov(uint32_t local_client, volatile float* slot)
{
    const float chosen = g_chosen_fov;

    if (!(chosen > 1.0f && chosen < 179.0f) || *slot == chosen || fov_override_active(local_client) || iw_graphics_save_pending())
        return;

    *slot = chosen;
}

static float CG_CalcFov_d(uint32_t local_client)
{
    if (!g_fov_dvar)
        g_fov_dvar = iw_dvar_find(FOV_DVAR);

    if (!g_fov_dvar || *(const int8_t*)(g_fov_dvar + IW_DVAR_TYPE) != IW_DVAR_FLOAT)
        return ((calc_fov_t)CG_CalcFov_s)(local_client);

    volatile float* const slot = (volatile float*)(g_fov_dvar + IW_DVAR_CURRENT);

    if (!in_lobby_map())
    {
        hold_chosen_fov(local_client, slot);
        return ((calc_fov_t)CG_CalcFov_s)(local_client);
    }

    const float chosen = *slot;

    *slot = LOBBY_FOV;
    const float fov = ((calc_fov_t)CG_CalcFov_s)(local_client);
    *slot = chosen;

    return fov;
}

using play_bolted_effect_t = uint64_t (*)(uint32_t local_client, uintptr_t effect, uint32_t dobj, uint32_t bone, uint32_t flags);
using exo_move_event_t = uint64_t (*)(uint32_t local_client, uint64_t entity, uint32_t event, uint32_t parm, uint8_t first_person, uintptr_t origin, uint8_t ability);

static uint64_t CG_PlayBoltedEffect_d(uint32_t local_client, uintptr_t effect, uint32_t dobj, uint32_t bone, uint32_t flags)
{
    if (g_exo_first_person && (uintptr_t)__builtin_return_address(0) == g_view_effect_return)
        return 0;

    return ((play_bolted_effect_t)CG_PlayBoltedEffect_s)(local_client, effect, dobj, bone, flags);
}

static uint64_t CG_ExoMoveEvent_d(uint32_t local_client, uint64_t entity, uint32_t event, uint32_t parm, uint8_t first_person, uintptr_t origin, uint8_t ability)
{
    g_exo_first_person = first_person != 0;
    const uint64_t result = ((exo_move_event_t)CG_ExoMoveEvent_s)(local_client, entity, event, parm, first_person, origin, ability);
    g_exo_first_person = false;
    return result;
}

static void saved(const char* name, const char* value)
{
    if (!strcmp(name, FOV_DVAR))
        g_chosen_fov = (float)atof(value);
}

static const iw_graphics_t GRAPHICS = { s1_addr::client::cgArray, CG_ADS_FRACTION, saved, nullptr };
static constexpr size_t SCENE_ASPECT = 0x24;

static void* R_InitRenderTargets_s = nullptr;
static void* R_InitTileOcclusion_s = nullptr;
static void* R_InitHemiAO_s = nullptr;

static uint64_t R_InitRenderTargets_d(HOOK_ARGS)
{
    iw_render_step_begin(0);
    const uint64_t result = ((hook_passthrough_t)R_InitRenderTargets_s)(HOOK_FORWARD);
    iw_render_step_end();

    return result;
}

static uint64_t R_InitTileOcclusion_d(HOOK_ARGS)
{
    iw_render_step_begin(1);
    const uint64_t result = ((hook_passthrough_t)R_InitTileOcclusion_s)(HOOK_FORWARD);
    iw_render_step_end();

    return result;
}

static uint64_t R_InitHemiAO_d(HOOK_ARGS)
{
    iw_render_step_begin(2);
    const uint64_t result = ((hook_passthrough_t)R_InitHemiAO_s)(HOOK_FORWARD);
    iw_render_step_end();

    return result;
}

static bool install_render_scale()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    return HOOK(R_InitRenderTargets, base + s1_addr::drawing::R_InitRenderTargets)
        && HOOK(R_InitTileOcclusion, base + s1_addr::drawing::R_InitTileOcclusion)
        && HOOK(R_InitHemiAO, base + s1_addr::drawing::R_InitHemiAO);
}

static void set_aspect(uintptr_t sizes, float width, float height)
{
    *(float*)(sizes + SCENE_ASPECT) = width / height;
}

static bool hold_renderer()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const volatile bool* const owned = (const volatile bool*)(base + s1_addr::drawing::haveThreadOwnership);

    if (*owned)
        return false;

    ((void (*)())(base + s1_addr::drawing::R_SyncRenderThread))();
    return *owned;
}

static void rebuild_targets()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    ((void (*)())(base + s1_addr::drawing::R_InitRenderTargets))();
    ((void (*)())(base + s1_addr::drawing::R_InitTileOcclusion))();
    ((void (*)())(base + s1_addr::drawing::R_InitHemiAO))();
}

static void release_renderer()
{
    ((void (*)())((uintptr_t)get_base_address() + s1_addr::drawing::R_ReleaseThreadOwnership))();
}

static const iw_render_size_t RENDER_SIZE = {
    .R_SetRenderSize = s1_addr::drawing::R_SetRenderSize,
    .mode_size = s1_addr::drawing::renderModeSize,
    .size = s1_addr::drawing::renderSize,
    .client_size = s1_addr::drawing::clientRenderSize,
    .shared_depth = s1_addr::drawing::sharedDepthTarget,
    .luminance_passes = s1_addr::drawing::luminancePasses,
    .remote_updates = s1_addr::drawing::remoteScreenUpdateNesting,
    .steps = 3,
    .install = install_render_scale,
    .set_aspect = set_aspect,
    .hold = hold_renderer,
    .rebuild = rebuild_targets,
    .release = release_renderer
};

void s1_graphics_install()
{
    iw_render_scale_install(&RENDER_SIZE);
}

void s1_graphics_prepare()
{
    if (g_prepared)
        return;

    g_prepared = true;

    iw_graphics_use(&GRAPHICS);
    iw_graphics_uncheat(VIDEO_DVARS, (int)(sizeof(VIDEO_DVARS) / sizeof(VIDEO_DVARS[0])));
    iw_graphics_keep_fov((uintptr_t)get_base_address() + s1_addr::console::Dvar_SetFromStringByNameFromSource);

    if (!HOOK(CG_CalcFov, (uintptr_t)get_base_address() + s1_addr::net::CG_CalcFov))
        log_warning("graphics", "the lobby follows your field of view, it could not be held at the default");

    g_view_effect_return = (uintptr_t)get_base_address() + s1_addr::client::CG_ExoMoveEvent_viewEffectReturn;

    const bool bolted = HOOK(CG_PlayBoltedEffect, (uintptr_t)get_base_address() + s1_addr::client::CG_PlayBoltedEffect);

    if (!bolted || !HOOK(CG_ExoMoveEvent, (uintptr_t)get_base_address() + s1_addr::client::CG_ExoMoveEvent))
        log_warning("graphics", "first person exo effects are misplaced at a wide field of view, they could not be turned off");
}

static void read_chosen_fov(const console_args_t& args, void*)
{
    if (args.argc >= 2 && strcmp(args.argv[0], FOV_DVAR) == 0)
        g_chosen_fov = (float)atof(args.argv[1]);
    else if (args.argc >= 3 && (strcmp(args.argv[0], "set") == 0 || strcmp(args.argv[0], "seta") == 0) && strcmp(args.argv[1], FOV_DVAR) == 0)
        g_chosen_fov = (float)atof(args.argv[2]);
}

void s1_graphics_load()
{
    char path[256];

    if (!iw_graphics_path(path, sizeof(path)))
        return;

    const bool found = file_exists(path);

    if (found)
        console_config_each(path, read_chosen_fov, nullptr);

    iw_graphics_own_dvar(found ? path : nullptr, IW_RENDER_SCALE_DVAR, IW_RENDER_SCALE_DEFAULT);
    iw_graphics_load(found ? path : nullptr);
}
