#pragma once

struct zone_patch_range_t
{
    uint64_t offset;
    uint32_t size;
    uint8_t* out;
};

bool t7_zone_patch_read(const char* ff_path, const char* fd_path, const zone_patch_range_t* ranges, int count, char* error, size_t error_size);
