#include "TITLES/T7/includes.hpp"

static constexpr uint32_t CHECK_FRAMES = 30;
static constexpr int32_t PROFILE_ROOTS = 32;
static constexpr size_t PROFILE_ROOT_STRIDE = 120;
static constexpr size_t PROFILE_ROOT_FIELD = 80;
static constexpr size_t MEMBER_KIND = 36;
static constexpr int32_t KIND_FLOAT = 5;
static constexpr int32_t KIND_STRING = 7;
static constexpr int32_t KIND_TEXT = 8;
static constexpr int32_t KIND_STRUCT = 10;
static constexpr int32_t WHOLE_FIELD = -1;
static constexpr size_t VALUE_MAX = 64;
static constexpr size_t CONFIG_LINE = 128;
static constexpr char SET_WORD[] = "set";

struct ddl_field_t
{
    uint8_t   found;
    uint8_t   pad[3];
    int32_t   offset;
    int32_t   index;
    int32_t   spare;
    uintptr_t member;
    uintptr_t definition;
};

using profile_buffer_t = uintptr_t* (*)(int32_t controller, int32_t kind, int32_t slot);
using ddl_find_t = bool (*)(uintptr_t from, ddl_field_t* field, const char* name);
using ddl_value_t = uint64_t (*)(const ddl_field_t* field, const uintptr_t* buffer);
using ddl_string_t = const char* (*)(const ddl_field_t* field, const uintptr_t* buffer);
using profile_set_t = bool (*)(const char* name, int32_t controller, int32_t index, const char* value);
using pad_bindings_t = void (*)(int32_t controller);

static const char* const PAD_SETTINGS[] =
{
    "gpad_buttonsConfig",
    "gpad_sticksConfig",
    "flipped_control_config",
    "input_viewSensitivity",
    "input_viewSensitivityHorizontal",
    "input_viewSensitivityVertical",
    "input_invertpitch",
    "input_autoAim",
    "input_targetAssist",
    "gpad_rumble",
    "gpad_button_lstick_deflect_max",
    "gpad_button_rstick_deflect_max"
};

static constexpr size_t PAD_COUNT = sizeof(PAD_SETTINGS) / sizeof(PAD_SETTINGS[0]);

struct player_t
{
    uint32_t user;
    bool     loaded;
    bool     known[PAD_COUNT];
    char     saved[PAD_COUNT][VALUE_MAX];
};

struct file_values_t
{
    bool given[PAD_COUNT];
    char value[PAD_COUNT][VALUE_MAX];
};

static uintptr_t g_base = 0;
static player_t g_players[LOCAL_PLAYERS] = {};
static uint32_t g_frames = 0;

static int setting_index(const char* name)
{
    for (size_t i = 0; i < PAD_COUNT; ++i)
        if (name && str_equals_nocase(PAD_SETTINGS[i], name))
            return (int)i;

    return -1;
}

static uintptr_t* profile_buffer(int32_t controller)
{
    uintptr_t* const buffer = ((profile_buffer_t)(g_base + t7_addr::profile::GamerProfile_GetBuffer))(controller, 0, 0);

    return buffer && *buffer ? buffer : nullptr;
}

static uintptr_t profile_root()
{
    const uintptr_t roots = g_base + t7_addr::profile::gamerProfileRoots;

    for (int32_t i = 0; i < PROFILE_ROOTS; ++i)
    {
        const uintptr_t root = roots + (size_t)i * PROFILE_ROOT_STRIDE;

        if (*(const int32_t*)root == 0)
            return root + PROFILE_ROOT_FIELD;
    }

    return 0;
}

static bool read_setting(int32_t controller, const char* name, char* out, size_t size)
{
    uintptr_t* const buffer = profile_buffer(controller);
    const uintptr_t root = profile_root();

    if (!buffer || !root)
        return false;

    ddl_field_t field;

    memset(&field, 0, sizeof(field));
    field.index = WHOLE_FIELD;

    if (!((ddl_find_t)(g_base + t7_addr::profile::DDL_FindField))(root, &field, name) || !field.found || !field.member)
        return false;

    const int32_t kind = *(const int32_t*)(field.member + MEMBER_KIND);

    if (kind == KIND_STRING)
    {
        const char* const text = ((ddl_string_t)(g_base + t7_addr::profile::DDL_GetString))(&field, buffer);

        snprintf(out, size, "%s", text ? text : "");
        return true;
    }

    if ((kind & ~1) == KIND_TEXT || kind == KIND_STRUCT)
        return false;

    const uint32_t raw = (uint32_t)((ddl_value_t)(g_base + t7_addr::profile::DDL_GetValue))(&field, buffer);

    if (kind == KIND_FLOAT)
    {
        float number = 0.0f;

        memcpy(&number, &raw, sizeof(number));
        snprintf(out, size, "%g", (double)number);
    }
    else
    {
        snprintf(out, size, "%d", (int32_t)raw);
    }

    return true;
}

static bool write_setting(int32_t controller, const char* name, const char* value)
{
    return ((profile_set_t)(g_base + t7_addr::profile::GamerProfile_SetDataByName))(name, controller, WHOLE_FIELD, value);
}

static void collect_line(const console_args_t& args, void* user)
{
    file_values_t* const values = (file_values_t*)user;

    if (args.argc < 3 || !str_equals_nocase(args.argv[0], SET_WORD))
        return;

    const int index = setting_index(args.argv[1]);

    if (index < 0)
        return;

    values->given[index] = true;
    snprintf(values->value[index], VALUE_MAX, "%s", args.argv[2]);
}

static bool save_file(int32_t controller, const char* path)
{
    char keys_text[PAD_COUNT][CONFIG_LINE];
    char lines_text[PAD_COUNT][CONFIG_LINE];
    const char* keys[PAD_COUNT];
    const char* lines[PAD_COUNT];
    int count = 0;
    const player_t& player = g_players[controller];

    for (size_t i = 0; i < PAD_COUNT; ++i)
    {
        if (!player.known[i])
            continue;

        snprintf(keys_text[count], CONFIG_LINE, "%s %s", SET_WORD, PAD_SETTINGS[i]);
        snprintf(lines_text[count], CONFIG_LINE, "%s %s %s", SET_WORD, PAD_SETTINGS[i], player.saved[i]);
        keys[count] = keys_text[count];
        lines[count] = lines_text[count];
        ++count;
    }

    return count > 0 && console_config_set_many_in(path, keys, lines, count);
}

static void load_player(int32_t controller, const char* path)
{
    player_t& player = g_players[controller];
    file_values_t* const values = new file_values_t;

    memset(values, 0, sizeof(*values));
    console_config_each(path, collect_line, values);

    bool known = false;
    bool applied = false;
    bool rewrite = false;

    for (size_t i = 0; i < PAD_COUNT; ++i)
    {
        char current[VALUE_MAX];

        player.known[i] = read_setting(controller, PAD_SETTINGS[i], current, sizeof(current));

        if (!player.known[i])
            continue;

        known = true;

        if (!values->given[i])
        {
            rewrite = true;
            snprintf(player.saved[i], VALUE_MAX, "%s", current);
            continue;
        }

        if (strcmp(current, values->value[i]) != 0 && write_setting(controller, PAD_SETTINGS[i], values->value[i]))
            applied = true;

        if (!read_setting(controller, PAD_SETTINGS[i], player.saved[i], VALUE_MAX))
            snprintf(player.saved[i], VALUE_MAX, "%s", current);

        if (strcmp(player.saved[i], values->value[i]) != 0)
            rewrite = true;
    }

    delete values;

    if (!known)
        return;

    player.loaded = true;

    if (applied)
        ((pad_bindings_t)(g_base + t7_addr::input::CL_LoadPadBindings))(controller);

    if (rewrite && !save_file(controller, path))
        log_warning("gamepad", "Couldn't write %s.", path);
}

static void check_player(int32_t controller, const char* path)
{
    player_t& player = g_players[controller];
    bool changed = false;

    for (size_t i = 0; i < PAD_COUNT; ++i)
    {
        if (!player.known[i])
            continue;

        char current[VALUE_MAX];

        if (!read_setting(controller, PAD_SETTINGS[i], current, sizeof(current)) || !strcmp(current, player.saved[i]))
            continue;

        snprintf(player.saved[i], VALUE_MAX, "%s", current);
        changed = true;
    }

    if (changed && !save_file(controller, path))
        log_warning("gamepad", "Couldn't write %s.", path);
}

bool t7_gamepad_ready(int32_t controller)
{
    return controller >= 0 && controller < LOCAL_PLAYERS && g_players[controller].loaded;
}

void t7_gamepad_frame()
{
    if (++g_frames % CHECK_FRAMES)
        return;

    if (!g_base)
        g_base = (uintptr_t)get_base_address();

    for (int32_t controller = 0; controller < LOCAL_PLAYERS; ++controller)
    {
        player_t& player = g_players[controller];
        const uint32_t user = t7_user_id(controller);

        if (user != player.user)
        {
            memset(&player, 0, sizeof(player));
            player.user = user;
        }

        char path[260];

        if (!user || !profile_buffer(controller) || !t7_user_file(controller, T7_BINDS_FILE, path, sizeof(path)))
            continue;

        if (!player.loaded)
            load_player(controller, path);
        else
            check_player(controller, path);
    }
}
