#pragma once

inline constexpr size_t PATCH_ROW_BYTES = 12;

struct patch_row_t
{
    const char* name;
    uintptr_t   address;
    uint8_t     bytes[PATCH_ROW_BYTES];
    size_t      size;
    const char* effect;
    uintptr_t   answer = 0;
};

bool patch_code(uintptr_t address, const void* data, size_t size);
bool patch_data(uintptr_t address, const void* data, size_t size);
bool patch_fill(uintptr_t address, uint8_t value, size_t size);
bool patch_jump(uintptr_t from, uintptr_t to);
bool patch_call(uintptr_t from, uintptr_t to);
bool patch_restore(uintptr_t address);
void patch_restore_all();

bool patch_rows_apply(const char* tag, const patch_row_t* rows, size_t count);

template <size_t COUNT>
bool patch_rows_apply(const char* tag, const patch_row_t (&rows)[COUNT])
{
    return patch_rows_apply(tag, rows, COUNT);
}

template <typename T>
bool patch_value(uintptr_t address, T value)
{
    return patch_code(address, &value, sizeof(T));
}
