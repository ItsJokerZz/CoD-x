#pragma once

struct drive_space_t
{
    uint64_t available;
    bool     small_files;
    bool     mounted;
};

bool drive_space(const char* path, drive_space_t* out);
int remove_folder(const char* path);
