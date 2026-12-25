#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/users.hpp"

static constexpr size_t PATH_BUFFER = 256;

static uint32_t g_user = 0;

uint32_t iw_user_find()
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

uint32_t iw_user_id()
{
    if (g_iw->user_id)
        return g_iw->user_id();

    if (!g_user)
        g_user = iw_user_find();

    return g_user;
}

bool iw_user_folder(char* out, size_t size)
{
    return g_iw->user_folder ? g_iw->user_folder(out, size) : data_user_folder(iw_user_id(), out, size);
}

bool iw_user_ready()
{
    return iw_user_id() != 0 || (g_iw->user_local && g_iw->user_local());
}

bool iw_user_file(const char* leaf, char* out, size_t size)
{
    char folder[PATH_BUFFER];

    return leaf && iw_user_folder(folder, sizeof(folder)) && data_user_sorted(folder, leaf, out, size);
}

bool iw_user_file_of(uint32_t user, const char* leaf, char* out, size_t size)
{
    char folder[PATH_BUFFER];

    return leaf && data_user_folder(user, folder, sizeof(folder)) && data_user_sorted(folder, leaf, out, size);
}

bool iw_user_config(char* out, size_t size)
{
    return iw_user_file(CONSOLE_CONFIG_FILE, out, size);
}
