#include "includes.hpp"

struct build_marker_t
{
    uint32_t offset;
    game     id;
};

struct title_string_t
{
    const char* text;
    game        id;
};

struct game_info_t
{
    const char* tag;
    const char* label;
    const char* version;
};

static const build_marker_t g_build_markers[] =
{
    { 0x8251D7, game::IW6 }, { 0x80AFC1, game::S1 }, { 0xB991AB, game::H1 }, { 0x1312346, game::T7 }
};

static const build_marker_t g_single_player_markers[] =
{
    { 0xB03B5E, game::IW6 }, { 0x691110, game::S1 }, { 0x95AAA7, game::H1 }
};

static constexpr char SINGLE_PLAYER_MARKER_TEXT[] = "ui/?.lua; ui_sp/?.lua;";

static const title_string_t g_title_strings[] =
{
    { "IW6 MP", game::IW6 }, { "S1 MP", game::S1 }, { "H1 MP", game::H1 }, { "codbo3", game::T7 }
};

static constexpr char SINGLE_PLAYER_EXECUTABLE[] = "default.elf";
static constexpr char MULTIPLAYER_PATH[] = "/app0/default_mp.elf";
static constexpr char LAUNCH_MP_KEY[] = "launch_mp";

static uint32_t first_user()
{
    SceUserServiceUserId user = 0;

    if (sceUserServiceGetInitialUser(&user) >= 0 && user > 0)
        return (uint32_t)user;

    SceUserServiceLoginUserIdList list;

    memset(&list, 0, sizeof(list));

    if (sceUserServiceGetLoginUserIdList(&list) < 0)
        return 0;

    for (int i = 0; i < SCE_USER_SERVICE_MAX_LOGIN_USERS; ++i)
        if (list.userId[i] > 0)
            return (uint32_t)list.userId[i];

    return 0;
}

static void read_launch_mp(const console_args_t& args, void* user)
{
    if (args.argc >= 2 && !strcmp(console_arg(args, 0), LAUNCH_MP_KEY))
        *(bool*)user = atoi(console_arg(args, 1)) != 0;
}

static bool launch_mp_in(const char* path)
{
    bool enabled = false;

    console_config_each(path, read_launch_mp, &enabled);
    return enabled;
}

struct launch_mp_scan_t
{
    char folder[256];
    bool enabled;
};

static bool launch_mp_in_user(const char* folder)
{
    char path[256];

    return data_user_sorted(folder, CONSOLE_CONFIG_FILE, path, sizeof(path)) && launch_mp_in(path);
}

static bool scan_user_folder(const char* name, bool is_dir, void* user)
{
    launch_mp_scan_t* const scan = (launch_mp_scan_t*)user;
    char folder[256];

    if (!is_dir || name[0] == '.' || snprintf(folder, sizeof(folder), "%s/%s", scan->folder, name) >= (int)sizeof(folder))
        return true;

    scan->enabled = launch_mp_in_user(folder);
    return !scan->enabled;
}

static bool launch_mp_in_title(game id)
{
    const char* const tag = game_tag(id);
    const uint32_t user = first_user();
    launch_mp_scan_t scan = {};

    if (!tag || snprintf(scan.folder, sizeof(scan.folder), "%s/%s/%s", DATA_ROOT, tag, DATA_USER_FOLDER) >= (int)sizeof(scan.folder))
        return false;

    if (user)
    {
        char folder[256];

        if (snprintf(folder, sizeof(folder), "%s/%08x", scan.folder, user) < (int)sizeof(folder) && dir_exists(folder))
            return launch_mp_in_user(folder);
    }

    dir_each(scan.folder, scan_user_folder, &scan);
    return scan.enabled;
}

bool launch_mp_enabled()
{
    char path[256];

    return console_config_path(path, sizeof(path)) && launch_mp_in(path);
}

bool launch_mp_set(bool enabled)
{
    char line[64];

    snprintf(line, sizeof(line), "%s \"%d\"", LAUNCH_MP_KEY, enabled ? 1 : 0);
    return console_config_set(LAUNCH_MP_KEY, line);
}

static game detect_single_player(uintptr_t base)
{
    for (const build_marker_t& marker : g_single_player_markers)
        if (has_text(base + marker.offset, SINGLE_PLAYER_MARKER_TEXT))
            return marker.id;

    return game::Unsupported;
}

static bool start_multiplayer(uintptr_t base)
{
    const game id = detect_single_player(base);

    if (id == game::Unsupported || !launch_mp_in_title(id))
        return false;

    if (!file_exists(MULTIPLAYER_PATH))
    {
        printf("%s is on but %s is missing\n", LAUNCH_MP_KEY, MULTIPLAYER_PATH);
        return false;
    }

    printf("%s is running and %s is on in the %s config, starting %s, %s\n", SINGLE_PLAYER_EXECUTABLE, LAUNCH_MP_KEY, game_tag(id), MULTIPLAYER_PATH, platform_text());

    const int result = sceSystemServiceLoadExec(MULTIPLAYER_PATH, nullptr);

    if (result)
        printf("%s could not be started (0x%08X)\n", MULTIPLAYER_PATH, (unsigned)result);

    return result == 0;
}

static game_info_t game_info(game id)
{
    switch (id)
    {
    case game::IW6: return { "IW6", "GHO (IW6)", "1.21" };
    case game::S1:  return { "S1",  "AW (S1)",   "1.24" };
    case game::H1:  return { "H1",  "MWR (H1)",  "1.15" };
    case game::T7:  return { "T7",  "BO3 (T7)",  "1.33" };
    default:        return { nullptr, nullptr, nullptr };
    }
}

const char* game_tag(game game)
{
    return game_info(game).tag;
}

static game detect_by_marker(uintptr_t base)
{
    for (const build_marker_t& marker : g_build_markers)
    {
        const uintptr_t at = base + marker.offset;

        if (has_text(at, "Multiplayer") || has_text(at, "multiProgress") || has_text(at, "ui_multiplayer"))
            return marker.id;
    }

    return game::Unsupported;
}

static game detect_by_title_string()
{
    for (const title_string_t& title : g_title_strings)
        if (scan_string(title.text))
            return title.id;

    return game::Unsupported;
}

static void report_unsupported()
{
    const game_info_t info = game_info(detect_by_title_string());

    if (!info.label)
    {
        printf("unsupported game, no supported title was found in the running executable, %s\n", platform_text());
        notify("CoD-x: this game is not supported");
        return;
    }

    printf("%s found but not on version %s, the game needs updating, %s\n", info.label, info.version, platform_text());
    notify("CoD-x: %s is out of date\nUpdate the game to version %s", info.label, info.version);
}

game detect_current_game()
{
    g_game = game::Unsupported;

    const uint64_t base = get_base_address();

    if (!base)
    {
        g_game_detected = true;
        printf("executable not found, game not detected, %s\n", platform_text());

        return g_game;
    }

    const game detected = detect_by_marker((uintptr_t)base);

    if (detected != game::Unsupported)
    {
        const game_info_t info = game_info(detected);

        g_game = detected;
        g_game_detected = true;

        printf("%s v%s detected, CoD-x v%s build %s %s, %s\n", info.label, info.version, CODX_VERSION, CODX_STR(CODX_BUILD), CODX_HASH, platform_text());
        notify("CoD-x loaded!\n%s detected", info.label);

        return g_game;
    }

    g_game_detected = true;

    if (module_loaded(SINGLE_PLAYER_EXECUTABLE))
    {
        if (start_multiplayer((uintptr_t)base))
            return g_game;

        printf("%s is running (single player or the first load), CoD-x stays off until a supported mode starts, %s\n", SINGLE_PLAYER_EXECUTABLE, platform_text());

        return g_game;
    }

    report_unsupported();

    return g_game;
}
