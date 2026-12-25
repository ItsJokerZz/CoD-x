#include "TITLES/T7/includes.hpp"

static constexpr int USERS_MAX = LOCAL_PLAYERS;
static constexpr size_t USER_LOGIN = 392;
static constexpr size_t USER_ID = 396;
static constexpr uint32_t LOGIN_LOCAL = 1;
static constexpr uint32_t LOGIN_PSN = 2;
static constexpr uint32_t USER_INVALID = 0xFFFFFFFFu;
static constexpr size_t PATH_BUFFER = 256;
static constexpr size_t LOCAL_CLIENT_STRIDE = 32;
static constexpr size_t LOCAL_CLIENT_INDEX = 4;
static constexpr size_t LOCAL_CLIENT_CONTROLLER = 8;

static uint32_t g_logged[USERS_MAX] = {};
static uint32_t g_slot_user[IDENTITY_SLOTS] = {};

static uint32_t initial_user()
{
    int32_t user = -1;

    if (sceUserServiceGetInitialUser(&user) < 0 || user <= 0)
        return 0;

    return (uint32_t)user;
}

uint32_t t7_user_id(int controller)
{
    if (controller < 0 || controller >= USERS_MAX)
        return 0;

    const uintptr_t table = (uintptr_t)get_base_address() + t7_addr::account::platformUsers;

    if (readable(table, USERS_MAX * sizeof(uintptr_t)))
    {
        const uintptr_t user = ((const uintptr_t*)table)[controller];

        if (user && readable(user + USER_LOGIN, sizeof(uint64_t)))
        {
            const uint32_t mode = *(const uint32_t*)(user + USER_LOGIN);
            const uint32_t id = *(const uint32_t*)(user + USER_ID);

            if ((mode == LOGIN_LOCAL || mode == LOGIN_PSN) && id != 0 && id != USER_INVALID)
                return id;
        }
    }

    return controller == 0 ? initial_user() : 0;
}

int t7_user_player(int32_t user)
{
    for (int controller = 0; user > 0 && controller < USERS_MAX; ++controller)
        if (t7_user_id(controller) == (uint32_t)user)
            return controller;

    return -1;
}

bool t7_user_folder(int controller, char* out, size_t size)
{
    const uint32_t id = t7_user_id(controller);

    if (!id || !data_user_folder(id, out, size))
        return false;

    if (g_logged[controller] != id)
    {
        g_logged[controller] = id;
        log_info("users", "Player %d uses %s", controller + 1, out);
    }

    return true;
}

struct user_kind_t
{
    const char* folder;
    const char* prefix;
    const char* suffix;
};

static constexpr user_kind_t USER_KINDS[] = {
    { "config", nullptr, ".cfg" },
    { "config", nullptr, ".cfg.bak" },
    { "stats", "stats_", nullptr },
    { "loadouts", "loadouts_", nullptr },
    { "loadouts", "class_sets", nullptr },
    { "media", "craft_", nullptr },
    { "media", "emblem_profile", nullptr },
    { "saves", "cp_", nullptr },
    { "loot", "loot_inventory", nullptr },
};

static uint32_t g_made[USERS_MAX] = {};

static const char* user_kind(const char* leaf, size_t* index)
{
    if (strchr(leaf, '/'))
        return nullptr;

    const size_t length = strlen(leaf);

    for (size_t i = 0; i < sizeof(USER_KINDS) / sizeof(USER_KINDS[0]); ++i)
    {
        const user_kind_t& kind = USER_KINDS[i];

        if (kind.prefix && strncmp(leaf, kind.prefix, strlen(kind.prefix)))
            continue;

        if (kind.suffix && (length < strlen(kind.suffix) || strcmp(leaf + length - strlen(kind.suffix), kind.suffix)))
            continue;

        *index = i;
        return kind.folder;
    }

    return nullptr;
}

bool t7_user_file(int controller, const char* leaf, char* out, size_t size)
{
    char folder[PATH_BUFFER];

    if (!leaf || !t7_user_folder(controller, folder, sizeof(folder)))
        return false;

    size_t index = 0;
    const char* const kind = user_kind(leaf, &index);

    if (!kind)
        return snprintf(out, size, "%s/%s", folder, leaf) < (int)size;

    char sub[PATH_BUFFER + 16];

    if (snprintf(sub, sizeof(sub), "%s/%s", folder, kind) >= (int)sizeof(sub))
        return false;

    const uint32_t bit = 1u << index;

    if (controller >= 0 && controller < USERS_MAX && !(g_made[controller] & bit))
    {
        dir_make_all(sub);
        g_made[controller] |= bit;
    }

    return snprintf(out, size, "%s/%s", sub, leaf) < (int)size;
}

bool t7_user_config(char* out, size_t size)
{
    return t7_user_file(0, T7_SETTINGS_FILE, out, size);
}

void t7_user_name(int controller, char* out, size_t size)
{
    char text[32] = {};
    const uint32_t id = t7_user_id(controller);
    const char* const custom = controller > 0 ? t7_name_override(controller) : nullptr;

    if (custom)
        str_copy(text, sizeof(text), custom);
    else if (id)
        sceUserServiceGetUserName((int32_t)id, text, sizeof(text));

    if (!name_filter(out, size, text, 0, true))
        snprintf(out, size, "Player%d", controller + 1);
}

int t7_user_joining_identity()
{
    const uintptr_t clients = (uintptr_t)get_base_address() + t7_addr::client::localClients;

    if (!readable(clients, sizeof(uint64_t) + sizeof(int32_t)))
        return t7_user_identity(0);

    const int32_t controller = *(const int32_t*)(clients + sizeof(uint64_t));

    return t7_user_identity(controller >= 0 && controller < USERS_MAX ? controller : 0);
}

int t7_user_identity(int controller)
{
    if (controller < 0 || controller >= USERS_MAX || controller >= IDENTITY_SLOTS)
        return 0;

    const int slot = controller;
    const uint32_t id = t7_user_id(controller);

    if (!id)
        return identity_ready(slot) ? slot : 0;

    if (g_slot_user[slot] == id)
        return identity_ready(slot) ? slot : 0;

    g_slot_user[slot] = id;

    char path[PATH_BUFFER];

    if (!identity_user_path(id, path, sizeof(path)))
        return identity_ready(slot) ? slot : 0;

    identity_close(slot);

    if (!identity_open(slot, path, nullptr))
    {
        log_error("users", "The identity of player %d could not be opened.", controller + 1);
        return 0;
    }

    return slot;
}

static uintptr_t local_client_entry(int32_t slot)
{
    return game_base() + t7_addr::client::localClients + (uintptr_t)slot * LOCAL_CLIENT_STRIDE;
}

int32_t t7_user_controller_of(int32_t local_client)
{
    if (local_client < 0 || local_client >= LOCAL_PLAYERS)
        return -1;

    const uintptr_t entry = local_client_entry(local_client);

    return *(const int32_t*)(entry + LOCAL_CLIENT_INDEX) == local_client ? *(const int32_t*)(entry + LOCAL_CLIENT_CONTROLLER) : -1;
}

int32_t t7_user_local_client_of(int32_t controller)
{
    for (int32_t slot = 0; slot < LOCAL_PLAYERS; ++slot)
    {
        const uintptr_t entry = local_client_entry(slot);

        if (*(const int32_t*)(entry + LOCAL_CLIENT_CONTROLLER) == controller)
            return *(const int32_t*)(entry + LOCAL_CLIENT_INDEX);
    }

    return -1;
}
