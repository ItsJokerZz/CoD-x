#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include "TITLES/T7/workshop/internal.hpp"
#include "TITLES/T7/workshop/settings.hpp"

using namespace t7_workshop;
using namespace t7_usermap;

static constexpr char PATH_NAME[] = "download_path";
static constexpr size_t LUA_ROOM = 8 * 1024;
static constexpr uint64_t MB = 1024 * 1024;
static constexpr uint64_t GB = 1024 * MB;

struct setting_t
{
    const char* name;
    const char* reset;
    int         value;
    int         most;
};

static setting_t g_settings[(int)t7_workshop_setting_t::Count] = {
    { "download_pause_in_match", "0", 0, 1 },
    { "download_resume", "1", 1, 1 },
    { "download_notify", "1", 1, 1 },
    { "download_keep_awake", "1", 1, 1 },
    { "download_speed_unit", "0", 0, 3 },
};

static char g_sent[LUA_ROOM] = "";

int t7_workshop_setting(t7_workshop_setting_t which)
{
    return g_settings[(int)which].value;
}

static void change(int index, int value)
{
    setting_t& setting = g_settings[index];
    char line[64];

    value = value < 0 ? 0 : value > setting.most ? setting.most : value;

    if (value == setting.value)
        return;

    setting.value = value;

    snprintf(line, sizeof(line), "%s \"%d\"", setting.name, value);

    if (!console_config_set(setting.name, line))
        log_warning("download", "%s could not be saved to config.cfg", setting.name);
}

template <int INDEX>
static void setting_command(const console_args_t& args)
{
    const char* const wanted = console_arg(args, 1);

    if (!numbers_only(wanted))
    {
        log_info("download", "%s is \"%d\"", g_settings[INDEX].name, g_settings[INDEX].value);
        return;
    }

    change(INDEX, atoi(wanted));
}

template <int INDEX>
static bool setting_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", g_settings[INDEX].value) > 0;
}

template <int INDEX>
static void register_from()
{
    if constexpr (INDEX < (int)t7_workshop_setting_t::Count)
    {
        console_command_value(g_settings[INDEX].name, setting_command<INDEX>, setting_value<INDEX>, g_settings[INDEX].reset);
        register_from<INDEX + 1>();
    }
}

void t7_workshop_settings_register()
{
    register_from<0>();
}

void t7_workshop::settings_set(const char* name, const char* value)
{
    if (!strcmp(name, PATH_NAME))
    {
        t7_download_set_path(value);
        return;
    }

    for (int i = 0; i < (int)t7_workshop_setting_t::Count; ++i)
        if (!strcmp(g_settings[i].name, name))
            change(i, atoi(value));
}

static void add_drive(char* lua, size_t* used, const char* path)
{
    char found[SANDBOX_PATH_SIZE];
    drive_space_t space;

    if (!download_drive(path, found, sizeof(found)))
        return;

    lua_text(lua, LUA_ROOM, used, "{path=\"%s\"", path);

    if (drive_space(found, &space))
        lua_text(lua, LUA_ROOM, used, ",free=\"%llu %s\"", (unsigned long long)(space.available / (space.available >= GB ? GB : MB)), space.available >= GB ? "GB" : "MB");

    lua_text(lua, LUA_ROOM, used, "},");
}

bool t7_workshop::settings_publish(bool everything)
{
    static char lua[LUA_ROOM];
    char path[SANDBOX_PATH_SIZE];
    size_t used = 0;

    lua[0] = 0;
    lua_text(lua, LUA_ROOM, &used, "local w = rawget(_G, \"CoDxWorkshop\") if w ~= nil then w.Settings({%s=\"%s\",", PATH_NAME, t7_download_path());

    for (const setting_t& setting : g_settings)
        lua_text(lua, LUA_ROOM, &used, "%s=%d,", setting.name, setting.value);

    lua_text(lua, LUA_ROOM, &used, "drives={");
    add_drive(lua, &used, SANDBOX_DATA_ROOT);

    for (const char* const drive : SANDBOX_DRIVES)
    {
        snprintf(path, sizeof(path), "%s/%s", SANDBOX_MOUNT_ROOT, drive);
        add_drive(lua, &used, path);
    }

    lua_text(lua, LUA_ROOM, &used, "}}) end");

    if (!everything && !strcmp(lua, g_sent))
        return true;

    if (!lua_send(lua))
        return false;

    str_copy(g_sent, sizeof(g_sent), lua);

    return true;
}
