#include "TITLES/T7/includes.hpp"

static constexpr char NAME_DVAR[] = "name";
static constexpr size_t NAME_LENGTH = 31;
static constexpr size_t GAME_NAME_LENGTH = 16;
static constexpr size_t USER_NAME = 8;
static constexpr size_t USER_NAME_SPAN = 32;
static constexpr size_t USER_CUSTOM_NAME = 428;
static constexpr size_t USER_CUSTOM_SPAN = 36;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;

static char g_slots[2][NAME_LENGTH + 1] = {};
static volatile int g_current = 0;
static char g_saved[NAME_LENGTH + 1] = {};
static int g_frames = 0;
static char g_player_names[LOCAL_PLAYERS][NAME_LENGTH + 1] = {};
static uint32_t g_player_users[LOCAL_PLAYERS] = {};

static void publish(const char* text)
{
    const int next = 1 - g_current;

    str_copy(g_slots[next], sizeof(g_slots[next]), text);
    __sync_synchronize();
    g_current = next;
}

const char* t7_name_override(int controller)
{
    const char* const text = controller > 0 && controller < LOCAL_PLAYERS ? g_player_names[controller] : g_slots[g_current];

    return text[0] ? text : nullptr;
}

static void system_name(char* out, size_t capacity, int controller)
{
    int32_t user = -1;
    char text[NAME_LENGTH + 1] = {};

    if (controller > 0)
        user = (int32_t)t7_user_id(controller);
    else
        sceUserServiceGetInitialUser(&user);

    if (user >= 0)
        sceUserServiceGetUserName(user, text, sizeof(text));

    name_filter(out, capacity, text, 0, true);
}

struct name_search_t
{
    char*  out;
    size_t capacity;
    bool   found;
};

static void find_name(const console_args_t& args, void* user)
{
    name_search_t* const search = (name_search_t*)user;

    if (search->found || args.argc < 2 || strcasecmp(args.argv[0], NAME_DVAR))
        return;

    name_filter(search->out, search->capacity, args.argv[1], 0, true);
    search->found = search->out[0] != 0;
}

static bool config_name_at(const char* path, char* out, size_t capacity)
{
    name_search_t search = { out, capacity, false };

    out[0] = 0;

    return path[0] && console_config_each(path, find_name, &search) && search.found;
}

static bool config_name(char* out, size_t capacity)
{
    char path[256];

    out[0] = 0;

    return console_config_path(path, sizeof(path)) && config_name_at(path, out, capacity);
}

static void save(const char* value)
{
    char line[NAME_LENGTH + 16];

    snprintf(line, sizeof(line), "%s \"%s\"", NAME_DVAR, value);

    console_config_set(NAME_DVAR, line);
}

static uint8_t* local_user(uintptr_t base, int controller)
{
    const uintptr_t slot = base + t7_addr::account::platformUsers + (size_t)controller * sizeof(uintptr_t);

    if (!readable(slot, sizeof(uintptr_t)))
        return nullptr;

    const uintptr_t user = *(const uintptr_t*)slot;

    return user && writable(user + USER_CUSTOM_NAME, USER_CUSTOM_SPAN) ? (uint8_t*)user : nullptr;
}

static size_t bounded(const char* text, size_t limit)
{
    size_t length = 0;

    while (length < limit && text[length])
        ++length;

    return length;
}

static void apply(uintptr_t base, int controller, const char* name)
{
    uint8_t* const user = local_user(base, controller);

    if (!user)
        return;

    char shown[NAME_LENGTH + 1];

    memset(user + USER_CUSTOM_NAME, 0, USER_CUSTOM_SPAN);
    memset(user + USER_NAME, 0, USER_NAME_SPAN);

    if (name[0])
    {
        str_copy(shown, sizeof(shown), name);
        memcpy(user + USER_CUSTOM_NAME, shown, bounded(shown, GAME_NAME_LENGTH));
        memcpy(user + USER_NAME, shown, bounded(shown, USER_NAME_SPAN - 1));
    }
    else
    {
        system_name(shown, sizeof(shown), controller);
        memcpy(user + USER_NAME, shown, bounded(shown, GAME_NAME_LENGTH));
    }
}

static void save_player(int player, const char* value)
{
    char path[256];
    char line[NAME_LENGTH + 16];

    snprintf(line, sizeof(line), "%s \"%s\"", NAME_DVAR, value);

    if (!t7_user_file(player, T7_SETTINGS_FILE, path, sizeof(path)) || !console_config_set_in(path, NAME_DVAR, line))
        log_warning("name", "The name of player %d could not be saved.", player + 1);
}

void t7_name_get(int player, char* out, size_t size)
{
    if (g_player_names[player][0])
        str_copy(out, size, g_player_names[player]);
    else
        system_name(out, size, player);
}

void t7_name_set(int player, const char* typed, char* out, size_t size)
{
    name_filter(out, size, typed, 0, true);
    str_copy(g_player_names[player], sizeof(g_player_names[player]), out);
    apply((uintptr_t)get_base_address(), player, out);
    save_player(player, out);
}

static void players_frame(uintptr_t base)
{
    for (int controller = 1; controller < LOCAL_PLAYERS; ++controller)
    {
        const uint32_t id = t7_user_id(controller);

        if (!id)
            continue;

        if (id != g_player_users[controller])
        {
            char path[256];
            char saved[NAME_LENGTH + 1] = {};

            g_player_users[controller] = id;
            g_player_names[controller][0] = 0;

            if (t7_user_file(controller, T7_SETTINGS_FILE, path, sizeof(path)) && config_name_at(path, saved, sizeof(saved)))
                str_copy(g_player_names[controller], sizeof(g_player_names[controller]), saved);
        }

        const char* const wanted = g_player_names[controller];
        const uint8_t* const user = local_user(base, controller);

        if (wanted[0] && user && strncmp((const char*)user + USER_CUSTOM_NAME, wanted, GAME_NAME_LENGTH))
            apply(base, controller, wanted);
    }
}

void t7_name_frame()
{
    if (++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    const uintptr_t base = (uintptr_t)get_base_address();

    players_frame(base);

    uintptr_t dvar = t7_dvar_find(NAME_DVAR);

    if (!dvar)
    {
        if (!t7_console_config_loaded() || !local_user(base, 0) || !readable(base + t7_addr::console::sv_cheats, sizeof(uintptr_t)) || !*(const uintptr_t*)(base + t7_addr::console::sv_cheats))
            return;

        char seed[NAME_LENGTH + 1];

        const bool chosen = config_name(seed, sizeof(seed));

        if (!chosen)
            system_name(seed, sizeof(seed), 0);

        t7_dvar_set(NAME_DVAR, seed);
        dvar = t7_dvar_find(NAME_DVAR);

        if (!dvar)
            return;

        str_copy(g_saved, sizeof(g_saved), seed);
        publish(seed);

        if (chosen)
            apply(base, 0, seed);
    }

    const char* text = t7_dvar_checked(dvar);

    if (!text)
        return;

    char next[NAME_LENGTH + 1];

    name_filter(next, sizeof(next), text, 0, true);

    if (!strcmp(next, g_saved))
        return;

    str_copy(g_saved, sizeof(g_saved), next);
    publish(next);
    apply(base, 0, next);
    log_info("name", "Name set to \"%s\"", next[0] ? next : "(your PlayStation name)");
    save(next);
}
