#include "includes.hpp"

static constexpr int PATCHES_INITIAL = 64;
static constexpr size_t REL32_SIZE = 5;
static constexpr uint8_t OPCODE_JMP = 0xE9;
static constexpr uint8_t OPCODE_CALL = 0xE8;

struct patch_record_t
{
    uintptr_t address;
    size_t    size;
    uint8_t*  original;
    uint8_t*  written;
    bool      code;
};

struct patch_state_t
{
    patch_record_t* records;
    int             count;
    int             capacity;
    volatile int    lock;
};

static patch_state_t g_patches;

static bool grow_records()
{
    const int capacity = g_patches.capacity ? g_patches.capacity * 2 : PATCHES_INITIAL;
    patch_record_t* grown = (patch_record_t*)codx_realloc(g_patches.records, sizeof(patch_record_t) * capacity);

    if (!grown)
        return false;

    g_patches.records = grown;
    g_patches.capacity = capacity;
    return true;
}

static patch_record_t* find_or_add_patch(uintptr_t address, size_t size, bool code)
{
    for (int i = 0; i < g_patches.count; ++i)
    {
        patch_record_t& patch = g_patches.records[i];

        if (patch.address == address && patch.size == size)
        {
            patch.code |= code;
            return &patch;
        }
    }

    if (g_patches.count == g_patches.capacity && !grow_records())
        return nullptr;

    uint8_t* bytes = (uint8_t*)codx_malloc(size * 2);

    if (!bytes)
        return nullptr;

    patch_record_t& patch = g_patches.records[g_patches.count++];
    patch = { address, size, bytes, bytes + size, code };
    memcpy(patch.original, (const void*)address, size);
    return &patch;
}

static bool write_bytes(uintptr_t address, const void* data, size_t size, bool code)
{
    if (code ? !unprotect(address, size) : !writable(address, size))
        return false;

    memcpy((void*)address, data, size);
    return true;
}

static bool write_patch(uintptr_t address, const void* data, size_t size, bool code)
{
    if (!data || !size || !readable(address, size))
        return false;

    spin_lock(&g_patches.lock);

    patch_record_t* patch = find_or_add_patch(address, size, code);
    bool ok = false;

    if (patch)
    {
        memcpy(patch->written, data, size);
        ok = write_bytes(address, data, size, code) && !memcmp((const void*)address, data, size);
    }

    spin_unlock(&g_patches.lock);

    if (patch && !ok)
        log_warning("patch", "a code write didn't stick");

    return ok;
}

bool patch_code(uintptr_t address, const void* data, size_t size)
{
    return write_patch(address, data, size, true);
}

bool patch_data(uintptr_t address, const void* data, size_t size)
{
    return write_patch(address, data, size, false);
}

static bool patch_relative(uintptr_t from, uintptr_t to, uint8_t opcode)
{
    int64_t distance = (int64_t)to - (int64_t)(from + REL32_SIZE);

    if (distance < INT32_MIN || distance > INT32_MAX)
    {
        to = hook_near_jump(from, to);

        if (!to)
            return false;

        distance = (int64_t)to - (int64_t)(from + REL32_SIZE);
    }

    const int32_t relative = (int32_t)distance;
    uint8_t code[REL32_SIZE];

    code[0] = opcode;
    memcpy(code + 1, &relative, sizeof(relative));

    return patch_code(from, code, sizeof(code));
}

bool patch_jump(uintptr_t from, uintptr_t to)
{
    return patch_relative(from, to, OPCODE_JMP);
}

bool patch_call(uintptr_t from, uintptr_t to)
{
    return patch_relative(from, to, OPCODE_CALL);
}

bool patch_fill(uintptr_t address, uint8_t value, size_t size)
{
    uint8_t* bytes = (uint8_t*)codx_malloc(size);

    if (!bytes)
        return false;

    memset(bytes, value, size);
    const bool ok = patch_code(address, bytes, size);
    codx_free(bytes);
    return ok;
}

bool patch_restore(uintptr_t address)
{
    bool found = false;

    spin_lock(&g_patches.lock);

    for (int i = g_patches.count - 1; i >= 0; --i)
    {
        patch_record_t& patch = g_patches.records[i];

        if (patch.address != address)
            continue;

        if (write_bytes(patch.address, patch.original, patch.size, patch.code))
        {
            memcpy(patch.written, patch.original, patch.size);
            found = true;
        }
    }

    spin_unlock(&g_patches.lock);
    return found;
}

void patch_restore_all()
{
    spin_lock(&g_patches.lock);

    for (int i = g_patches.count - 1; i >= 0; --i)
    {
        const patch_record_t& patch = g_patches.records[i];

        if (readable(patch.address, patch.size) && !memcmp((const void*)patch.address, patch.written, patch.size))
            write_bytes(patch.address, patch.original, patch.size, patch.code);

        codx_free(patch.original);
    }

    codx_free(g_patches.records);
    g_patches.records = nullptr;
    g_patches.count = 0;
    g_patches.capacity = 0;

    spin_unlock(&g_patches.lock);
}

bool patch_rows_apply(const char* tag, const patch_row_t* rows, size_t count)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    bool all = true;

    for (size_t i = 0; i < count; ++i)
    {
        const patch_row_t& row = rows[i];
        const uintptr_t address = base + row.address;
        const bool applied = row.answer ? patch_jump(address, base + row.answer) : patch_code(address, row.bytes, row.size);

        if (applied)
            continue;

        all = false;
        log_warning(tag, "%s could not be patched: %s", row.name, row.effect);
    }

    return all;
}
