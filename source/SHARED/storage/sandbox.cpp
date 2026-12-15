
#include "includes.hpp"
#include "SHARED/storage/sandbox.hpp"

const char* const SANDBOX_DRIVES[SANDBOX_DRIVE_COUNT] = {
    "ext0", "ext1", "ext2", "ext3", "ext4", "ext5", "ext6", "ext7",
    "usb0", "usb1", "usb2", "usb3", "usb4", "usb5", "usb6", "usb7",
};

bool SANDBOX_DRIVES_MOUNTED[SANDBOX_DRIVE_COUNT] = {};

#if __has_include("third_party/libjbc.h")
struct sandbox_dirent_t
{
    uint64_t d_fileno;
    int64_t d_off;
    uint16_t d_reclen;
    uint8_t d_type;
    uint8_t d_namlen;
    char d_name[256];
};

static int sandbox_has_entries(const char* path)
{
    char buffer[4096];

    const int fd = open(path, O_RDONLY);
    if (fd < 0)
        return -1;

    int result = 0;

    for (;;)
    {
        const int bytes = sceKernelGetdents(fd, buffer, sizeof(buffer));

        if (bytes < 0)
        {
            result = -1;
            break;
        }

        if (bytes == 0)
            break;

        int offset = 0;

        while (offset < bytes)
        {
            if (bytes - offset < (int)offsetof(sandbox_dirent_t, d_name))
            {
                result = -1;
                break;
            }

            const sandbox_dirent_t* entry =
                reinterpret_cast<const sandbox_dirent_t*>(buffer + offset);

            if (entry->d_reclen < offsetof(sandbox_dirent_t, d_name) + 1 ||
                entry->d_reclen > bytes - offset)
            {
                result = -1;
                break;
            }

            if (entry->d_namlen > 0 &&
                entry->d_namlen <= entry->d_reclen - offsetof(sandbox_dirent_t, d_name) &&
                !(entry->d_namlen == 1 && entry->d_name[0] == '.') &&
                !(entry->d_namlen == 2 && entry->d_name[0] == '.' && entry->d_name[1] == '.'))
            {
                result = 1;
                break;
            }

            offset += entry->d_reclen;
        }

        if (result != 0)
            break;
    }

    close(fd);
    return result;
}

static bool drive_reachable(const char* drive)
{
    char path[SANDBOX_PATH_SIZE];

    snprintf(path, sizeof(path), "%s/%s", SANDBOX_MOUNT_ROOT, drive);

    if (dir_exists(path))
        return true;

    snprintf(path, sizeof(path), "/%s", drive);

    return dir_exists(path);
}

bool sandbox_mount_drives()
{
    if (is_ps5())
        return true;

    char source[SANDBOX_PATH_SIZE];
    char name[SANDBOX_PATH_SIZE];
    char destination[SANDBOX_PATH_SIZE];

    for (int i = 0; i < SANDBOX_DRIVE_COUNT; ++i)
    {
        const char* drive = SANDBOX_DRIVES[i];

        if (SANDBOX_DRIVES_MOUNTED[i] || drive_reachable(drive))
            continue;

        snprintf(source, sizeof(source), "%s/%s", SANDBOX_MOUNT_ROOT, drive);
        snprintf(name, sizeof(name), "%s/%s", SANDBOX_MOUNT_ROOT + 1, drive);
        snprintf(destination, sizeof(destination), "%s/%s", SANDBOX_MOUNT_ROOT, drive);

        if (jbc_mount_in_sandbox(source, name) != 0)
            continue;

        const int has_entries = sandbox_has_entries(destination);

        if (has_entries == 1)
            SANDBOX_DRIVES_MOUNTED[i] = true;
        else
            jbc_unmount_in_sandbox(name);
    }

    return true;
}

bool sandbox_unmount_drives()
{
    bool success = true;

    if (is_ps5())
        return true;

    for (int i = 0; i < SANDBOX_DRIVE_COUNT; ++i)
    {
        if (!SANDBOX_DRIVES_MOUNTED[i])
            continue;

        char name[SANDBOX_PATH_SIZE];

        snprintf(name, sizeof(name), "%s/%s", SANDBOX_MOUNT_ROOT + 1, SANDBOX_DRIVES[i]);

        if (jbc_unmount_in_sandbox(name) == 0)
            SANDBOX_DRIVES_MOUNTED[i] = false;
        else
            success = false;
    }

    return success;
}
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
