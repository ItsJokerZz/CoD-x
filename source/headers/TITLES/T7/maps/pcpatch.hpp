#pragma once

#include <stddef.h>
#include <stdint.h>

enum pcpatch_result_t
{
    PCPATCH_NONE,
    PCPATCH_APPLIED,
    PCPATCH_OTHER_BASE,
    PCPATCH_FAILED,
};

bool t7_pcpatch_path(const char* zone_path, char* out, size_t size);
pcpatch_result_t t7_pcpatch_size(const char* zone_path, const uint8_t* header, uint64_t* patched_size, char* error, size_t error_size);
pcpatch_result_t t7_pcpatch_read(const char* zone_path, uint8_t* header, uint8_t** zone, uint64_t* patched_size, char* error, size_t error_size);
