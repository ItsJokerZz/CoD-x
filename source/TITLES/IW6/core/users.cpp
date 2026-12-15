#include "TITLES/IW6/includes.hpp"

static constexpr size_t PATH_BUFFER = 256;
static constexpr int IDENTITY_SLOT = 0;

static constexpr int USER_WAIT_TICKS = 1200;
static constexpr char LOCAL_FOLDER[] = "storage/local";

static uint32_t g_user = 0;
static bool g_announced = false;
static bool g_local = false;
static int g_waited = 0;
static int32_t g_initial_error = 0;
static int32_t g_list_error = 0;

static uint32_t look_up_user()
{
    SceUserServiceUserId user = 0;
    const int32_t initial = sceUserServiceGetInitialUser(&user);

    if (initial >= 0 && user > 0)
        return (uint32_t)user;

    g_initial_error = initial;

    SceUserServiceLoginUserIdList list;

    memset(&list, 0, sizeof(list));

    const int32_t listed = sceUserServiceGetLoginUserIdList(&list);

    if (listed < 0)
    {
        g_list_error = listed;
        return 0;
    }

    for (int i = 0; i < SCE_USER_SERVICE_MAX_LOGIN_USERS; ++i)
        if (list.userId[i] > 0)
            return (uint32_t)list.userId[i];

    return 0;
}

uint32_t iw6_user_id()
{
    if (!g_user)
        g_user = look_up_user();

    return g_user;
}

bool iw6_user_ready()
{
    return iw6_user_id() || g_local;
}

bool iw6_user_folder(char* out, size_t size)
{
    const uint32_t user = iw6_user_id();

    if (user)
        return data_user_folder(user, out, size);

    return g_local && data_path(out, size, LOCAL_FOLDER) && (dir_exists(out) || dir_make_all(out));
}

bool iw6_user_file(const char* leaf, char* out, size_t size)
{
    char folder[PATH_BUFFER];

    return leaf && iw6_user_folder(folder, sizeof(folder)) && data_user_sorted(folder, leaf, out, size);
}

bool iw6_user_config(char* out, size_t size)
{
    return iw6_user_file(IW6_SETTINGS_FILE, out, size);
}

void iw6_users_tick()
{
    if (g_announced)
        return;

    if (!iw6_user_id() && !g_local && ++g_waited >= USER_WAIT_TICKS)
    {
        g_local = true;
        printf("[users] no PlayStation user id after %d s (GetInitialUser %08x, GetLoginUserIdList %08x), saves and settings use %s\n", USER_WAIT_TICKS / 20, (uint32_t)g_initial_error, (uint32_t)g_list_error, LOCAL_FOLDER);
    }

    char folder[PATH_BUFFER];

    if (!iw6_user_folder(folder, sizeof(folder)))
        return;

    g_announced = true;

    if (!g_user)
    {
        const bool keyed = identity_init();

        printf("[users] saves and settings are in %s; identity %s (the shared key.bin)\n", folder, keyed ? identity_xuid_text(IDENTITY_SLOT) : "could not be opened");
        return;
    }

    char identity[PATH_BUFFER];
    const bool keyed = identity_user_path(g_user, identity, sizeof(identity)) && identity_open(IDENTITY_SLOT, identity, nullptr);

    printf("[users] player 1 is user %08x, saves and settings are in %s; identity %s (%s)\n", g_user, folder, keyed ? identity_xuid_text(IDENTITY_SLOT) : "could not be opened", keyed ? identity : "no XUIDs file");
}
