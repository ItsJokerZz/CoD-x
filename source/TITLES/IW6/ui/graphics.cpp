#include "TITLES/IW6/includes.hpp"

static const char* const VIDEO_DVARS[] = {
    "r_vsync",
    "cg_fov",
    "r_dof_enable",
    "r_ssao",
    "r_tessellation",
    "r_texFilterAnisoMin",
    "r_mbEnableA",
    "r_mbEnable",
    "r_distortion",
    "r_postAA",
    "sm_enable",
    "r_texFilterMipBias",
    "r_normalMap",
    "r_specularMap",
    "sm_qualitySpotShadow",
    "sm_maxLightsWithShadows",
    "r_forceLod",
    "r_volumeLightScatterUseTweaks",
    "r_fxaaSubpixel",
    "r_dlightLimit",
    "fx_marks"
};

static const iw_graphics_t GRAPHICS = { iw6_addr::client::cgArray, 1060, nullptr, nullptr };

static bool g_prepared = false;

static constexpr size_t DISPLAY_ASPECT = 0x24;
static constexpr size_t SCENE_ASPECT = 0x2C;
static constexpr size_t SCENE_PIXEL_ASPECT = 0x30;
static constexpr int FULLSCREEN_QUADS = 6;
static constexpr size_t QUAD_SIZE = 0x70;

using quad_mesh_t = void (*)(uintptr_t quad, float x, float y, float width, float height, float s0, float t0, float s1, float t1);

static void* R_InitRenderTargets_s = nullptr;

static uint64_t R_InitRenderTargets_d(HOOK_ARGS)
{
    iw_render_step_begin(0);
    const uint64_t result = ((hook_passthrough_t)R_InitRenderTargets_s)(HOOK_FORWARD);
    iw_render_step_end();

    return result;
}

static bool install_render_scale()
{
    return HOOK(R_InitRenderTargets, (uintptr_t)get_base_address() + iw6_addr::drawing::R_InitRenderTargets);
}

static void set_aspect(uintptr_t sizes, float width, float height)
{
    *(float*)(sizes + SCENE_ASPECT) = width / height;
    *(float*)(sizes + SCENE_PIXEL_ASPECT) = *(const float*)(sizes + DISPLAY_ASPECT) * height / width;
}

static bool hold_renderer()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const volatile bool* const owned = (const volatile bool*)(base + iw6_addr::drawing::haveThreadOwnership);

    if (*owned)
        return false;

    ((void (*)())(base + iw6_addr::drawing::R_SyncRenderThread))();
    return *owned;
}

static void rebuild_targets()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int32_t* const size = (const int32_t*)(base + iw6_addr::drawing::renderSize);

    ((void (*)())(base + iw6_addr::drawing::R_InitRenderTargets))();

    for (int i = 0; i < FULLSCREEN_QUADS; ++i)
        ((quad_mesh_t)(base + iw6_addr::drawing::R_SetQuadMesh))(base + iw6_addr::drawing::fullscreenQuads + i * QUAD_SIZE,
            0.0f, 0.0f, (float)size[0], (float)size[1], 0.0f, 0.0f, 1.0f, 1.0f);
}

static void release_renderer()
{
    ((void (*)())((uintptr_t)get_base_address() + iw6_addr::drawing::R_ReleaseThreadOwnership))();
}

static const iw_render_size_t RENDER_SIZE = {
    .R_SetRenderSize = iw6_addr::drawing::R_SetRenderSize,
    .mode_size = iw6_addr::drawing::renderModeSize,
    .size = iw6_addr::drawing::renderSize,
    .client_size = iw6_addr::drawing::clientRenderSize,
    .shared_depth = iw6_addr::drawing::sharedDepthTarget,
    .luminance_passes = 0,
    .remote_updates = iw6_addr::drawing::remoteScreenUpdateNesting,
    .steps = 1,
    .install = install_render_scale,
    .set_aspect = set_aspect,
    .hold = hold_renderer,
    .rebuild = rebuild_targets,
    .release = release_renderer
};

void iw6_graphics_install()
{
    iw_render_scale_install(&RENDER_SIZE);
}

void iw6_graphics_prepare()
{
    if (g_prepared)
        return;

    g_prepared = true;

    iw_graphics_use(&GRAPHICS);
    iw_graphics_uncheat(VIDEO_DVARS, (int)(sizeof(VIDEO_DVARS) / sizeof(VIDEO_DVARS[0])));
    iw_graphics_keep_fov((uintptr_t)get_base_address() + iw6_addr::console::Dvar_SetFromStringByNameFromSource);
}

void iw6_graphics_load()
{
    char path[256];

    if (!iw_graphics_path(path, sizeof(path)))
        return;

    const char* const saved = file_exists(path) ? path : nullptr;

    iw_graphics_own_dvar(saved, IW_RENDER_SCALE_DVAR, IW_RENDER_SCALE_DEFAULT);
    iw_graphics_load(saved);
}
