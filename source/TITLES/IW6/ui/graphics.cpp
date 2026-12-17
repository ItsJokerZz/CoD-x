#include "TITLES/IW6/includes.hpp"

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr char SAVE_DVAR[] = "codx_graphics_save";
static constexpr char SAVE_CLEAR[] = "set codx_graphics_save \"\"\n";
static constexpr char FIRST_SAVE[] = "set codx_graphics_new 1\n";
static constexpr int FRAMES_BETWEEN_POLLS = 15;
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
    "sm_enable"
};
static constexpr uint32_t DVAR_FLAG_CHEAT = 0x4;
static constexpr char WEAPON_FOV_DVAR[] = "codx_weaponfov";
static constexpr char GUN_FORWARD_DVAR[] = "cg_gun_x";
static constexpr int WEAPON_FOV_MODES = 3;
static constexpr float WEAPON_FOV_SHIFT[WEAPON_FOV_MODES] = { 0.0f, -3.0f, 3.0f };
static constexpr size_t CG_ADS_FRACTION = 1060;
static constexpr char VSYNC_DVAR[] = "r_vsync";
static constexpr char MAX_FPS_DVAR[] = "com_maxfps";
static constexpr int32_t MAX_FPS_UNCAPPED = 0;
static constexpr int SAVE_MAX = 16;
static constexpr size_t NAMES_MAX = 512;
static constexpr size_t NAME_MAX_LENGTH = 64;
static constexpr size_t VALUE_MAX = 64;
static constexpr size_t LINE_MAX_LENGTH = 160;

static int g_frames = 0;
static bool g_prepared = false;
static bool g_gun_moved = false;
static uintptr_t g_gun_dvar = 0;
static uintptr_t g_weapon_dvar = 0;
static int g_weapon_mode = 0;
static uintptr_t g_vsync_dvar = 0;
static uintptr_t g_max_fps_dvar = 0;
static int g_vsync_seen = -1;
static char g_waiting[NAMES_MAX] = {};
static void* Dvar_SetFromStringByNameFromSource_s = nullptr;
static constexpr int DVAR_SOURCE_SERVER = 4;
static const char* const PLAYER_FOV_DVARS[] = { "cg_fov", "cg_fovScale" };
static int g_server_fov_refused = 0;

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

static void save_names(char* names)
{
    char path[256];

    if (!iw6_user_file(IW6_GRAPHICS_FILE, path, sizeof(path)))
    {
        printf("[graphics] no user %s to save the video settings to\n", IW6_GRAPHICS_FILE);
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

        str_copy(keys[count], sizeof(keys[count]), name);
        snprintf(lines[count], sizeof(lines[count]), "%s \"%s\"", name, value);
        key_list[count] = keys[count];
        line_list[count] = lines[count];
        ++count;
    }

    if (!count)
        return;

    if (!console_config_set_many_in(path, key_list, line_list, count))
        printf("[graphics] the video settings could not be saved to %s\n", IW6_GRAPHICS_FILE);
}

void iw6_graphics_prepare()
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

    if (!HOOK(Dvar_SetFromStringByNameFromSource, (uintptr_t)get_base_address() + iw6_addr::console::Dvar_SetFromStringByNameFromSource))
        printf("[graphics] server field of view changes could not be blocked\n");
}

void iw6_graphics_load()
{
    char path[256];
    int queued = 0;

    if (!iw6_user_file(IW6_GRAPHICS_FILE, path, sizeof(path)))
        return;

    if (!file_exists(path))
    {
        iw_cbuf_add(FIRST_SAVE);
        return;
    }

    if (console_config_load(path, &queued))
        printf("[graphics] %d video setting(s) queued from %s\n", queued, IW6_GRAPHICS_FILE);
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
    const uintptr_t clients = *(const uintptr_t*)((uintptr_t)get_base_address() + iw6_addr::client::cgArray);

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

void iw6_graphics_frame()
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
    ((cbuf_add_text_t)((uintptr_t)get_base_address() + iw6_addr::console::Cbuf_AddText))(0, SAVE_CLEAR);
}
