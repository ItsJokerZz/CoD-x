#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
static constexpr uint64_t SCRIPT_ASSET_TYPE = 54;
static constexpr char ZM_SCRIPT[] = "scripts/zm/_zm.gsc";
static constexpr char ZM_OOB_FUNCTION[] = "in_life_brush";
static constexpr char MP_OOB_SCRIPT[] = "scripts/shared/_oob.gsc";
static constexpr char MP_OOB_FUNCTION[] = "istouchinganyoobtrigger";
static constexpr const char* LIMIT_FUNCTIONS[] = { "player_too_many_weapons_monitor", "player_too_many_weapons_monitor_takeaway_sequence",
    "player_too_many_weapons_monitor_takeaway_simultaneous" };
static constexpr uint64_t LIMIT_CHECK_US = 1000000;
static constexpr size_t SCRIPT_ASSET_SIZE = 24;
static constexpr size_t SCRIPT_LENGTH = 8;
static constexpr size_t SCRIPT_BUFFER = 16;
static constexpr uint32_t SCRIPT_HEADER = 0x48;
static constexpr size_t SCRIPT_EXPORTS = 0x20;
static constexpr size_t SCRIPT_EXPORT_COUNT = 0x3A;
static constexpr uint32_t SCRIPT_EXPORT_SIZE = 20;
static constexpr size_t SCRIPT_EXPORT_CODE = 4;
static constexpr size_t SCRIPT_EXPORT_NAME = 8;
static constexpr uint16_t SCRIPT_OP_END = 0x0010;
static constexpr uint32_t SCRIPT_HASH_BASIS = 0x4B9ACE2F;
static constexpr uint32_t SCRIPT_HASH_PRIME = 0x1000193;
static constexpr size_t LOCALS_COUNT = 2;
static constexpr uint8_t LOCALS_MAX = 16;
static constexpr uint8_t RETURN_TRUE[] = { 0x60, 0x00, 0x01, 0x00, 0x91, 0x02 };
static constexpr uint8_t RETURN_FALSE[] = { 0x60, 0x00, 0x00, 0x00, 0x91, 0x02 };

struct oob_patch_t
{
    uintptr_t code;
    uint8_t   saved[sizeof(RETURN_TRUE)];
};

static oob_patch_t g_oob_zm = {};
static oob_patch_t g_oob_mp = {};
static uintptr_t g_limit_patched = 0;
static uint64_t g_limit_checked = 0;

static uint32_t script_hash(const char* name)
{
    uint32_t hash = SCRIPT_HASH_BASIS;

    for (const char* c = name; *c; ++c)
        hash = (hash ^ (uint8_t)tolower((uint8_t)*c)) * SCRIPT_HASH_PRIME;

    return hash * SCRIPT_HASH_PRIME;
}

static bool span_writable(uintptr_t address, uintptr_t end, bool fix)
{
    while (address < end)
    {
        SceKernelVirtualQueryInfo info;

        if (sceKernelVirtualQuery((void*)address, 0, &info, sizeof(info)) < 0 || (uintptr_t)info.start > address)
            return false;

        const uintptr_t region_end = (uintptr_t)info.end < end ? (uintptr_t)info.end : end;

        if ((info.protection & SCE_KERNEL_PROT_CPU_WRITE) == 0)
        {
            if (!fix)
                return false;

            const uintptr_t page = 0x4000;
            const uintptr_t start = address & ~(page - 1);
            const uintptr_t stop = (region_end + page - 1) & ~(page - 1);

            if (sceKernelMprotect((const void*)start, stop - start, info.protection | PROT_READ | PROT_WRITE) != SCE_OK && !unprotect(start, stop - start))
                return false;
        }

        address = region_end;
    }

    return true;
}

static bool script_writable(uint8_t* buffer, uint32_t size)
{
    const uintptr_t start = (uintptr_t)buffer;
    const uintptr_t end = start + size;

    if (!valid_address(start) || end <= start)
        return false;

    if (span_writable(start, end, false))
        return true;

    span_writable(start, end, true);

    return span_writable(start, end, false);
}

static uintptr_t script_export(uint8_t* buffer, uint32_t size, const char* function)
{
    const uint32_t exports = *(const uint32_t*)(buffer + SCRIPT_EXPORTS);
    const uint16_t export_count = *(const uint16_t*)(buffer + SCRIPT_EXPORT_COUNT);
    const uint32_t hash = script_hash(function);

    for (uint32_t i = 0; i < export_count; ++i)
    {
        const uint32_t entry = exports + SCRIPT_EXPORT_SIZE * i;

        if (entry + SCRIPT_EXPORT_SIZE > size || *(const uint32_t*)(buffer + entry + SCRIPT_EXPORT_NAME) != hash)
            continue;

        const uint32_t code = *(const uint32_t*)(buffer + entry + SCRIPT_EXPORT_CODE);

        return code + sizeof(RETURN_TRUE) <= size ? (uintptr_t)(buffer + code) : 0;
    }
    return 0;
}

static uintptr_t script_body(uintptr_t function, uintptr_t end)
{
    if (!function || function + LOCALS_COUNT + 1 > end)
        return 0;

    const uint8_t locals = *(const uint8_t*)(function + LOCALS_COUNT);

    if (locals == 0 || locals > LOCALS_MAX)
        return 0;

    uintptr_t at = function + LOCALS_COUNT + 1;

    for (uint8_t i = 0; i < locals; ++i)
        at = ((at + 3) & ~(uintptr_t)3) + sizeof(uint32_t) + 1;

    at = (at + 1) & ~(uintptr_t)1;

    return at + sizeof(RETURN_TRUE) <= end ? at : 0;
}

static void out_of_bounds_tick(oob_patch_t& patch, uint8_t* buffer, uint32_t size, const char* function, const uint8_t* value)
{
    const uintptr_t start = buffer ? script_export(buffer, size, function) : 0;
    const uintptr_t code = script_body(start, (uintptr_t)buffer + size);

    if (patch.code && patch.code != code)
        patch.code = 0;

    const bool wanted = code && server_running() && cheats_on();

    if (wanted && !patch.code)
    {
        memcpy(patch.saved, (const void*)code, sizeof(patch.saved));
        memcpy((void*)code, value, sizeof(patch.saved));
        patch.code = code;
    }
    else if (!wanted && patch.code && readable(patch.code, sizeof(patch.saved)))
    {
        memcpy((void*)patch.code, patch.saved, sizeof(patch.saved));
        patch.code = 0;
    }
}

static void mp_out_of_bounds_tick()
{
    const uintptr_t asset = ((find_asset_t)game_offset(t7_addr::assets::DB_FindXAssetHeader))(SCRIPT_ASSET_TYPE, MP_OOB_SCRIPT, 0, 0);

    if (!asset || !readable(asset, SCRIPT_ASSET_SIZE))
        return;

    uint8_t* const buffer = *(uint8_t* const*)(asset + SCRIPT_BUFFER);
    const uint32_t size = *(const uint32_t*)(asset + SCRIPT_LENGTH);

    if (buffer && size >= SCRIPT_HEADER && script_writable(buffer, size))
        out_of_bounds_tick(g_oob_mp, buffer, size, MP_OOB_FUNCTION, RETURN_FALSE);
}

void weapon_limit_tick()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (now - g_limit_checked < LIMIT_CHECK_US)
        return;

    g_limit_checked = now;

    mp_out_of_bounds_tick();

    const uintptr_t asset = ((find_asset_t)game_offset(t7_addr::assets::DB_FindXAssetHeader))(SCRIPT_ASSET_TYPE, ZM_SCRIPT, 0, 0);

    if (!asset || !readable(asset, SCRIPT_ASSET_SIZE))
        return;

    uint8_t* const buffer = *(uint8_t* const*)(asset + SCRIPT_BUFFER);
    const uint32_t size = *(const uint32_t*)(asset + SCRIPT_LENGTH);

    if (buffer && size >= SCRIPT_HEADER && script_writable(buffer, size))
        out_of_bounds_tick(g_oob_zm, buffer, size, ZM_OOB_FUNCTION, RETURN_TRUE);

    if (!buffer || (uintptr_t)buffer == g_limit_patched || size < SCRIPT_HEADER || !script_writable(buffer, size))
        return;

    const uint32_t exports = *(const uint32_t*)(buffer + SCRIPT_EXPORTS);
    const uint16_t export_count = *(const uint16_t*)(buffer + SCRIPT_EXPORT_COUNT);

    for (const char* function : LIMIT_FUNCTIONS)
    {
        const uint32_t hash = script_hash(function);

        for (uint32_t i = 0; i < export_count; ++i)
        {
            const uint32_t entry = exports + SCRIPT_EXPORT_SIZE * i;

            if (entry + SCRIPT_EXPORT_SIZE > size || *(const uint32_t*)(buffer + entry + SCRIPT_EXPORT_NAME) != hash)
                continue;

            const uint32_t code = *(const uint32_t*)(buffer + entry + SCRIPT_EXPORT_CODE);
            const uintptr_t body = code < size ? script_body((uintptr_t)(buffer + code), (uintptr_t)buffer + size) : 0;

            if (body)
                *(uint16_t*)body = SCRIPT_OP_END;
        }
    }

    g_limit_patched = (uintptr_t)buffer;
}
}
