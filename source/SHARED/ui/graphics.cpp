#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/config.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/ui/graphics.hpp"
#include "SHARED/ui/render_scale.hpp"
#include <vector>

static constexpr char GRAPHICS_FILE[] = "graphics.cfg";
static constexpr char SAVE_DVAR[] = "codx_graphics_save";
static constexpr char SAVE_CLEAR[] = "set codx_graphics_save \"\"\n";
static constexpr char FIRST_SAVE[] = "set codx_graphics_new 1\n";
static constexpr int FRAMES_BETWEEN_POLLS = 15;
static constexpr char WEAPON_FOV_DVAR[] = "codx_weaponfov";
static constexpr char GUN_FORWARD_DVAR[] = "cg_gun_x";
static constexpr int WEAPON_FOV_MODES = 3;
static constexpr float WEAPON_FOV_SHIFT[WEAPON_FOV_MODES] = { 0.0f, -3.0f, 3.0f };
static constexpr char VSYNC_DVAR[] = "r_vsync";
static constexpr char MAX_FPS_DVAR[] = "com_maxfps";
static constexpr int DVAR_SOURCE_SERVER = 4;
static const char* const PLAYER_FOV_DVARS[] = { "cg_fov", "cg_fovScale" };
static constexpr size_t LINE_MAX_LENGTH = 160;

static const iw_graphics_t* g_title = nullptr;
static char g_waiting[IW_GRAPHICS_NAMES] = {};
static int g_frames = 0;
static int g_vsync_seen = -1;
static bool g_gun_moved = false;
static uintptr_t g_save_dvar = 0;
static uintptr_t g_gun_dvar = 0;
static int g_weapon_mode = 0;
static void* Dvar_SetFromStringByNameFromSource_s = nullptr;

static bool read_value(const char* name, char* out, size_t size)
{
    const uintptr_t dvar = iw_dvar_find(name);

    return dvar && iw_dvar_text(dvar, IW_DVAR_CURRENT, out, size);
}

static uintptr_t Dvar_SetFromStringByNameFromSource_d(const char* name, const char* value, int source)
{
    if (source == DVAR_SOURCE_SERVER && name)
        for (const char* own : PLAYER_FOV_DVARS)
            if (!strcasecmp(name, own))
                return iw_dvar_find(own);

    return ((uintptr_t (*)(const char*, const char*, int))Dvar_SetFromStringByNameFromSource_s)(name, value, source);
}

void iw_graphics_use(const iw_graphics_t* title)
{
    g_title = title;
}

void iw_graphics_uncheat(const char* const* names, int count)
{
    for (int i = 0; i < count; ++i)
    {
        const uintptr_t dvar = iw_dvar_find(names[i]);

        if (dvar)
            *(uint32_t*)(dvar + IW_DVAR_FLAGS) &= ~DVAR_FLAG_CHEAT;
    }
}

void iw_graphics_keep_fov(uintptr_t address)
{
    if (!HOOK(Dvar_SetFromStringByNameFromSource, address))
        log_warning("graphics", "servers can change your field of view, the dvar setter could not be hooked");
}

bool iw_graphics_path(char* out, size_t size)
{
    return iw_user_file(GRAPHICS_FILE, out, size);
}

struct saved_value_t
{
    const char* name;
    char        value[IW_GRAPHICS_VALUE];
};

static void read_saved_value(const console_args_t& args, void* user)
{
    saved_value_t* const saved = (saved_value_t*)user;

    if (args.argc >= 2 && str_equals_nocase(args.argv[0], saved->name))
        str_copy(saved->value, sizeof(saved->value), args.argv[1]);
}

void iw_graphics_own_dvar(const char* path, const char* name, const char* value)
{
    if (iw_dvar_find(name))
        return;

    saved_value_t saved = { name, {} };

    if (path)
        console_config_each(path, read_saved_value, &saved);

    char line[LINE_MAX_LENGTH];
    snprintf(line, sizeof(line), "set %s \"%s\"\n", name, saved.value[0] ? saved.value : value);
    iw_cbuf_add(line);
}

void iw_graphics_load(const char* path)
{
    if (path)
        console_config_load(path);
    else
        iw_cbuf_add(FIRST_SAVE);
}

static void save_names(char* names)
{
    char path[256];

    if (!iw_graphics_path(path, sizeof(path)))
    {
        log_warning("graphics", "the video settings could not be saved, no user is signed in");
        return;
    }

    std::vector<const char*> keys;
    std::vector<std::string> lines;
    std::vector<const char*> line_list;
    char* next = names;

    while (*next)
    {
        while (*next == ' ')
            ++next;

        char* const name = next;

        while (*next && *next != ' ')
            ++next;

        if (*next)
            *next++ = 0;

        char value[IW_GRAPHICS_VALUE];

        if (!name[0] || !read_value(name, value, sizeof(value)))
            continue;

        if (g_title->saved)
            g_title->saved(name, value);

        keys.push_back(name);
        lines.push_back(std::string(name) + " \"" + value + "\"");
    }

    for (const std::string& line : lines)
        line_list.push_back(line.c_str());

    if (!keys.empty() && !console_config_set_many_in(path, keys.data(), line_list.data(), (int)keys.size()))
        log_warning("graphics", "the video settings could not be saved to %s", path);
}

bool iw_graphics_save_pending()
{
    if (g_waiting[0])
        return true;

    if (!g_save_dvar)
        g_save_dvar = iw_dvar_find(SAVE_DVAR);

    char names[IW_GRAPHICS_NAMES];

    return g_save_dvar && iw_dvar_text(g_save_dvar, IW_DVAR_CURRENT, names, sizeof(names)) && names[0];
}

static bool uncap_fps()
{
    const uintptr_t dvar = iw_dvar_find(MAX_FPS_DVAR);

    if (!dvar)
        return false;

    if (g_iw->set_dvar_string)
    {
        g_iw->set_dvar_string(MAX_FPS_DVAR, "0");
        return true;
    }

    if (*(const int8_t*)(dvar + iw_dvar_type_at()) != IW_DVAR_INT)
        return false;

    *(int32_t*)(dvar + IW_DVAR_CURRENT) = 0;
    return true;
}

static void follow_vsync()
{
    char value[IW_GRAPHICS_VALUE];

    if (!read_value(VSYNC_DVAR, value, sizeof(value)))
        return;

    const int vsync = atoi(value) ? 1 : 0;
    const int seen = g_vsync_seen;

    g_vsync_seen = vsync;

    if (seen != 1 || vsync || !uncap_fps())
        return;

    const size_t used = strlen(g_waiting);

    if (!strstr(g_waiting, MAX_FPS_DVAR) && used + sizeof(MAX_FPS_DVAR) + 1 < sizeof(g_waiting))
        snprintf(g_waiting + used, sizeof(g_waiting) - used, "%s%s", used ? " " : "", MAX_FPS_DVAR);
}

static void read_weapon_mode()
{
    char value[IW_GRAPHICS_VALUE];

    if (!read_value(WEAPON_FOV_DVAR, value, sizeof(value)))
        return;

    const int mode = atoi(value);

    g_weapon_mode = mode >= 0 && mode < WEAPON_FOV_MODES ? mode : 0;
}

static float ads_fraction()
{
    const uintptr_t clients = *(const uintptr_t*)((uintptr_t)get_base_address() + g_title->cg_array);

    if (!clients || !readable(clients + g_title->ads_fraction, sizeof(float)))
        return 0.0f;

    const float ads = *(const float*)(clients + g_title->ads_fraction);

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

void iw_graphics_frame()
{
    if (!g_title || !iw_console_ready())
        return;

    if (g_title->cg_array)
        update_gun();

    if (++g_frames < FRAMES_BETWEEN_POLLS)
        return;

    g_frames = 0;

    if (g_title->cg_array)
        read_weapon_mode();

    follow_vsync();
    iw_render_scale_frame();

    if (g_title->poll)
        g_title->poll();

    if (g_waiting[0])
    {
        save_names(g_waiting);
        g_waiting[0] = 0;
    }

    char names[IW_GRAPHICS_NAMES];

    if (!read_value(SAVE_DVAR, names, sizeof(names)) || !names[0])
        return;

    str_copy(g_waiting, sizeof(g_waiting), names);
    iw_cbuf_add(SAVE_CLEAR);
}
