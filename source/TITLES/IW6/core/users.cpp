#include "TITLES/IW6/includes.hpp"

static constexpr size_t PATH_BUFFER = 256;
static constexpr int IDENTITY_SLOT = 0;
static constexpr int USER_WAIT_TICKS = 1200;
static constexpr char LOCAL_FOLDER[] = "storage/local";

static uint32_t g_user = 0;
static bool g_opened = false;
static bool g_local = false;
static int g_waited = 0;

uint32_t iw6_user_id()
{
    if (!g_user)
        g_user = iw_user_find();

    return g_user;
}

bool iw6_user_local()
{
    return g_local;
}

bool iw6_user_folder(char* out, size_t size)
{
    const uint32_t user = iw6_user_id();

    if (user)
        return data_user_folder(user, out, size);

    return g_local && data_path(out, size, LOCAL_FOLDER) && (dir_exists(out) || dir_make_all(out));
}

static bool open_identity()
{
    char path[PATH_BUFFER];

    if (!g_user)
        return identity_init();

    return identity_user_path(g_user, path, sizeof(path)) && identity_open(IDENTITY_SLOT, path, nullptr);
}

void iw6_users_tick()
{
    if (g_opened)
        return;

    if (!iw6_user_id() && !g_local && ++g_waited >= USER_WAIT_TICKS)
    {
        g_local = true;
        log_warning("users", "no PlayStation user was found, saves and settings go to %s", LOCAL_FOLDER);
    }

    char folder[PATH_BUFFER];

    if (!iw6_user_folder(folder, sizeof(folder)))
        return;

    g_opened = true;

    if (!open_identity())
        log_warning("users", "the player identity could not be opened");

    log_info("users", "saves and settings: %s", folder);
}
