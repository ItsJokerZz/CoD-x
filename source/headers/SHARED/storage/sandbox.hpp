#pragma once

inline constexpr int SANDBOX_DRIVE_COUNT = 16;
inline constexpr int SANDBOX_ROOT_COUNT = 1 + 2 * SANDBOX_DRIVE_COUNT;
inline constexpr size_t SANDBOX_PATH_SIZE = 256;
inline constexpr char SANDBOX_DATA_ROOT[] = "/data";
inline constexpr char SANDBOX_MOUNT_ROOT[] = "/mnt";
inline constexpr char SANDBOX_CODX_FOLDER[] = "CoD-x";

extern const char* const SANDBOX_DRIVES[SANDBOX_DRIVE_COUNT];
extern bool SANDBOX_DRIVES_MOUNTED[SANDBOX_DRIVE_COUNT];

struct sandbox_path_t
{
    char path[SANDBOX_PATH_SIZE];
};

bool sandbox_mount_drives();
bool sandbox_unmount_drives();

int sandbox_roots(sandbox_path_t* out, int max);
int sandbox_folders(const char* leaf, sandbox_path_t* out, int max);
int sandbox_title_folders(const char* leaf, sandbox_path_t* out, int max);
bool sandbox_title_file(const char* leaf, char* out, size_t size);
bool sandbox_is_external(const char* path);
bool sandbox_is_usb(const char* path);