#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/graphics.hpp"

static constexpr size_t CG_SIZE = 3418304;
static constexpr size_t CG_ANIM_LENS = 0x2D8964;
static constexpr size_t CG_ADS_FRACTION = 0x11ABCC;
static constexpr size_t CG_FOV_X = 0x131DC4;
static constexpr size_t CG_PLAYER_LENS_FOCAL = 0x11AA38;
static constexpr size_t CG_PLAYER_LENS_FLAGS = 0x11AFB0;
static constexpr size_t CG_LENS_MODE = 0x131D7A;
static constexpr uint32_t PLAYER_LENS_WEAPON = 4;
static constexpr uint8_t LENS_MODE_FOCUS = 1;
static constexpr float GUN_FOV_BASE = 65.0f;
static constexpr float GUN_FOV_PER_DEGREE = 0.05f;
static constexpr float GUN_FOV_FORWARD = -2.0f;
static constexpr char GUN_FORWARD_DVAR[] = "cg_gun_x";
static constexpr float STOCK_FOV = 65.0f;
static constexpr float MIN_FOV = 10.0f;
static constexpr float MAX_FOV = 160.0f;
static constexpr float DEG_TO_RAD = 0.017453292f;
static constexpr float LENS_FOCAL_UNITS = 7.0f;
static constexpr float LENS_HEIGHT_RATIO = 0.75f;
static constexpr size_t FRAME_LIMIT_OFFSET = 2;
static constexpr uint8_t FRAME_LIMIT_NOP[] = { 0x90, 0x90 };
static constexpr char SAVE_DVAR[] = "codx_graphics_save";
static constexpr char BACKUP_SUFFIX[] = ".bak";
static constexpr char CAMERA_BITS_DVAR[] = "codx_camera_bits";
static constexpr char FOV_DVAR[] = "cg_fov";
static constexpr int32_t AA_FORCED_LEVEL = 3;
static constexpr int OIT_ENTRY_CHOICES[] = { 8, 9, 12, 16 };
static constexpr int OIT_ENTRIES_DEFAULT = 16;
static constexpr char MENU_MAP[] = "core_frontend";
static constexpr size_t MAP_NAME_SPAN = 16;
static constexpr size_t VALUE_MAX = 32;
static constexpr size_t NAMES_MAX = 512;
static constexpr size_t LINE_MAX_LENGTH = 96;
static constexpr int FRAMES_BEFORE_START = 300;
static constexpr int FRAMES_BETWEEN_POLLS = 15;
static constexpr int ADOPT_DELAY_FRAMES = 2;
static constexpr int WEAPON_FOV_MODES = 3;
static constexpr float WEAPON_FOV_FACTOR[WEAPON_FOV_MODES] = { 1.0f, 1.5f, 0.5f };
static constexpr int VOLUMETRIC_NONE = 1;
static constexpr int VOLUMETRIC_MEDIUM = 2;
static constexpr int VOLUMETRIC_HIGH = 3;
static constexpr int VOLUMETRIC_LEVELS = 3;
static constexpr int VOLUMETRIC_FIELDS = 5;
static const char* const VOLUMETRIC_NAMES[VOLUMETRIC_FIELDS] = {
    "r_volumetric_lighting_enabled",
    "r_volumetric_lighting_sun_skip_samples",
    "r_volumetric_lighting_lights_skip_samples",
    "r_volumetric_lighting_max_sun_samples",
    "r_volumetric_lighting_max_spot_samples"
};
static const char* const VOLUMETRIC_VALUES[VOLUMETRIC_LEVELS][VOLUMETRIC_FIELDS] = {
    { "0", "1", "1", "8", "40" },
    { "1", "1", "1", "8", "40" },
    { "1", "0", "0", "40", "80" }
};
static constexpr int SHADOW_HIGH = 1;
static constexpr int SHADOW_EXTRA = 4;
static constexpr int SHADOW_LEVELS = 4;
static constexpr size_t TARGET_WIDTH = 0x0C;
static constexpr size_t TARGET_HEIGHT = 0x10;
static constexpr size_t TARGET_DEPTH = 0x14;
static constexpr uint64_t SHADOW_TEXEL_BYTES = 4;
static constexpr int MEMORY_PAGE_SHIFT = 16;
static constexpr size_t POOL_LIMIT = 0x18;
static constexpr uint64_t EXTRA_POOL_MARGIN = 256ull << 20;
static constexpr uint64_t EXTRA_MEMORY_MARGIN = 512ull << 20;
static constexpr char SPOT_SHADOW_DVAR[] = "r_spotShadowRes";
static constexpr char OMNI_SHADOW_DVAR[] = "r_omniShadowRes";
static constexpr char SHADOW_FILTER_DVAR[] = "r_lightingShadowFiltering";
static constexpr char SUN_MIP_DVAR[] = "r_lightingSunShadowSSTMipDrop";
static constexpr char ACTOR_SHADOW_DVAR[] = "r_actorShadowCount";

struct shadow_level_t
{
    int32_t spot;
    int32_t omni;
    int32_t sun_mip;
    uint8_t filtering;
    int32_t actors;
};

static constexpr shadow_level_t SHADOW_PC[SHADOW_LEVELS] = {
    { 2048, 256, 0, 1, 4 },
    { 1024, 256, 1, 1, 1 },
    { 512, 256, 2, 0, 0 },
    { 4096, 512, 0, 1, 8 }
};
static constexpr int TEXFILTER_LOW = 0;
static constexpr int TEXFILTER_MEDIUM = 1;
static constexpr int TEXFILTER_HIGH = 2;
static constexpr int SAMPLERS_NOTHING_APPLIED = -1;
static constexpr int TEXQUALITY_EXTRA = 0;
static constexpr int TEXQUALITY_LOW = 3;
static constexpr size_t SAMPLER_WORD_LOD = 4;
static constexpr uint32_t MIN_LOD_MASK = 0xFFF;
static constexpr int MIN_LOD_SHIFT = 8;
static constexpr int SAMPLER_KEY_SCALE = 16;
static constexpr int SAMPLER_STATES = 0x8000;
static constexpr size_t SAMPLER_SIZE = 16;
static constexpr int SAMPLER_TYPES = 8;
static constexpr uint32_t SAMPLER_TYPE_MASK = 7;
static constexpr int ANISO_SHIFT = 9;
static constexpr uint32_t ANISO_MASK = 7u << ANISO_SHIFT;
static constexpr uint32_t ANISO_2X = 1;
static constexpr uint32_t ANISO_16X = 4;
static constexpr int GAMMA_HDTV = 0;
static constexpr int GAMMA_COMPUTER = 1;
static constexpr int GAMMA_NOTHING_APPLIED = -1;
static constexpr int32_t VIDEO_SRGB = 0;
static constexpr int32_t VIDEO_REC709 = 1;
static constexpr int32_t SCENE_GAMMA_709 = 0;
static constexpr int32_t SCENE_GAMMA_SRGB = 1;
static constexpr char SCENE_GAMMA_DVAR[] = "r_sceneGamma";
static constexpr int RENDER_DYNAMIC = 0;
static constexpr int RENDER_NOTHING_APPLIED = -1;
static constexpr int RENDER_MIN = 50;
static constexpr int RENDER_FULL = 100;
static constexpr uint32_t RENDER_WIDTH_ALIGN = 8;
static constexpr uint32_t RENDER_HEIGHT_ALIGN = 2;
static constexpr int32_t SCENE_RES_NATIVE = 0;
static constexpr char RENDER_LIST_DVAR[] = "codx_renderres_list";
static constexpr char RENDER_MAX_DVAR[] = "codx_renderres_max";
static constexpr char SCENE_RES_DVAR[] = "r_dynamicSceneResolution";
static constexpr char AUTO_RES_DVAR[] = "r_autoResolutionScale";
static constexpr int32_t AUTO_RES_OFF = 0;
static constexpr int RENDER_LIST_MAX = 32;
static constexpr size_t RENDER_ENTRY_MAX = 24;
static constexpr size_t RENDER_LIST_TEXT = RENDER_LIST_MAX * RENDER_ENTRY_MAX;

static_assert(T7_GRAPHICS_COUNT <= 64, "the adopt mask holds 64 settings");

static void* CG_CalcViewValues_s = nullptr;
static void* R_GetSceneResolutionSlot_s = nullptr;
static void* R_CreateRenderTarget_s = nullptr;
static void* Dvar_SetInt_s = nullptr;
static void* Dvar_Reset_s = nullptr;

static uintptr_t g_base = 0;
static char g_values[T7_GRAPHICS_COUNT][VALUE_MAX] = {};
static bool g_loaded = false;
static int g_frames = 0;
static float g_lens = 0.0f;
static float g_lens_for = -1.0f;
static float g_weapon_factor = 1.0f;
static float g_lens_fov = 0.0f;
static uintptr_t g_gun_dvar = 0;
static uint64_t g_cameras = 0;
static bool g_cameras_ready = false;
static volatile bool g_shadow_extra = false;
static volatile int g_render_percent = 0;
static int g_samplers_applied = SAMPLERS_NOTHING_APPLIED;
static bool g_aa_managed = false;
static volatile int32_t g_aa_level = -1;
static volatile bool g_aa_forced = false;
static int g_gamma_applied = GAMMA_NOTHING_APPLIED;
static bool g_gamma_stock_known = false;
static int32_t g_gamma_stock = SCENE_GAMMA_709;
static bool g_video_default_done = false;
static bool g_owned_made = false;
static uint64_t g_adopt_mask = 0;
static int g_adopt_frame = 0;
static int g_render_applied = RENDER_NOTHING_APPLIED;
static bool g_auto_res_stock_known = false;
static int32_t g_auto_res_stock = 0;
static char g_render_list[RENDER_LIST_TEXT] = {};

static bool dvar_is(uintptr_t dvar, int32_t type)
{
    return dvar && *(const int32_t*)(dvar + T7_DVAR_TYPE) == type;
}

static bool in_menus()
{
    const uintptr_t map = g_base + t7_addr::client::currentMap;

    return readable(map, MAP_NAME_SPAN) && !strcmp((const char*)map, MENU_MAP);
}

static bool other_camera()
{
    if (!g_cameras_ready)
    {
        const uintptr_t dvar = t7_dvar_find(CAMERA_BITS_DVAR);
        const char* const text = dvar ? t7_dvar_string(dvar) : nullptr;

        if (!text || !text[0])
            return false;

        g_cameras = 0;

        for (const char* at = text; *at;)
        {
            char* end = nullptr;
            const unsigned long bit = strtoul(at, &end, 10);

            if (end == at)
                break;

            if (bit < 64)
                g_cameras |= 1ull << bit;

            at = *end == ',' ? end + 1 : end;
        }

        g_cameras_ready = true;
    }

    const uintptr_t bits = g_base + t7_addr::drawing::uiVisibilityBits;

    return readable(bits, sizeof(uint64_t)) && (*(const uint64_t*)bits & g_cameras) != 0;
}

static void set_gun_forward(float value)
{
    if (!g_gun_dvar)
        g_gun_dvar = t7_dvar_find(GUN_FORWARD_DVAR);

    if (!g_gun_dvar || !readable(g_gun_dvar, T7_DVAR_CURRENT + sizeof(float)))
        return;

    if (*(const int32_t*)(g_gun_dvar + T7_DVAR_TYPE) != T7_DVAR_FLOAT)
        return;

    volatile float* const slot = (volatile float*)(g_gun_dvar + T7_DVAR_CURRENT);

    if (*slot != value)
        *slot = value;
}

static bool own_view(int32_t client, uintptr_t* cg)
{
    if (client < 0 || client >= *(const int32_t*)(g_base + t7_addr::client::maxLocalClients) || other_camera())
        return false;

    const uintptr_t clients = *(const uintptr_t*)(g_base + t7_addr::client::cgArray);

    if (!clients || in_menus())
        return false;

    *cg = clients + (uintptr_t)client * CG_SIZE;

    return readable(*cg + CG_FOV_X, sizeof(float)) && readable(*cg + CG_PLAYER_LENS_FOCAL, sizeof(float)) && readable(*cg + CG_PLAYER_LENS_FLAGS, sizeof(uint32_t)) && readable(*cg + CG_LENS_MODE, sizeof(uint8_t)) && readable(*cg + CG_ANIM_LENS, sizeof(float));
}

static float ads_fraction(uintptr_t cg)
{
    const float ads = *(const float*)(cg + CG_ADS_FRACTION);

    if (!(ads >= 0.0f))
        return 0.0f;

    return ads > 1.0f ? 1.0f : ads;
}

static uint64_t CG_CalcViewValues_d(uint64_t client, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    float fov;

    memcpy(&fov, &x0, sizeof(fov));

    uintptr_t cg = 0;
    const bool own = fov < 0.0f && own_view((int32_t)client, &cg);
    float* const lens = own && g_lens > 0.0f ? (float*)(cg + CG_PLAYER_LENS_FOCAL) : nullptr;
    const bool hip = lens && ads_fraction(cg) <= 0.0f;
    float* const anim = hip ? (float*)(cg + CG_ANIM_LENS) : nullptr;
    uint32_t* const flags = hip ? (uint32_t*)(cg + CG_PLAYER_LENS_FLAGS) : nullptr;
    uint8_t* const mode = hip ? (uint8_t*)(cg + CG_LENS_MODE) : nullptr;
    const float saved = lens ? *lens : 0.0f;
    const float saved_anim = anim ? *anim : 0.0f;
    const uint32_t saved_flags = flags ? *flags : 0;
    const uint8_t saved_mode = mode ? *mode : 0;

    if (lens)
        *lens = g_lens;

    if (hip)
    {
        *anim = 0.0f;
        *flags = saved_flags & ~PLAYER_LENS_WEAPON;
        *mode = (uint8_t)(saved_mode | LENS_MODE_FOCUS);
    }

    const uint64_t result = ((hook_passthrough_t)CG_CalcViewValues_s)(client, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    if (hip)
    {
        *anim = saved_anim;
        *flags = saved_flags;
        *mode = saved_mode;
    }

    if (lens)
        *lens = saved;

    if (fov < 0.0f)
    {
        float reach = (g_lens_fov - GUN_FOV_BASE) * GUN_FOV_PER_DEGREE;

        reach = reach < 0.0f ? 0.0f : reach > 1.0f ? 1.0f : reach;
        set_gun_forward(own && g_lens > 0.0f ? (1.0f - ads_fraction(cg)) * reach * GUN_FOV_FORWARD * g_weapon_factor : 0.0f);
    }

    return result;
}

static void update_view()
{
    const int mode = g_values[T7_GRAPHICS_WEAPON_FOV][0] ? atoi(g_values[T7_GRAPHICS_WEAPON_FOV]) : 0;

    g_weapon_factor = WEAPON_FOV_FACTOR[mode >= 0 && mode < WEAPON_FOV_MODES ? mode : 0];

    const float fov = g_values[T7_GRAPHICS_FOV][0] ? strtof(g_values[T7_GRAPHICS_FOV], nullptr) : 0.0f;

    if (fov == g_lens_for)
        return;

    g_lens_for = fov;

    if (!CG_CalcViewValues_s || fov < MIN_FOV || fov > MAX_FOV || fov == STOCK_FOV)
    {
        g_lens = 0.0f;
        g_lens_fov = 0.0f;
        return;
    }

    g_lens_fov = fov;
    g_lens = LENS_FOCAL_UNITS / (tanf(fov * 0.5f * DEG_TO_RAD) * LENS_HEIGHT_RATIO);
}

static void mirror_fov()
{
    const char* const value = g_values[T7_GRAPHICS_FOV];

    if (!value[0])
        return;

    const char* const live = t7_dvar_text(FOV_DVAR);

    if (!live)
        return;

    if (strtof(live, nullptr) != strtof(value, nullptr))
        t7_dvar_set(FOV_DVAR, value);
}

static void adopt_typed_fov()
{
    const char* const live = t7_dvar_text(FOV_DVAR);

    if (!live || !live[0])
        return;

    char text[VALUE_MAX];

    snprintf(text, sizeof(text), "%s", live);
    snprintf(g_values[T7_GRAPHICS_FOV], sizeof(g_values[T7_GRAPHICS_FOV]), "%s", text);
    t7_dvar_set(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_FOV].name, text);
}

static void apply_split()
{
    const uintptr_t dvar = t7_dvar_find(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_SPLIT].name);

    if (!dvar_is(dvar, T7_DVAR_BOOL))
        return;

    const uint8_t latched = *(const uint8_t*)(dvar + T7_DVAR_LATCHED) ? 1 : 0;

    if (*(const uint8_t*)(dvar + T7_DVAR_CURRENT) != latched)
        *(volatile uint8_t*)(dvar + T7_DVAR_CURRENT) = latched;
}

static int setting_level(int setting, int first, int last, int fallback)
{
    const int level = g_values[setting][0] ? atoi(g_values[setting]) : first - 1;

    if (level >= first && level <= last)
        return level;

    snprintf(g_values[setting], sizeof(g_values[setting]), "%d", fallback);
    t7_dvar_set(T7_GRAPHICS_SETTINGS[setting].name, g_values[setting]);

    return fallback;
}

static void apply_oit()
{
    const char* const saved = g_values[T7_GRAPHICS_OIT_ENTRIES];
    const char* const text = saved[0] ? saved : t7_dvar_text(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_OIT_ENTRIES].name);
    const int entries = text ? atoi(text) : 0;

    for (const int choice : OIT_ENTRY_CHOICES)
        if (entries == choice)
            return;

    snprintf(g_values[T7_GRAPHICS_OIT_ENTRIES], sizeof(g_values[T7_GRAPHICS_OIT_ENTRIES]), "%d", OIT_ENTRIES_DEFAULT);
    t7_dvar_set(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_OIT_ENTRIES].name, g_values[T7_GRAPHICS_OIT_ENTRIES]);
}

static bool oit_on()
{
    const uintptr_t oit = t7_dvar_find(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_OIT].name);

    return !dvar_is(oit, T7_DVAR_BOOL) || *(const uint8_t*)(oit + T7_DVAR_CURRENT) != 0;
}

static void apply_volumetric()
{
    const int chosen = setting_level(T7_GRAPHICS_VOLUMETRIC, VOLUMETRIC_NONE, VOLUMETRIC_HIGH, is_ps5() ? VOLUMETRIC_HIGH : VOLUMETRIC_MEDIUM);
    const int level = oit_on() ? chosen : VOLUMETRIC_NONE;

    for (int i = 0; i < VOLUMETRIC_FIELDS; ++i)
    {
        const uintptr_t dvar = t7_dvar_find(VOLUMETRIC_NAMES[i]);
        const char* const text = dvar ? t7_dvar_string(dvar) : nullptr;
        const char* const wanted = VOLUMETRIC_VALUES[level - VOLUMETRIC_NONE][i];

        if (text && strcmp(text, wanted))
            t7_dvar_set(VOLUMETRIC_NAMES[i], wanted);
    }
}

static void set_int(const char* name, uintptr_t dvar, int32_t wanted)
{
    if (!dvar_is(dvar, T7_DVAR_INT) || *(const int32_t*)(dvar + T7_DVAR_CURRENT) == wanted)
        return;

    char text[16];

    snprintf(text, sizeof(text), "%d", wanted);
    t7_dvar_set(name, text);
}

static void apply_shadows()
{
    const int level = setting_level(T7_GRAPHICS_SHADOW, SHADOW_HIGH, SHADOW_EXTRA, SHADOW_HIGH);
    const uintptr_t spot = t7_dvar_find(SPOT_SHADOW_DVAR);
    const uintptr_t omni = t7_dvar_find(OMNI_SHADOW_DVAR);
    const uintptr_t filter = t7_dvar_find(SHADOW_FILTER_DVAR);
    const uintptr_t sun = t7_dvar_find(SUN_MIP_DVAR);
    const uintptr_t actors = t7_dvar_find(ACTOR_SHADOW_DVAR);

    if (!dvar_is(spot, T7_DVAR_INT) || !dvar_is(omni, T7_DVAR_INT) || !dvar_is(filter, T7_DVAR_BOOL) || !dvar_is(sun, T7_DVAR_INT))
        return;

    const shadow_level_t& wanted = SHADOW_PC[level - SHADOW_HIGH];

    g_shadow_extra = level == SHADOW_EXTRA;

    if (*(const int32_t*)(spot + T7_DVAR_RESET) != wanted.spot)
        *(volatile int32_t*)(spot + T7_DVAR_RESET) = wanted.spot;

    if (*(const int32_t*)(omni + T7_DVAR_RESET) != wanted.omni)
        *(volatile int32_t*)(omni + T7_DVAR_RESET) = wanted.omni;

    if (*(const uint8_t*)(filter + T7_DVAR_RESET) != wanted.filtering)
        *(volatile uint8_t*)(filter + T7_DVAR_RESET) = wanted.filtering;

    if (*(const uint8_t*)(filter + T7_DVAR_CURRENT) != wanted.filtering)
        *(volatile uint8_t*)(filter + T7_DVAR_CURRENT) = wanted.filtering;

    set_int(SUN_MIP_DVAR, sun, wanted.sun_mip);
    set_int(ACTOR_SHADOW_DVAR, actors, wanted.actors);
}

static uint64_t lighting_pool_room()
{
    const uintptr_t pool_slot = g_base + t7_addr::drawing::lightingGpuPool;
    const uintptr_t used_slot = g_base + t7_addr::drawing::lightingGpuPoolUsed;

    if (!readable(pool_slot, sizeof(uintptr_t)) || !readable(used_slot, sizeof(uint64_t)))
        return 0;

    const uintptr_t pool = *(const uintptr_t*)pool_slot;

    if (!pool || !readable(pool + POOL_LIMIT, sizeof(uint64_t)))
        return 0;

    const uint64_t limit = *(const uint64_t*)(pool + POOL_LIMIT);
    const uint64_t used = *(const uint64_t*)used_slot;

    return limit > used ? limit - used : 0;
}

static uint64_t free_memory()
{
    const uintptr_t slot = g_base + t7_addr::drawing::freeMemoryPages;

    return readable(slot, sizeof(uint64_t)) ? *(const uint64_t*)slot << MEMORY_PAGE_SHIFT : 0;
}

static void fit_extra_shadows(uint8_t* target, const char* what, const char* dvar_name)
{
    int32_t* const width = (int32_t*)(target + TARGET_WIDTH);
    int32_t* const height = (int32_t*)(target + TARGET_HEIGHT);
    const int32_t depth = *(const int32_t*)(target + TARGET_DEPTH);

    if (*width <= 0 || *height <= 0)
        return;

    const uint64_t bytes = (uint64_t)*width * (uint64_t)*height * SHADOW_TEXEL_BYTES * (uint64_t)(depth > 0 ? depth : 1);
    const uint64_t room = lighting_pool_room();
    const uint64_t spare = free_memory();
    const bool menus = in_menus();

    if (!menus && room >= bytes + EXTRA_POOL_MARGIN && spare >= bytes + EXTRA_MEMORY_MARGIN)
        return;

    *width /= 2;
    *height /= 2;

    const uintptr_t dvar = t7_dvar_find(dvar_name);

    if (dvar_is(dvar, T7_DVAR_INT))
        *(volatile int32_t*)(dvar + T7_DVAR_CURRENT) = *width;

    if (!menus)
        log_warning("graphics", "Extra %s do not fit in memory on this map, using %dx%d.", what, *width, *height);
}

static uint64_t R_CreateRenderTarget_d(uint64_t target, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    if (g_shadow_extra && target)
    {
        const uintptr_t from = (uintptr_t)__builtin_return_address(0);

        if (from == g_base + t7_addr::drawing::CG_SpotShadowsReturn)
            fit_extra_shadows((uint8_t*)target, "spot shadows", SPOT_SHADOW_DVAR);
        else if (from == g_base + t7_addr::drawing::CG_OmniShadowsReturn)
            fit_extra_shadows((uint8_t*)target, "omni shadows", OMNI_SHADOW_DVAR);
    }

    return ((hook_passthrough_t)R_CreateRenderTarget_s)(target, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

static uint32_t scale_size(uint32_t size, int percent, uint32_t align)
{
    const uint32_t scaled = (uint32_t)(((uint64_t)size * (uint64_t)percent + 50ull * align) / (100ull * align)) * align;

    return scaled >= align ? scaled : align;
}

static uint64_t R_GetSceneResolutionSlot_d(uint64_t width, uint64_t height, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const int percent = g_render_percent;

    if (percent > 0 && percent != RENDER_FULL && (uintptr_t)__builtin_return_address(0) == g_base + t7_addr::drawing::CG_SceneResolutionReturn)
    {
        width = scale_size((uint32_t)width, percent, RENDER_WIDTH_ALIGN);
        height = scale_size((uint32_t)height, percent, RENDER_HEIGHT_ALIGN);
    }

    return ((hook_passthrough_t)R_GetSceneResolutionSlot_s)(width, height, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);
}

static void apply_samplers()
{
    const int filter = setting_level(T7_GRAPHICS_TEXFILTER, TEXFILTER_LOW, TEXFILTER_HIGH, TEXFILTER_MEDIUM);
    const int quality = setting_level(T7_GRAPHICS_TEXQUALITY, TEXQUALITY_EXTRA, TEXQUALITY_LOW, TEXQUALITY_EXTRA);
    const int key = filter * SAMPLER_KEY_SCALE + quality;

    if (key == g_samplers_applied)
        return;

    if (filter == TEXFILTER_MEDIUM && quality == TEXQUALITY_EXTRA && g_samplers_applied == SAMPLERS_NOTHING_APPLIED)
    {
        g_samplers_applied = key;
        return;
    }

    const uint32_t* const stock = (const uint32_t*)(g_base + t7_addr::drawing::samplerAnisotropy);
    uint8_t* const table = (uint8_t*)(g_base + t7_addr::drawing::gfxSamplerStates);

    if (!readable((uintptr_t)stock, SAMPLER_TYPES * sizeof(uint32_t)) || !readable((uintptr_t)table, (size_t)SAMPLER_STATES * SAMPLER_SIZE))
        return;

    uint32_t ratios[SAMPLER_TYPES];
    uint32_t lods[SAMPLER_TYPES];

    for (int type = 0; type < SAMPLER_TYPES; ++type)
    {
        const uint32_t ratio = stock[type] & SAMPLER_TYPE_MASK;

        ratios[type] = !ratio || filter == TEXFILTER_MEDIUM ? ratio : filter == TEXFILTER_LOW ? ANISO_2X : ANISO_16X;
        lods[type] = ratio ? (uint32_t)quality << MIN_LOD_SHIFT : 0;
    }

    for (int state = 0; state < SAMPLER_STATES; ++state)
    {
        uint8_t* const entry = table + (size_t)state * SAMPLER_SIZE;
        volatile uint32_t* const filter_word = (volatile uint32_t*)entry;
        volatile uint32_t* const lod_word = (volatile uint32_t*)(entry + SAMPLER_WORD_LOD);
        const int type = state & SAMPLER_TYPE_MASK;
        const uint32_t filter_now = *filter_word;
        const uint32_t lod_now = *lod_word;
        const uint32_t filter_next = (filter_now & ~ANISO_MASK) | (ratios[type] << ANISO_SHIFT);
        const uint32_t lod_next = (lod_now & ~MIN_LOD_MASK) | lods[type];

        if (filter_next != filter_now)
            *filter_word = filter_next;

        if (lod_next != lod_now)
            *lod_word = lod_next;
    }

    g_samplers_applied = key;
}

static void apply_aa()
{
    const uintptr_t dvar = t7_dvar_find(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_AA].name);

    if (!dvar_is(dvar, T7_DVAR_ENUM))
        return;

    if (!g_aa_managed)
    {
        const uintptr_t slot = g_base + t7_addr::drawing::aaTechniqueManaged;
        const uintptr_t managed = readable(slot, sizeof(uintptr_t)) ? *(const uintptr_t*)slot : 0;

        if (!dvar_is(managed, T7_DVAR_BOOL))
            return;

        if (!*(const uint8_t*)(managed + T7_DVAR_RESET))
            *(volatile uint8_t*)(managed + T7_DVAR_RESET) = 1;

        if (!*(const uint8_t*)(managed + T7_DVAR_CURRENT))
            t7_dvar_set_bool(managed, true);

        g_aa_managed = true;
    }

    if (g_aa_forced)
        return;

    const int32_t level = *(const int32_t*)(dvar + T7_DVAR_CURRENT);

    g_aa_level = level;
}

static uintptr_t aa_dvar()
{
    const uintptr_t slot = g_base + t7_addr::drawing::aaTechnique;

    return readable(slot, sizeof(uintptr_t)) ? *(const uintptr_t*)slot : 0;
}

static uint64_t Dvar_SetInt_d(HOOK_ARGS)
{
    const uintptr_t aa = a1 ? aa_dvar() : 0;

    if (aa && a1 == aa && (int32_t)a2 != AA_FORCED_LEVEL && (int32_t)a2 >= 0)
        g_aa_level = (int32_t)a2;

    if (aa && a1 == aa && (int32_t)a2 == AA_FORCED_LEVEL && g_aa_managed)
    {
        const int32_t current = *(const int32_t*)(aa + T7_DVAR_CURRENT);

        if (current != AA_FORCED_LEVEL)
            g_aa_level = current;

        g_aa_forced = true;
    }

    return ((hook_passthrough_t)Dvar_SetInt_s)(HOOK_FORWARD);
}

static uint64_t Dvar_Reset_d(HOOK_ARGS)
{
    const uintptr_t aa = a1 ? aa_dvar() : 0;

    if (!aa || a1 != aa || !g_aa_managed)
        return ((hook_passthrough_t)Dvar_Reset_s)(HOOK_FORWARD);

    if (g_aa_forced)
    {
        g_aa_forced = false;

        const int32_t current = *(const int32_t*)(aa + T7_DVAR_CURRENT);

        if (current != AA_FORCED_LEVEL)
            g_aa_level = current;
        else if (g_aa_level >= 0 && g_aa_level != AA_FORCED_LEVEL)
            ((void (*)(uintptr_t, int32_t, int32_t))Dvar_SetInt_s)(aa, g_aa_level, 0);
    }

    return 0;
}

static void apply_gamma()
{
    const uintptr_t video = t7_dvar_find(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_GAMMA].name);

    if (!dvar_is(video, T7_DVAR_ENUM))
        return;

    if (!g_video_default_done)
    {
        g_video_default_done = true;

        if (*(const int32_t*)(video + T7_DVAR_RESET) != VIDEO_REC709)
            *(volatile int32_t*)(video + T7_DVAR_RESET) = VIDEO_REC709;

        if (!g_values[T7_GRAPHICS_GAMMA][0] && *(const int32_t*)(video + T7_DVAR_CURRENT) != VIDEO_REC709)
            t7_dvar_set_int(video, VIDEO_REC709);
    }

    const int level = *(const int32_t*)(video + T7_DVAR_CURRENT) == VIDEO_SRGB ? GAMMA_COMPUTER : GAMMA_HDTV;

    if (level == GAMMA_HDTV && (g_gamma_applied == GAMMA_NOTHING_APPLIED || g_gamma_applied == GAMMA_HDTV))
    {
        g_gamma_applied = GAMMA_HDTV;
        return;
    }

    const uintptr_t dvar = t7_dvar_find(SCENE_GAMMA_DVAR);

    if (!dvar_is(dvar, T7_DVAR_ENUM))
        return;

    if (!g_gamma_stock_known)
    {
        g_gamma_stock = *(const int32_t*)(dvar + T7_DVAR_RESET);
        g_gamma_stock_known = true;
    }

    const int32_t wanted = level == GAMMA_COMPUTER ? SCENE_GAMMA_SRGB : g_gamma_stock;

    if (*(const int32_t*)(dvar + T7_DVAR_RESET) != wanted)
        *(volatile int32_t*)(dvar + T7_DVAR_RESET) = wanted;

    if (*(const int32_t*)(dvar + T7_DVAR_CURRENT) != wanted)
        *(volatile int32_t*)(dvar + T7_DVAR_CURRENT) = wanted;

    g_gamma_applied = level;
}

static int render_count(uintptr_t scene)
{
    const int32_t count = *(const int32_t*)(scene + T7_DVAR_DOMAIN_COUNT);

    return count > 0 && count <= RENDER_LIST_MAX ? count : 0;
}

static void publish_render_list(uintptr_t scene)
{
    const int count = render_count(scene);
    const uintptr_t names = *(const uintptr_t*)(scene + T7_DVAR_DOMAIN_STRINGS);

    if (!count || !readable(names, (size_t)count * sizeof(uintptr_t)))
        return;

    char text[RENDER_LIST_TEXT];
    size_t used = 0;

    text[0] = 0;

    for (int i = 0; i < count; ++i)
    {
        const uintptr_t name = ((const uintptr_t*)names)[i];

        if (!name || !readable(name, 1))
            break;

        const int wrote = snprintf(text + used, sizeof(text) - used, used ? " %.*s" : "%.*s", (int)RENDER_ENTRY_MAX - 2, (const char*)name);

        if (wrote < 0 || (size_t)wrote >= sizeof(text) - used)
            break;

        used += (size_t)wrote;
    }

    if (!strcmp(text, g_render_list))
        return;

    snprintf(g_render_list, sizeof(g_render_list), "%s", text);
    t7_dvar_set(RENDER_LIST_DVAR, text);

    char most[VALUE_MAX];

    snprintf(most, sizeof(most), "%d", t7_render_max());
    t7_dvar_set(RENDER_MAX_DVAR, most);
}

static void apply_render()
{
    const uintptr_t scene = t7_dvar_find(SCENE_RES_DVAR);
    const uintptr_t automatic = t7_dvar_find(AUTO_RES_DVAR);

    if (!dvar_is(scene, T7_DVAR_ENUM) || !dvar_is(automatic, T7_DVAR_ENUM))
        return;

    publish_render_list(scene);

    int level = g_values[T7_GRAPHICS_RENDER][0] ? atoi(g_values[T7_GRAPHICS_RENDER]) : RENDER_DYNAMIC;

    if (level < RENDER_DYNAMIC)
        level = RENDER_DYNAMIC;

    if (level > RENDER_DYNAMIC && level < RENDER_MIN)
        level = RENDER_MIN;

    if (level > t7_render_max())
        level = t7_render_max();

    if (level == RENDER_DYNAMIC && (g_render_applied == RENDER_NOTHING_APPLIED || g_render_applied == RENDER_DYNAMIC))
    {
        g_render_percent = 0;
        g_render_applied = RENDER_DYNAMIC;
        return;
    }

    if (!g_auto_res_stock_known)
    {
        g_auto_res_stock = *(const int32_t*)(automatic + T7_DVAR_RESET);
        g_auto_res_stock_known = true;
    }

    if (level == RENDER_DYNAMIC)
    {
        g_render_percent = 0;

        if (*(const int32_t*)(automatic + T7_DVAR_CURRENT) != g_auto_res_stock)
            *(volatile int32_t*)(automatic + T7_DVAR_CURRENT) = g_auto_res_stock;

        g_render_applied = level;
        return;
    }

    const int percent = level < t7_render_limit() ? level : t7_render_limit();

    if (*(const int32_t*)(automatic + T7_DVAR_CURRENT) != AUTO_RES_OFF)
        *(volatile int32_t*)(automatic + T7_DVAR_CURRENT) = AUTO_RES_OFF;

    if (*(const int32_t*)(scene + T7_DVAR_CURRENT) != SCENE_RES_NATIVE)
        *(volatile int32_t*)(scene + T7_DVAR_CURRENT) = SCENE_RES_NATIVE;

    g_render_percent = percent;

    g_render_applied = level;
}

static bool name_listed(const char* list, const char* name)
{
    const size_t length = strlen(name);

    for (const char* at = list; *at;)
    {
        while (*at == ' ')
            ++at;

        const char* end = at;

        while (*end && *end != ' ')
            ++end;

        if ((size_t)(end - at) == length && !strncmp(at, name, length))
            return true;

        at = end;
    }

    return false;
}

static bool config_path(char* path, size_t size)
{
    return t7_user_file(0, T7_GRAPHICS_FILE, path, size);
}

static bool backup_path(const char* path, char* out, size_t size)
{
    return snprintf(out, size, "%s%s", path, BACKUP_SUFFIX) < (int)size;
}

static int setting_index(const char* name)
{
    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
        if (str_equals_nocase(name, T7_GRAPHICS_SETTINGS[i].name))
            return i;

    return -1;
}

static bool numeric(const char* text)
{
    if (*text == '-')
        ++text;

    if (!*text)
        return false;

    for (; *text; ++text)
        if (*text < '0' || *text > '9')
            return false;

    return true;
}

static void value_text(uintptr_t dvar, char* out, size_t size)
{
    const int32_t type = *(const int32_t*)(dvar + T7_DVAR_TYPE);
    const size_t slot = (*(const uint32_t*)(dvar + T7_DVAR_FLAGS) & T7_DVAR_LATCH) ? T7_DVAR_LATCHED : T7_DVAR_CURRENT;

    if (type == T7_DVAR_ENUM || type == T7_DVAR_INT)
    {
        snprintf(out, size, "%d", (int)*(const int32_t*)(dvar + slot));
        return;
    }

    if (type == T7_DVAR_BOOL)
    {
        snprintf(out, size, "%d", *(const uint8_t*)(dvar + slot) ? 1 : 0);
        return;
    }

    const char* const text = t7_dvar_checked(dvar);

    snprintf(out, size, "%s", text ? text : "");
}

static void enum_index(uintptr_t dvar, char* value, size_t size)
{
    if (!value[0] || numeric(value) || *(const int32_t*)(dvar + T7_DVAR_TYPE) != T7_DVAR_ENUM)
        return;

    const int32_t count = *(const int32_t*)(dvar + T7_DVAR_DOMAIN_COUNT);
    const uintptr_t names = *(const uintptr_t*)(dvar + T7_DVAR_DOMAIN_STRINGS);

    if (count > 0 && names && readable(names, (size_t)count * sizeof(uintptr_t)))
    {
        for (int32_t i = 0; i < count; ++i)
        {
            const char* const name = ((const char* const*)names)[i];

            if (name && readable((uintptr_t)name, 1) && str_equals_nocase(name, value))
            {
                snprintf(value, size, "%d", (int)i);
                return;
            }
        }
    }

    value[0] = 0;
}

static void restore_value(const console_args_t& args, void* user)
{
    if (args.argc < 2)
        return;

    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
    {
        if (!str_equals_nocase(args.argv[0], T7_GRAPHICS_SETTINGS[i].name))
            continue;

        snprintf(g_values[i], sizeof(g_values[i]), "%s", args.argv[1]);
        ++*(int*)user;
    }
}

static void load_values()
{
    char path[256];
    char backup[272];
    int restored = 0;

    g_loaded = true;

    if (!config_path(path, sizeof(path)) || !backup_path(path, backup, sizeof(backup)))
        return;

    if (!file_exists(path) && file_exists(backup))
    {
        if (console_config_each(backup, restore_value, &restored) && restored)
        {
            file_copy(backup, path);
            log_warning("graphics", "%s was missing, restored it from its backup.", T7_GRAPHICS_FILE);
        }

        return;
    }

    if (!console_config_each(path, restore_value, &restored))
        return;

    if (restored)
        output_exec(T7_GRAPHICS_FILE);
}

static void save_values()
{
    char path[256];
    char backup[272];

    if (!config_path(path, sizeof(path)) || !backup_path(path, backup, sizeof(backup)))
        return;

    char text[T7_GRAPHICS_COUNT][LINE_MAX_LENGTH];
    const char* keys[T7_GRAPHICS_COUNT];
    const char* lines[T7_GRAPHICS_COUNT];
    int count = 0;

    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
    {
        if (!g_values[i][0])
            continue;

        snprintf(text[count], sizeof(text[count]), "%s %s", T7_GRAPHICS_SETTINGS[i].name, g_values[i]);
        keys[count] = T7_GRAPHICS_SETTINGS[i].name;
        lines[count] = text[count];
        ++count;
    }

    if (!count)
        return;

    if (!console_config_set_many_in(path, keys, lines, count))
    {
        log_warning("graphics", "Couldn't write %s.", path);
        return;
    }

    if (!file_copy(path, backup))
        log_warning("graphics", "Couldn't write %s.", backup);
}

static const char* owned_default(int setting)
{
    if (setting == T7_GRAPHICS_VOLUMETRIC)
        return is_ps5() ? "3" : "2";

    return T7_GRAPHICS_SETTINGS[setting].fallback;
}

static void make_owned()
{
    if (g_owned_made)
        return;

    g_owned_made = true;

    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
        if (T7_GRAPHICS_SETTINGS[i].fallback && !t7_dvar_find(T7_GRAPHICS_SETTINGS[i].name))
            t7_dvar_set(T7_GRAPHICS_SETTINGS[i].name, g_values[i][0] ? g_values[i] : owned_default(i));
}

static void apply_saved()
{
    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
    {
        if (!g_values[i][0])
            continue;

        const uintptr_t dvar = t7_dvar_find(T7_GRAPHICS_SETTINGS[i].name);

        if (!dvar)
        {
            if (T7_GRAPHICS_SETTINGS[i].fallback)
                t7_dvar_set(T7_GRAPHICS_SETTINGS[i].name, g_values[i]);

            continue;
        }

        if (i == T7_GRAPHICS_AA && g_aa_forced)
            continue;

        enum_index(dvar, g_values[i], sizeof(g_values[i]));

        if (!g_values[i][0])
            continue;

        char live[VALUE_MAX];

        value_text(dvar, live, sizeof(live));

        if (strcmp(live, g_values[i]))
            t7_dvar_set(T7_GRAPHICS_SETTINGS[i].name, g_values[i]);
    }
}

static void apply_all()
{
    update_view();
    mirror_fov();
    apply_split();
    apply_oit();
    apply_volumetric();
    apply_shadows();
    apply_samplers();
    apply_gamma();
    apply_render();
    apply_aa();
}

static void adopt(uint64_t mask)
{
    const bool vsync_was_on = T7_GRAPHICS_VSYNC >= 0 && atoi(g_values[T7_GRAPHICS_VSYNC]) != 0;

    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
    {
        if (!(mask >> i & 1))
            continue;

        const uintptr_t dvar = t7_dvar_find(T7_GRAPHICS_SETTINGS[i].name);

        if (!dvar)
            continue;

        char live[VALUE_MAX];

        if (i == T7_GRAPHICS_AA)
        {
            const int32_t now = *(const int32_t*)(dvar + T7_DVAR_CURRENT);
            const int32_t chosen = (g_aa_forced && now == AA_FORCED_LEVEL && g_aa_level >= 0) ? g_aa_level : now;

            g_aa_level = chosen;
            snprintf(live, sizeof(live), "%d", (int)chosen);
        }
        else
        {
            value_text(dvar, live, sizeof(live));
        }

        if (live[0])
            snprintf(g_values[i], sizeof(g_values[i]), "%s", live);
    }

    if (vsync_was_on && g_values[T7_GRAPHICS_VSYNC][0] && atoi(g_values[T7_GRAPHICS_VSYNC]) == 0 && atoi(g_values[T7_GRAPHICS_MAX_FPS]) != 0)
    {
        t7_dvar_set(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_MAX_FPS].name, "0");
        snprintf(g_values[T7_GRAPHICS_MAX_FPS], sizeof(g_values[T7_GRAPHICS_MAX_FPS]), "%s", "0");
    }

    save_values();
    apply_all();
}

static bool g_fov_typed = false;

void t7_graphics_adopt(const char* name)
{
    int index = name ? setting_index(name) : -1;

    if (index < 0 && name && str_equals_nocase(name, FOV_DVAR))
    {
        g_fov_typed = true;
        index = T7_GRAPHICS_FOV;
    }

    if (index < 0)
        return;

    g_adopt_mask |= 1ull << index;
    g_adopt_frame = g_frames;
}

static bool g_all_written = false;

static void write_all_settings()
{
    if (g_all_written)
        return;

    g_all_written = true;

    for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
    {
        if (g_values[i][0])
            continue;

        const uintptr_t dvar = t7_dvar_find(T7_GRAPHICS_SETTINGS[i].name);

        if (!dvar)
            continue;

        value_text(dvar, g_values[i], sizeof(g_values[i]));
    }

    save_values();
}

static constexpr char AA_PENDING_DVAR[] = "codx_aa_pending";
static constexpr char IN_MATCH_DVAR[] = "codx_in_match";
static int g_in_match_published = -1;

static bool in_match()
{
    const uintptr_t map = g_base + t7_addr::client::currentMap;

    return readable(map, MAP_NAME_SPAN) && ((const char*)map)[0] && strcmp((const char*)map, MENU_MAP);
}

static void apply_pending_aa()
{
    const int match = in_match() ? 1 : 0;

    if (match != g_in_match_published)
    {
        g_in_match_published = match;
        t7_dvar_set(IN_MATCH_DVAR, match ? "1" : "0");
    }

    if (match)
        return;

    const uintptr_t pending = t7_dvar_find(AA_PENDING_DVAR);
    const char* const text = pending ? t7_dvar_string(pending) : nullptr;

    if (!text || !text[0] || text[0] == '-')
        return;

    const int level = atoi(text);

    t7_dvar_set(AA_PENDING_DVAR, "-1");

    if (level < 0 || level > 5)
        return;

    char value[8];

    snprintf(value, sizeof(value), "%d", level);
    t7_dvar_set(T7_GRAPHICS_SETTINGS[T7_GRAPHICS_AA].name, value);
    g_aa_level = level;
    g_adopt_mask |= 1ull << T7_GRAPHICS_AA;
    g_adopt_frame = g_frames;
}

void t7_graphics_frame()
{
    if (++g_frames < FRAMES_BEFORE_START || g_frames % FRAMES_BETWEEN_POLLS)
        return;

    apply_pending_aa();

    if (!g_loaded)
    {
        if (!t7_user_id(0))
            return;

        load_values();
    }

    make_owned();
    write_all_settings();
    update_view();

    const uintptr_t save = t7_dvar_find(SAVE_DVAR);
    const char* const pending = save ? t7_dvar_string(save) : nullptr;

    if (pending && pending[0] && strcmp(pending, "0"))
    {
        char names[NAMES_MAX];

        snprintf(names, sizeof(names), "%s", pending);
        t7_dvar_set(SAVE_DVAR, "0");

        const bool all = atoi(names) != 0;
        uint64_t mask = 0;

        for (int i = 0; i < T7_GRAPHICS_COUNT; ++i)
            if (all || name_listed(names, T7_GRAPHICS_SETTINGS[i].name))
                mask |= 1ull << i;

        adopt(mask);

        return;
    }

    if (g_adopt_mask && g_frames - g_adopt_frame >= ADOPT_DELAY_FRAMES)
    {
        const uint64_t mask = g_adopt_mask;

        g_adopt_mask = 0;

        if (g_fov_typed)
        {
            g_fov_typed = false;
            adopt_typed_fov();
        }

        adopt(mask);

        return;
    }

    apply_saved();
    apply_all();
}

bool t7_graphics_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool limit = patch_code(g_base + t7_addr::client::FrameLimit_SkipBranch + FRAME_LIMIT_OFFSET, FRAME_LIMIT_NOP, sizeof(FRAME_LIMIT_NOP));
    const bool view = HOOK(CG_CalcViewValues, g_base + t7_addr::client::CG_CalcViewValues);
    const bool scene = HOOK(R_GetSceneResolutionSlot, g_base + t7_addr::drawing::R_GetSceneResolutionSlot);
    const bool targets = HOOK(R_CreateRenderTarget, g_base + t7_addr::drawing::R_CreateRenderTarget);
    const bool aa_set = HOOK(Dvar_SetInt, g_base + t7_addr::console::Dvar_SetInt);
    const bool aa_reset = HOOK(Dvar_Reset, g_base + t7_addr::console::Dvar_Reset);

    if (!aa_set || !aa_reset)
        log_warning("graphics", "Anti-aliasing changes may not apply, a hook failed.");

    if (!limit || !view || !scene || !targets)
        log_warning("graphics", "Some graphics settings do not apply, a hook failed.");

    return limit && view && scene && targets;
}
