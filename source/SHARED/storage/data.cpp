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

bool data_user_folder(uint32_t user, char* out, size_t size)
{
    char leaf[64];

    if (!user || snprintf(leaf, sizeof(leaf), "%s/%08x", DATA_USER_FOLDER, user) >= (int)sizeof(leaf) || !data_path(out, size, leaf))
        return false;

    return dir_exists(out) || dir_make_all(out);
}
