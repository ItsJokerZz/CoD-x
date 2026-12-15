#include "TITLES/S1/includes.hpp"

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr char GRAPHICS_FILE[] = "graphics.cfg";
static constexpr char SAVE_DVAR[] = "codx_graphics_save";
static constexpr char SAVE_CLEAR[] = "set codx_graphics_save \"\"\n";
static constexpr int FRAMES_BETWEEN_POLLS = 15;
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
    "cg_drawFPS"
};
static constexpr uint32_t DVAR_FLAG_CHEAT = 0x4;
static constexpr char WEAPON_FOV_DVAR[] = "codx_weaponfov";
static constexpr char GUN_FORWARD_DVAR[] = "cg_gun_x";
static constexpr int WEAPON_FOV_MODES = 3;
static constexpr float WEAPON_FOV_SHIFT[WEAPON_FOV_MODES] = { 0.0f, -3.0f, 3.0f };
static constexpr size_t CG_ADS_FRACTION = 1484;
static constexpr char FOV_DVAR[] = "cg_fov";
static constexpr char MAP_DVAR[] = "mapname";
static constexpr char LOBBY_MAP_PREFIX[] = "mp_vlobby";
static constexpr float LOBBY_FOV = 65.0f;
static constexpr char VSYNC_DVAR[] = "r_vsync";
static constexpr char MAX_FPS_DVAR[] = "com_maxfps";
static constexpr int32_t MAX_FPS_UNCAPPED = 0;
static constexpr int SAVE_MAX = 16;
static constexpr size_t NAMES_MAX = 512;
static constexpr size_t NAME_MAX_LENGTH = 64;
static constexpr size_t VALUE_MAX = 64;
static constexpr size_t LINE_MAX_LENGTH = 160;

static char g_waiting[NAMES_MAX] = {};
static float g_chosen_fov = 0.0f;
static uintptr_t g_save_dvar = 0;
static constexpr uint32_t CG_CLIENTS_MAX = 2;
static constexpr size_t CG_CLIENT_SIZE = 1595008;
static constexpr size_t CG_FOV_OVERRIDE = 614432;
static int g_frames = 0;
static bool g_prepared = false;
static uintptr_t g_vsync_dvar = 0;
static uintptr_t g_max_fps_dvar = 0;
static int g_vsync_seen = -1;
static bool g_gun_moved = false;
static uintptr_t g_gun_dvar = 0;
static uintptr_t g_weapon_dvar = 0;
static int g_weapon_mode = 0;
static uintptr_t g_fov_dvar = 0;
static uintptr_t g_map_dvar = 0;
static void* CG_CalcFov_s = nullptr;
static void* Dvar_SetFromStringByNameFromSource_s = nullptr;
static constexpr int DVAR_SOURCE_SERVER = 4;
static const char* const PLAYER_FOV_DVARS[] = { "cg_fov", "cg_fovScale" };
static int g_server_fov_refused = 0;
static void* CG_PlayBoltedEffect_s = nullptr;
static uintptr_t g_view_effect_return = 0;

static constexpr float VIEW_EFFECT_STOCK_FOV = 65.0f;
static constexpr float VIEW_EFFECT_OVERSCALE = 1.75f;
static constexpr float DEGREES_TO_HALF_RADIANS = 3.14159265f / 360.0f;
static constexpr size_t FX_DEF_ELEMS = 0x38;
static constexpr size_t FX_DEF_COUNTS = 0x10;
static constexpr int FX_DEF_COUNT_KINDS = 3;
static constexpr size_t FX_ELEM_SIZE = 0x140;
static constexpr size_t FX_ELEM_TYPE = 180;
static constexpr size_t FX_ELEM_VIS_INTERVALS = 184;
static constexpr size_t FX_ELEM_VIS_SAMPLES = 200;
static constexpr uint8_t FX_ELEM_LAST_SPRITE = 2;
static constexpr size_t FX_VIS_SAMPLE_SIZE = 112;
static constexpr size_t FX_VIS_BASE_SIZE = 36;
static constexpr size_t FX_VIS_AMPLITUDE_SIZE = 92;
static constexpr int FX_ELEMS_MAX = 32;
static constexpr int VIEW_EFFECTS_MAX = 32;
static constexpr int VIEW_EFFECT_FLOATS = 512;

struct view_effect_t
{
    uintptr_t def;
    uintptr_t name;
    int count;
    float scale;
    float original[VIEW_EFFECT_FLOATS];
};

static view_effect_t g_view_effects[VIEW_EFFECTS_MAX];
static int g_view_effect_count = 0;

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

static bool graphics_save_pending()
{
    if (g_waiting[0])
        return true;

    if (!g_save_dvar)
        g_save_dvar = iw_dvar_find(SAVE_DVAR);

    char names[NAMES_MAX];

    return g_save_dvar && iw_dvar_text(g_save_dvar, IW_DVAR_CURRENT, names, sizeof(names)) && names[0];
}

static void hold_chosen_fov(uint32_t local_client, volatile float* slot)
{
    const float chosen = g_chosen_fov;

    if (!(chosen > 1.0f && chosen < 179.0f) || *slot == chosen || fov_override_active(local_client) || graphics_save_pending())
        return;

    *slot = chosen;
}

static uintptr_t Dvar_SetFromStringByNameFromSource_d(const char* name, const char* value, int source)
{
    if (source == DVAR_SOURCE_SERVER && name)
    {
        for (const char* own : PLAYER_FOV_DVARS)
        {
            if (strcasecmp(name, own))
                continue;

            if (g_server_fov_refused++ < 4)
                printf("[graphics] the server tried to set %s to %s, your own setting stays\n", own, value ? value : "");

            return iw_dvar_find(own);
        }
    }

    return ((uintptr_t (*)(const char*, const char*, int))Dvar_SetFromStringByNameFromSource_s)(name, value, source);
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

template <typename visit_t>
static int each_sprite_size(uintptr_t def, visit_t visit)
{
    const uintptr_t elems = *(const uintptr_t*)(def + FX_DEF_ELEMS);

    if (!elems)
        return 0;

    int total = 0;

    for (int kind = 0; kind < FX_DEF_COUNT_KINDS; ++kind)
        total += *(const int32_t*)(def + FX_DEF_COUNTS + kind * sizeof(int32_t));

    if (total <= 0 || total > FX_ELEMS_MAX)
        return 0;

    int floats = 0;

    for (int i = 0; i < total; ++i)
    {
        const uintptr_t elem = elems + (size_t)i * FX_ELEM_SIZE;

        if (*(const uint8_t*)(elem + FX_ELEM_TYPE) > FX_ELEM_LAST_SPRITE)
            continue;

        const uintptr_t samples = *(const uintptr_t*)(elem + FX_ELEM_VIS_SAMPLES);

        if (!samples)
            continue;

        const int sample_count = *(const uint8_t*)(elem + FX_ELEM_VIS_INTERVALS) + 1;

        for (int sample = 0; sample < sample_count; ++sample)
        {
            float* const base = (float*)(samples + (size_t)sample * FX_VIS_SAMPLE_SIZE + FX_VIS_BASE_SIZE);
            float* const amplitude = (float*)(samples + (size_t)sample * FX_VIS_SAMPLE_SIZE + FX_VIS_AMPLITUDE_SIZE);

            if (floats + 4 > VIEW_EFFECT_FLOATS)
                return floats;

            visit(floats++, base[0]);
            visit(floats++, base[1]);
            visit(floats++, amplitude[0]);
            visit(floats++, amplitude[1]);
        }
    }

    return floats;
}

static view_effect_t* view_effect(uintptr_t def)
{
    const uintptr_t name = *(const uintptr_t*)def;
    view_effect_t* saved = nullptr;

    for (int i = 0; i < g_view_effect_count && !saved; ++i)
    {
        if (g_view_effects[i].def != def)
            continue;

        if (g_view_effects[i].name == name)
            return &g_view_effects[i];

        saved = &g_view_effects[i];
    }

    if (!saved)
    {
        if (g_view_effect_count >= VIEW_EFFECTS_MAX)
            return nullptr;

        saved = &g_view_effects[g_view_effect_count++];
    }

    saved->def = def;
    saved->name = name;
    saved->scale = 1.0f;
    saved->count = each_sprite_size(def, [saved](int index, float& value) { saved->original[index] = value; });

    return saved;
}

static void scale_view_effect(uint32_t local_client, uintptr_t def)
{
    if (!def || !readable(def + FX_DEF_ELEMS, sizeof(uintptr_t)))
        return;

    view_effect_t* const saved = view_effect(def);

    if (!saved || saved->count <= 0)
        return;

    const float fov = ((calc_fov_t)CG_CalcFov_s)(local_client);

    if (!(fov > 1.0f && fov < 179.0f))
        return;

    const float widen = tanf(fov * DEGREES_TO_HALF_RADIANS) / tanf(VIEW_EFFECT_STOCK_FOV * DEGREES_TO_HALF_RADIANS);
    const float scale = widen > 1.0f ? 1.0f + (widen - 1.0f) * VIEW_EFFECT_OVERSCALE : 1.0f;

    if (fabsf(scale - saved->scale) < 0.001f)
        return;

    saved->scale = scale;
    each_sprite_size(def, [saved, scale](int index, float& value) { value = saved->original[index] * scale; });
}

static uint64_t CG_PlayBoltedEffect_d(uint32_t local_client, uintptr_t effect, uint32_t dobj, uint32_t bone, uint32_t flags)
{
    if ((uintptr_t)__builtin_return_address(0) == g_view_effect_return)
        scale_view_effect(local_client, effect);

    return ((play_bolted_effect_t)CG_PlayBoltedEffect_s)(local_client, effect, dobj, bone, flags);
}
static void save_names(char* names)
{
    char path[256];

    if (!s1_user_file(GRAPHICS_FILE, path, sizeof(path)))
    {
        printf("[graphics] no user %s to save the video settings to\n", GRAPHICS_FILE);
        return;
    }

    static char keys[SAVE_MAX][NAME_MAX_LENGTH];
    static char lines[SAVE_MAX][LINE_MAX_LENGTH];
    const char* key_list[SAVE_MAX];
    const char* line_list[SAVE_MAX];
    int count = 0;

    char* next = names;

    while (*next && count < SAVE_MAX)
    {
        while (*next == ' ')
            ++next;

        char* const name = next;

        while (*next && *next != ' ')
            ++next;

        if (*next)
            *next++ = 0;

        if (!name[0])
            continue;

        const uintptr_t dvar = iw_dvar_find(name);
        char value[VALUE_MAX];

        if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, value, sizeof(value)))
            continue;

        if (strcmp(name, FOV_DVAR) == 0)
            g_chosen_fov = (float)atof(value);

        str_copy(keys[count], sizeof(keys[count]), name);
        snprintf(lines[count], sizeof(lines[count]), "%s \"%s\"", name, value);
        key_list[count] = keys[count];
        line_list[count] = lines[count];
        ++count;
    }

    if (!count)
        return;

    if (!console_config_set_many_in(path, key_list, line_list, count))
        printf("[graphics] the video settings could not be saved to %s\n", GRAPHICS_FILE);
}

void s1_graphics_prepare()
{
    if (g_prepared)
        return;

    g_prepared = true;

    for (const char* const name : VIDEO_DVARS)
    {
        const uintptr_t dvar = iw_dvar_find(name);

        if (dvar && (*(const uint32_t*)(dvar + IW_DVAR_FLAGS) & DVAR_FLAG_CHEAT))
            *(uint32_t*)(dvar + IW_DVAR_FLAGS) &= ~DVAR_FLAG_CHEAT;
    }

    if (!HOOK(CG_CalcFov, (uintptr_t)get_base_address() + s1_addr::net::CG_CalcFov))
        printf("[graphics] the lobby field of view could not be held at stock, it follows cg_fov\n");

    if (!HOOK(Dvar_SetFromStringByNameFromSource, (uintptr_t)get_base_address() + s1_addr::console::Dvar_SetFromStringByNameFromSource))
        printf("[graphics] server field of view changes could not be blocked\n");

    g_view_effect_return = (uintptr_t)get_base_address() + s1_addr::client::CG_ExoMoveEvent_viewEffectReturn;

    if (!HOOK(CG_PlayBoltedEffect, (uintptr_t)get_base_address() + s1_addr::client::CG_PlayBoltedEffect))
        printf("[graphics] exo screen blur could not be hooked, it shows as a box at wide field of view\n");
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
    int queued = 0;

    if (!s1_user_file(GRAPHICS_FILE, path, sizeof(path)))
        return;

    console_config_each(path, read_chosen_fov, nullptr);

    if (console_config_load(path, &queued))
        printf("[graphics] %d video setting(s) loaded from %s\n", queued, GRAPHICS_FILE);
}

static void follow_vsync()
{
    if (!g_vsync_dvar)
        g_vsync_dvar = iw_dvar_find(VSYNC_DVAR);

    if (!g_max_fps_dvar)
        g_max_fps_dvar = iw_dvar_find(MAX_FPS_DVAR);

    if (!g_vsync_dvar || !g_max_fps_dvar || *(const int8_t*)(g_vsync_dvar + IW_DVAR_TYPE) != IW_DVAR_BOOL || *(const int8_t*)(g_max_fps_dvar + IW_DVAR_TYPE) != IW_DVAR_INT)
        return;

    const int vsync = *(const uint8_t*)(g_vsync_dvar + IW_DVAR_CURRENT) ? 1 : 0;
    const int seen = g_vsync_seen;

    g_vsync_seen = vsync;

    if (seen != 1 || vsync)
        return;

    *(int32_t*)(g_max_fps_dvar + IW_DVAR_CURRENT) = MAX_FPS_UNCAPPED;

    const size_t used = strlen(g_waiting);

    if (!strstr(g_waiting, MAX_FPS_DVAR) && used + sizeof(MAX_FPS_DVAR) + 1 < sizeof(g_waiting))
        snprintf(g_waiting + used, sizeof(g_waiting) - used, "%s%s", used ? " " : "", MAX_FPS_DVAR);
}

static void read_weapon_mode()
{
    if (!g_weapon_dvar)
        g_weapon_dvar = iw_dvar_find(WEAPON_FOV_DVAR);

    char value[VALUE_MAX];

    if (!g_weapon_dvar || !iw_dvar_text(g_weapon_dvar, IW_DVAR_CURRENT, value, sizeof(value)))
        return;

    const int mode = atoi(value);

    g_weapon_mode = mode >= 0 && mode < WEAPON_FOV_MODES ? mode : 0;
}

static float ads_fraction()
{
    const uintptr_t clients = *(const uintptr_t*)((uintptr_t)get_base_address() + s1_addr::client::cgArray);

    if (!clients || !readable(clients + CG_ADS_FRACTION, sizeof(float)))
        return 0.0f;

    const float ads = *(const float*)(clients + CG_ADS_FRACTION);

    if (!(ads >= 0.0f))
        return 0.0f;

    return ads > 1.0f ? 1.0f : ads;
}

static void update_gun()
{
    if (!g_weapon_mode && !g_gun_moved)
        return;

    if (!g_gun_dvar)
        g_gun_dvar = iw_dvar_find(GUN_FORWARD_DVAR);

    if (!g_gun_dvar || *(const int8_t*)(g_gun_dvar + IW_DVAR_TYPE) != IW_DVAR_FLOAT)
        return;

    const float value = g_weapon_mode ? (1.0f - ads_fraction()) * WEAPON_FOV_SHIFT[g_weapon_mode] : 0.0f;
    volatile float* const slot = (volatile float*)(g_gun_dvar + IW_DVAR_CURRENT);

    if (*slot != value)
        *slot = value;

    g_gun_moved = g_weapon_mode != 0;
}

void s1_graphics_frame()
{
    if (!iw_console_ready())
        return;

    update_gun();

    if (++g_frames < FRAMES_BETWEEN_POLLS)
        return;

    g_frames = 0;

    read_weapon_mode();
    follow_vsync();

    if (g_waiting[0])
    {
        save_names(g_waiting);
        g_waiting[0] = 0;
    }

    const uintptr_t dvar = iw_dvar_find(SAVE_DVAR);
    char names[NAMES_MAX];

    if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, names, sizeof(names)) || !names[0])
        return;

    str_copy(g_waiting, sizeof(g_waiting), names);
    ((cbuf_add_text_t)((uintptr_t)get_base_address() + s1_addr::console::Cbuf_AddText))(0, SAVE_CLEAR);
}
