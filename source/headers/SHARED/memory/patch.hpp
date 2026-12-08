#pragma once

struct patch_site_t
{
    const char* name;
    uint64_t    offset;
    const char* expect;
    size_t      patch_at;
    const char* patch;
};

bool patch_code(uintptr_t address, const void* data, size_t size);
bool patch_data(uintptr_t address, const void* data, size_t size);
bool patch_fill(uintptr_t address, uint8_t value, size_t size);
bool patch_jump(uintptr_t from, uintptr_t to);
bool patch_call(uintptr_t from, uintptr_t to);
bool patch_restore(uintptr_t address);
void patch_restore_all();

bool patch_apply(const patch_site_t* sites, size_t count);
bool patch_apply_one(const patch_site_t& site);

template <typename T>
bool patch_value(uintptr_t address, T value)
{
    return patch_code(address, &value, sizeof(T));
}
