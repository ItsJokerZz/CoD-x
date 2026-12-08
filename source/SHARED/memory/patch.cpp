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
        printf("[patch] write to 0x%llX didn't stick\n", (unsigned long long)address);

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
    const int64_t distance = (int64_t)to - (int64_t)(from + REL32_SIZE);

    if (distance < INT32_MIN || distance > INT32_MAX)
        return false;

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

    int restored = 0;

    for (int i = g_patches.count - 1; i >= 0; --i)
    {
        const patch_record_t& patch = g_patches.records[i];

        if (readable(patch.address, patch.size) && !memcmp((const void*)patch.address, patch.written, patch.size)
            && write_bytes(patch.address, patch.original, patch.size, patch.code))
            ++restored;

        codx_free(patch.original);
    }

    if (g_patches.count)
        printf("[patch] restored %d of %d patches\n", restored, g_patches.count);

    codx_free(g_patches.records);
    g_patches.records = nullptr;
    g_patches.count = 0;
    g_patches.capacity = 0;

    spin_unlock(&g_patches.lock);
}

enum class site_state
{
    mismatch,
    ready,
    done
};

struct site_plan_t
{
    pattern_t  expect;
    pattern_t  patch;
    uintptr_t  address;
    site_state state;
};

static bool plan_site(const patch_site_t& site, site_plan_t& plan)
{
    plan.state = site_state::mismatch;
    plan.address = 0;

    const uintptr_t base = (uintptr_t)get_base_address();

    if (!base || !pattern_parse(site.expect, plan.expect) || !pattern_parse(site.patch, plan.patch))
        return false;

    for (size_t i = 0; i < plan.patch.size; ++i)
        if (plan.patch.mask[i] != 0xFF)
            return false;

    if (site.patch_at + plan.patch.size > plan.expect.size)
        return false;

    plan.address = base + site.offset;

    if (!readable(plan.address, plan.expect.size))
        return true;

    const uint8_t* code = (const uint8_t*)plan.address;
    bool around = true;
    bool original = true;
    bool patched = true;

    for (size_t i = 0; i < plan.expect.size; ++i)
    {
        const bool equals = !((code[i] ^ plan.expect.bytes[i]) & plan.expect.mask[i]);

        if (i < site.patch_at || i >= site.patch_at + plan.patch.size)
        {
            around = around && equals;
        }
        else
        {
            original = original && equals;
            patched = patched && code[i] == plan.patch.bytes[i - site.patch_at];
        }
    }

    if (around)
        plan.state = patched ? site_state::done : original ? site_state::ready : site_state::mismatch;

    return true;
}

bool patch_apply(const patch_site_t* sites, size_t count)
{
    if (!sites || !count)
        return false;

    site_plan_t* plans = (site_plan_t*)codx_malloc(sizeof(site_plan_t) * count);

    if (!plans)
        return false;

    bool ok = true;

    for (size_t i = 0; i < count; ++i)
    {
        if (!plan_site(sites[i], plans[i]))
        {
            printf("[patch] %s is malformed\n", sites[i].name);
            ok = false;
        }
        else if (plans[i].state == site_state::mismatch)
        {
            char found[3 * PATTERN_MAX];
            bytes_format(plans[i].address, plans[i].expect.size, found, sizeof(found));
            printf("[patch] %s at +0x%llX does not match this build, found %s\n", sites[i].name, (unsigned long long)sites[i].offset, found);
            ok = false;
        }
    }

    size_t applied = 0;
    size_t already = 0;
    size_t index = 0;

    while (ok && index < count)
    {
        if (plans[index].state == site_state::done)
        {
            ++already;
        }
        else if (patch_code(plans[index].address + sites[index].patch_at, plans[index].patch.bytes, plans[index].patch.size))
        {
            ++applied;
        }
        else
        {
            printf("[patch] %s could not be written\n", sites[index].name);
            ok = false;
            break;
        }

        ++index;
    }

    if (!ok)
    {
        for (size_t i = index; i-- > 0;)
            if (plans[i].state == site_state::ready)
                patch_restore(plans[i].address + sites[i].patch_at);

        printf("[patch] nothing applied\n");
    }
    else
    {
        printf("[patch] %zu applied, %zu already applied\n", applied, already);
    }

    codx_free(plans);
    return ok;
}

bool patch_apply_one(const patch_site_t& site)
{
    return patch_apply(&site, 1);
}
