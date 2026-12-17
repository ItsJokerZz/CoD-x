#include "TITLES/H1/includes.hpp"

static constexpr uint64_t DVAR_SOURCE_SERVER_COMMAND = 3;
static constexpr uint64_t DVAR_SOURCE_SERVER = 4;
static constexpr int REFUSED_REPORTS = 4;
static constexpr uint32_t DVAR_SAVED = 0x1;
static const char* const PLAYER_FOV_DVARS[] = { "cg_fov", "cg_fovScale", "cg_fovMin" };
static constexpr int PLAYER_FOV_COUNT = (int)(sizeof(PLAYER_FOV_DVARS) / sizeof(PLAYER_FOV_DVARS[0]));

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr char GRAPHICS_FILE[] = "graphics.cfg";
static constexpr char SAVE_DVAR[] = "codx_graphics_save";
static constexpr char SAVE_CLEAR[] = "set codx_graphics_save \"\"\n";
static constexpr char FIRST_SAVE[] = "set codx_graphics_new 1\n";
static constexpr int FRAMES_BETWEEN_POLLS = 15;
static constexpr char VSYNC_DVAR[] = "r_vsync";
static constexpr char MAX_FPS_DVAR[] = "com_maxfps";
static constexpr char MAX_FPS_UNCAPPED[] = "0";
static constexpr int SAVE_MAX = 32;
static constexpr size_t NAMES_MAX = 768;
static constexpr size_t NAME_MAX_LENGTH = 64;
static constexpr size_t VALUE_MAX = 64;
static constexpr size_t LINE_MAX_LENGTH = 160;

static constexpr char RED_DOT_DVAR[] = "r_redDotBrightnessScale";
static constexpr char RED_DOT_DEFAULT[] = "1";
static constexpr char LATENCY_DVAR[] = "cg_infobar_ping";
static constexpr char LATENCY_DEFAULT[] = "0";
static constexpr char MAP_DVAR[] = "mapname";
static constexpr char SCALE_DVAR[] = "codx_render_scale";
static constexpr char SCALE_DEFAULT[] = "100";
static constexpr int SCALE_MIN = 25;
static constexpr int SCALE_MAX = 200;
static constexpr int SCALE_MAX_BASE = 100;
static constexpr int RENDER_WIDTH = 1920;
static constexpr int RENDER_HEIGHT = 1080;
static constexpr int RENDER_ALIGN = 8;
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

static bool read_value(const char* name, char* out, size_t size);

static volatile uint32_t g_red_dot_bits = 0;
static volatile bool g_red_dot_ready = false;
static char g_waiting[NAMES_MAX] = {};
static int g_frames = 0;
static int g_vsync_seen = -1;
static void* Dvar_SetVariant_s = nullptr;
static uintptr_t g_fov_dvars[PLAYER_FOV_COUNT] = {};
static int g_refused = 0;
static bool g_saved = false;

extern "C" int sceKernelIsNeoMode();

static void read_saved_scale(const console_args_t& args, void* user)
{
    if (args.argc >= 2 && str_equals_nocase(args.argv[0], SCALE_DVAR))
        *(int*)user = atoi(args.argv[1]);
}

static int32_t render_size(int full, int percent)
{
    const int size = (full * percent / 100 + RENDER_ALIGN / 2) / RENDER_ALIGN * RENDER_ALIGN;
    return size < RENDER_ALIGN ? RENDER_ALIGN : size;
}

static uintptr_t pick_render_size(hook_context_t*)
{
    char path[256];
    int percent = 0;

    if (h1_user_file(GRAPHICS_FILE, path, sizeof(path)))
        console_config_each(path, read_saved_scale, &percent);

    if (percent <= 0)
        return 0;

    const int most = sceKernelIsNeoMode() ? SCALE_MAX : SCALE_MAX_BASE;

    if (percent < SCALE_MIN)
        percent = SCALE_MIN;

    if (percent > most)
        percent = most;

    const int32_t width = render_size(RENDER_WIDTH, percent);
    const int32_t height = render_size(RENDER_HEIGHT, percent);
    const uintptr_t base = (uintptr_t)get_base_address();
    int32_t* const sizes[] = { (int32_t*)(base + h1_addr::drawing::renderModeSize), (int32_t*)(base + h1_addr::drawing::renderSize) };

    for (int32_t* size : sizes)
    {
        size[0] = width;
        size[1] = height;
    }

    printf("[graphics] render resolution %d%% (%dx%d)\n", percent, width, height);
    return 0;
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

static const char* player_fov_dvar(uintptr_t dvar)
{
    for (int i = 0; i < PLAYER_FOV_COUNT; ++i)
    {
        if (!g_fov_dvars[i])
            g_fov_dvars[i] = iw_dvar_find(PLAYER_FOV_DVARS[i]);

        if (g_fov_dvars[i] && g_fov_dvars[i] == dvar)
            return PLAYER_FOV_DVARS[i];
    }

    return nullptr;
}

static uint64_t Dvar_SetVariant_d(HOOK_ARGS)
{
    if (!g_saved)
        save_fov_dvars();

    if (a1 && (uintptr_t)__builtin_return_address(0) == (uintptr_t)get_base_address() + h1_addr::drawing::CG_RegisterDvars_fovReset && player_fov_dvar((uintptr_t)a1))
        return 0;

    if ((a3 == DVAR_SOURCE_SERVER_COMMAND || a3 == DVAR_SOURCE_SERVER) && a1)
    {
        const char* const own = player_fov_dvar((uintptr_t)a1);

        if (own)
        {
            if (g_refused++ < REFUSED_REPORTS)
                printf("[graphics] the server tried to change %s, your own setting stays\n", own);

            return 0;
        }
    }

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
    char value[VALUE_MAX];

    if (!read_value(RED_DOT_DVAR, value, sizeof(value)))
        return;

    float scale = (float)atof(value);

    if (scale < RED_DOT_MIN)
        scale = RED_DOT_MIN;

    if (scale > RED_DOT_MAX)
        scale = RED_DOT_MAX;

    float range = RED_DOT_RANGE;
    char map[VALUE_MAX];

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

bool h1_graphics_install()
{
    if (!hook_mid("redDotHighlightRange", (uintptr_t)get_base_address() + h1_addr::drawing::redDotHighlightRange, red_dot_range))
        printf("[graphics] the red dot hook could not be installed, red dot brightness stays the game's\n");

    if (!patch_jump((uintptr_t)get_base_address() + h1_addr::drawing::RB_CopyCompressedScene_pickShader, (uintptr_t)get_base_address() + h1_addr::drawing::RB_CopyCompressedScene_fallback))
        printf("[graphics] the scene copy fallback could not be installed, render resolutions other than 100%% may crash\n");

    if (!hook_mid("R_SetRenderSize", (uintptr_t)get_base_address() + h1_addr::drawing::R_SetRenderSize, pick_render_size))
        printf("[graphics] the render resolution hook could not be installed, resolution stays the game's\n");


    if (!HOOK(Dvar_SetVariant, (uintptr_t)get_base_address() + h1_addr::console::Dvar_SetVariant))
    {
        printf("[graphics] the dvar setter could not be hooked, servers can change your field of view\n");
        return false;
    }

    return true;
}

static bool read_value(const char* name, char* out, size_t size)
{
    const uintptr_t dvar = iw_dvar_find(name);

    return dvar && iw_dvar_text(dvar, IW_DVAR_CURRENT, out, size);
}

static void save_names(char* names)
{
    char path[256];

    if (!h1_user_file(GRAPHICS_FILE, path, sizeof(path)))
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

        char value[VALUE_MAX];

        if (!name[0] || !read_value(name, value, sizeof(value)))
            continue;

        str_copy(keys[count], sizeof(keys[count]), name);
        snprintf(lines[count], sizeof(lines[count]), "%s \"%s\"", name, value);
        key_list[count] = keys[count];
        line_list[count] = lines[count];
        ++count;
    }

    if (count && !console_config_set_many_in(path, key_list, line_list, count))
        printf("[graphics] the video settings could not be saved to %s\n", GRAPHICS_FILE);
}

struct saved_value_t
{
    const char* name;
    char        value[VALUE_MAX];
};

static void read_saved_value(const console_args_t& args, void* user)
{
    saved_value_t* const saved = (saved_value_t*)user;

    if (args.argc >= 2 && str_equals_nocase(args.argv[0], saved->name))
        str_copy(saved->value, sizeof(saved->value), args.argv[1]);
}

static void create_dvar(const char* path, const char* name, const char* value)
{
    if (iw_dvar_find(name))
        return;

    saved_value_t saved = { name, {} };

    if (path)
        console_config_each(path, read_saved_value, &saved);

    char line[LINE_MAX_LENGTH];
    snprintf(line, sizeof(line), "set %s \"%s\"\n", name, saved.value[0] ? saved.value : value);
    ((cbuf_add_text_t)((uintptr_t)get_base_address() + h1_addr::console::Cbuf_AddText))(0, line);
}

void h1_graphics_load()
{
    char path[256];
    int queued = 0;
    const bool found = h1_user_file(GRAPHICS_FILE, path, sizeof(path)) && file_exists(path);

    create_dvar(found ? path : nullptr, RED_DOT_DVAR, RED_DOT_DEFAULT);
    create_dvar(found ? path : nullptr, LATENCY_DVAR, LATENCY_DEFAULT);
    create_dvar(found ? path : nullptr, SCALE_DVAR, SCALE_DEFAULT);

    if (!found)
    {
        iw_cbuf_add(FIRST_SAVE);
        return;
    }

    if (console_config_load(path, &queued))
        printf("[graphics] %d video setting(s) loaded from %s\n", queued, GRAPHICS_FILE);
}

static void wait_to_save(const char* name)
{
    const size_t used = strlen(g_waiting);

    if (!strstr(g_waiting, name) && used + strlen(name) + 2 < sizeof(g_waiting))
        snprintf(g_waiting + used, sizeof(g_waiting) - used, "%s%s", used ? " " : "", name);
}

static void follow_vsync()
{
    char value[VALUE_MAX];

    if (!read_value(VSYNC_DVAR, value, sizeof(value)))
        return;

    const int vsync = atoi(value) ? 1 : 0;
    const int seen = g_vsync_seen;

    g_vsync_seen = vsync;

    if (seen != 1 || vsync || !iw_dvar_find(MAX_FPS_DVAR))
        return;

    h1_dvar_set_string(MAX_FPS_DVAR, MAX_FPS_UNCAPPED);
    wait_to_save(MAX_FPS_DVAR);
}

void h1_graphics_frame()
{
    if (!iw_console_ready())
        return;

    if (++g_frames < FRAMES_BETWEEN_POLLS)
        return;

    g_frames = 0;

    follow_vsync();
    update_red_dot();

    if (g_waiting[0])
    {
        save_names(g_waiting);
        g_waiting[0] = 0;
    }

    char names[NAMES_MAX];

    if (!read_value(SAVE_DVAR, names, sizeof(names)) || !names[0])
        return;

    str_copy(g_waiting, sizeof(g_waiting), names);
    ((cbuf_add_text_t)((uintptr_t)get_base_address() + h1_addr::console::Cbuf_AddText))(0, SAVE_CLEAR);
}
