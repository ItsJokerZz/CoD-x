#include "includes.hpp"

static constexpr size_t TITLE_DIR_BUFFER = 128;

static bool build_path(char* out, size_t size, const char* directory, const char* leaf)
{
    if (!out || !size)
        return false;

    const int length = leaf && leaf[0] ? snprintf(out, size, "%s/%s", directory, leaf) : snprintf(out, size, "%s", directory);
    return length > 0 && (size_t)length < size;
}

static bool title_directory(char* out, size_t size)
{
    const char* tag = game_tag(g_game);
    return tag && snprintf(out, size, "%s/%s", DATA_ROOT, tag) < (int)size;
}

bool data_root_path(char* out, size_t size, const char* leaf)
{
    return build_path(out, size, DATA_ROOT, leaf);
}

bool data_path(char* out, size_t size, const char* leaf)
{
    char directory[TITLE_DIR_BUFFER];

    return title_directory(directory, sizeof(directory)) && build_path(out, size, directory, leaf);
}

bool data_ensure_dirs()
{
    char directory[TITLE_DIR_BUFFER];

    return title_directory(directory, sizeof(directory)) && dir_make_all(directory);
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
    { "modified", "earned", nullptr },
    { "modified", "loot", nullptr },
};

static const char* user_kind(const char* leaf)
{
    if (strchr(leaf, '/'))
        return nullptr;

    const size_t length = strlen(leaf);

    for (const user_kind_t& kind : USER_KINDS)
    {
        if (kind.prefix && strncmp(leaf, kind.prefix, strlen(kind.prefix)))
            continue;

        if (kind.suffix && (length < strlen(kind.suffix) || strcmp(leaf + length - strlen(kind.suffix), kind.suffix)))
            continue;

        return kind.folder;
    }

    return nullptr;
}

bool data_user_sorted(const char* folder, const char* leaf, char* out, size_t size)
{
    if (!folder || !leaf || !out || !size)
        return false;

    const char* const kind = user_kind(leaf);

    if (!kind)
        return build_path(out, size, folder, leaf);

    char sub[TITLE_DIR_BUFFER * 2];

    if (!build_path(sub, sizeof(sub), folder, kind) || !(dir_exists(sub) || dir_make_all(sub)))
        return false;

    return build_path(out, size, sub, leaf);
}

bool data_user_folder(uint32_t user, char* out, size_t size)
{
    char leaf[64];

    if (!user || snprintf(leaf, sizeof(leaf), "%s/%08x", DATA_USER_FOLDER, user) >= (int)sizeof(leaf) || !data_path(out, size, leaf))
        return false;

    return dir_exists(out) || dir_make_all(out);
}
