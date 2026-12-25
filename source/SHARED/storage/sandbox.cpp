
#include "includes.hpp"
#include "SHARED/storage/sandbox.hpp"

const char* const SANDBOX_DRIVES[SANDBOX_DRIVE_COUNT] = {
    "ext0", "ext1", "ext2", "ext3", "ext4", "ext5", "ext6", "ext7",
    "usb0", "usb1", "usb2", "usb3", "usb4", "usb5", "usb6", "usb7",
};

bool SANDBOX_DRIVES_MOUNTED[SANDBOX_DRIVE_COUNT] = {};

#if __has_include("third_party/libjbc.h")
#endif

static bool add_root(sandbox_path_t* out, int max, int* count, const char* path)
{
    if (*count >= max || !dir_exists(path))
        return false;

    snprintf(out[*count].path, sizeof(out[*count].path), "%s", path);
    ++*count;
    return true;
}

int sandbox_roots(sandbox_path_t* out, int max)
{
    int count = 0;
    char path[SANDBOX_PATH_SIZE];

    add_root(out, max, &count, SANDBOX_DATA_ROOT);

    for (const char* drive : SANDBOX_DRIVES)
    {
        snprintf(path, sizeof(path), "%s/%s", SANDBOX_MOUNT_ROOT, drive);
        add_root(out, max, &count, path);

        snprintf(path, sizeof(path), "/%s", drive);
        add_root(out, max, &count, path);
    }

    return count;
}

int sandbox_folders(const char* leaf, sandbox_path_t* out, int max)
{
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int root_count = sandbox_roots(roots, SANDBOX_ROOT_COUNT);
    char path[SANDBOX_PATH_SIZE];
    int count = 0;

    for (int i = 0; i < root_count; ++i)
    {
        const int length = snprintf(path, sizeof(path), "%s/%s", roots[i].path, leaf);

        if (length > 0 && (size_t)length < sizeof(path))
            add_root(out, max, &count, path);
    }

    return count;
}

int sandbox_title_folders(const char* leaf, sandbox_path_t* out, int max)
{
    const char* const tag = game_tag(g_game);
    char path[SANDBOX_PATH_SIZE];

    if (!tag || snprintf(path, sizeof(path), "%s/%s/%s", SANDBOX_CODX_FOLDER, tag, leaf) >= (int)sizeof(path))
        return 0;

    return sandbox_folders(path, out, max);
}

bool sandbox_title_file(const char* leaf, char* out, size_t size)
{
    const char* const tag = game_tag(g_game);
    sandbox_path_t roots[SANDBOX_ROOT_COUNT];
    const int root_count = tag && leaf && out && size ? sandbox_roots(roots, SANDBOX_ROOT_COUNT) : 0;

    for (int i = 0; i < root_count; ++i)
    {
        const int length = snprintf(out, size, "%s/%s/%s/%s", roots[i].path, SANDBOX_CODX_FOLDER, tag, leaf);

        if (length > 0 && (size_t)length < size && file_exists(out))
            return true;
    }

    if (out && size)
        out[0] = 0;

    return false;
}

bool sandbox_is_external(const char* path)
{
    return path && strncmp(path, SANDBOX_DATA_ROOT, sizeof(SANDBOX_DATA_ROOT) - 1);
}

bool sandbox_is_usb(const char* path)
{
    static constexpr char USB_PREFIX[] = "/usb";
    static constexpr size_t MOUNT_LENGTH = sizeof(SANDBOX_MOUNT_ROOT) - 1;

    if (!path)
        return false;

    if (!strncmp(path, SANDBOX_MOUNT_ROOT, MOUNT_LENGTH) && path[MOUNT_LENGTH] == '/')
        path += MOUNT_LENGTH;

    return !strncmp(path, USB_PREFIX, sizeof(USB_PREFIX) - 1);
}
