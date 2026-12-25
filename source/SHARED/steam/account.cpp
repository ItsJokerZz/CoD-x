#include "includes.hpp"

static constexpr char SEAL_LABEL[] = "steam account";
static constexpr char FILE_NAME[] = "steam.bin";
static constexpr uint32_t FILE_VERSION = 1;

struct saved_t
{
    uint32_t        version;
    uint32_t        size;
    steam_account_t account;
};

static volatile int g_lock = 0;
static steam_account_t g_account = {};
static uint32_t g_user = 0;
static uint32_t g_changes = 0;
static bool g_refused = false;

static bool file_path(uint32_t user, char* out, size_t size)
{
    char folder[SANDBOX_PATH_SIZE];

    return data_user_folder(user, folder, sizeof(folder)) && snprintf(out, size, "%s/%s", folder, FILE_NAME) < (int)size;
}

static bool load(uint32_t user, steam_account_t* out)
{
    char path[SANDBOX_PATH_SIZE];
    uint8_t sealed[sizeof(saved_t) + SEAL_OVERHEAD];
    saved_t saved;
    size_t sealed_size = 0;
    size_t size = 0;

    if (!file_path(user, path, sizeof(path)) || !file_exists(path))
        return false;

    const bool read = file_read(path, sealed, sizeof(sealed), &sealed_size) && seal_open(SEAL_LABEL, user, sealed, sealed_size, (uint8_t*)&saved, sizeof(saved), &size);
    const bool good = read && size == sizeof(saved) && saved.version == FILE_VERSION && saved.size == sizeof(saved);

    if (good)
    {
        *out = saved.account;
        out->login[sizeof(out->login) - 1] = 0;
        out->name[sizeof(out->name) - 1] = 0;
        out->token[sizeof(out->token) - 1] = 0;
    }
    else
    {
        log_warning("steam", "The saved Steam sign-in can't be read, sign in again");
    }

    secure_zero(&saved, sizeof(saved));

    return good;
}

void steam_account_user(uint32_t user)
{
    if (!user || user == g_user)
        return;

    steam_account_t account = {};

    load(user, &account);
    spin_lock(&g_lock);
    g_user = user;
    g_account = account;
    g_refused = false;
    ++g_changes;
    spin_unlock(&g_lock);
    secure_zero(&account, sizeof(account));
}

bool steam_account_get(steam_account_t* out)
{
    spin_lock(&g_lock);

    const bool found = g_account.token[0] && !g_refused;

    if (found)
        *out = g_account;

    spin_unlock(&g_lock);

    return found;
}

bool steam_account_shown(char* name, size_t size, bool* refused)
{
    spin_lock(&g_lock);

    const bool found = g_account.token[0] != 0;

    str_copy(name, size, g_account.name);
    *refused = g_refused;
    spin_unlock(&g_lock);

    return found;
}

bool steam_account_keep(const steam_account_t& account)
{
    char path[SANDBOX_PATH_SIZE];
    uint8_t sealed[sizeof(saved_t) + SEAL_OVERHEAD];
    saved_t saved = { FILE_VERSION, sizeof(saved_t), account };

    spin_lock(&g_lock);

    const uint32_t user = g_user;

    g_account = account;
    g_refused = false;
    ++g_changes;
    spin_unlock(&g_lock);

    const size_t size = seal_pack(SEAL_LABEL, user, &saved, sizeof(saved), sealed, sizeof(sealed));

    secure_zero(&saved, sizeof(saved));

    if (size && file_path(user, path, sizeof(path)) && file_write_atomic(path, sealed, size))
        return true;

    log_warning("steam", "The Steam sign-in could not be saved, it lasts until the game closes");

    return false;
}

void steam_account_forget()
{
    char path[SANDBOX_PATH_SIZE];

    spin_lock(&g_lock);

    const uint32_t user = g_user;

    secure_zero(&g_account, sizeof(g_account));
    g_refused = false;
    ++g_changes;
    spin_unlock(&g_lock);

    if (file_path(user, path, sizeof(path)) && file_exists(path) && !file_remove(path))
        log_warning("steam", "The saved Steam sign-in could not be deleted");
}

uint32_t steam_account_changes()
{
    return __atomic_load_n(&g_changes, __ATOMIC_ACQUIRE);
}

steam_t* steam_open_account(http_t* http, net_stop_t stopped)
{
    steam_account_t account;
    uint64_t refused = 0;

    if (!steam_account_get(&account))
        return nullptr;

    const uint32_t before = steam_account_changes();
    steam_t* const steam = steam_open(http, stopped, true, &account, &refused);

    secure_zero(&account, sizeof(account));

    if (!steam && steam_refused(refused))
    {
        spin_lock(&g_lock);

        if (g_changes == before)
        {
            g_refused = true;
            ++g_changes;
        }

        spin_unlock(&g_lock);
        log_warning("steam", "Steam no longer accepts the saved sign-in (%llu), sign in again", (unsigned long long)refused);
    }

    return steam;
}

steam_t* steam_open_best(http_t* http, net_stop_t stopped)
{
    steam_t* const steam = steam_open_account(http, stopped);

    return steam || (stopped && stopped()) ? steam : steam_open(http, stopped);
}
