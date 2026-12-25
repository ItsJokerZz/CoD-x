#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/asset_pools.hpp"

static constexpr int32_t ASSET_TYPES = 103;
static constexpr int32_t FIXED_TYPES[] = { 4, 5, 6, 9, 16, 19, 24, 25, 26, 40, 68, 81, 96 };
static constexpr uint32_t STEP_SHARE = 8;
static constexpr uint32_t STEP_MIN = 8;
static constexpr uint32_t STEP_MAX = 4096;
static constexpr size_t BATCH_SIZE = 0x100000;
static constexpr size_t PAGE = 0x4000;
static constexpr uint64_t RETRY_US = 2000000;
static constexpr uint32_t ENTRY_STEP = 4096;
static constexpr size_t ENTRY_SIZE = 32;
static constexpr uint64_t ENTRY_REACH = 0x80000000ull;

static void* DB_AllocXAssetEntry_s = nullptr;
static int g_lock = 0;
static uint64_t g_retry_after = 0;

asset_pool_t* t7_asset_pool(int32_t type)
{
    return (asset_pool_t*)game_offset(t7_addr::assets::g_assetPools) + type;
}

uint32_t t7_pool_left(int32_t type)
{
    const asset_pool_t* const pool = t7_asset_pool(type);

    const uint32_t taken = pool->used + t7_pool_room_kept(type);

    const uint32_t limit = pool->limit + t7_pool_room_beyond(type);

    return taken < limit ? limit - taken : 0;
}

void* t7_pool_memory(size_t size)
{
    size = (size + PAGE - 1) & ~(PAGE - 1);

    off_t physical = 0;
    void* at = nullptr;

    if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), size, PAGE, SCE_KERNEL_WB_ONION, &physical) != 0)
        return nullptr;

    if (sceKernelMapDirectMemory(&at, size, SCE_KERNEL_PROT_CPU_RW, 0, physical, PAGE) != 0 || !at)
    {
        sceKernelReleaseDirectMemory(physical, size);
        return nullptr;
    }

    return at;
}

void t7_pool_chain(uintptr_t first, size_t size, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
        *(uintptr_t*)(first + size * i) = i + 1 < count ? first + size * (i + 1) : 0;
}

static bool can_grow(int32_t type)
{
    if (type < 0 || type >= ASSET_TYPES)
        return false;

    for (const int32_t fixed : FIXED_TYPES)
        if (type == fixed)
            return false;

    return true;
}

static void grow_pool(int32_t type, asset_pool_t* pool)
{
    if (pool->free || !pool->size || (g_retry_after && sceKernelGetProcessTime() < g_retry_after))
        return;

    uint32_t step = pool->limit / STEP_SHARE;

    step = step < STEP_MIN ? STEP_MIN : step > STEP_MAX ? STEP_MAX : step;

    if (step > BATCH_SIZE / pool->size)
        step = pool->size > BATCH_SIZE ? 1 : (uint32_t)(BATCH_SIZE / pool->size);

    const uintptr_t block = (uintptr_t)t7_pool_memory((size_t)pool->size * step);

    if (!block)
    {
        g_retry_after = sceKernelGetProcessTime() + RETRY_US;
        log_warning("maps", "The game's room for assets of type %d is full (%u) and there is no memory for more.", type, pool->limit);
        return;
    }

    t7_pool_chain(block, pool->size, step);
    log_info("maps", "The game's room for assets of type %d was full (%u), %u more fit now.", type, pool->limit, step);

    pool->limit += step;
    pool->free = block;
}

void t7_asset_room(int32_t type, uintptr_t header)
{
    t7_pool_room_start();

    if (type == T7_POOL_MATERIAL)
    {
        spin_lock(&g_lock);
        t7_pool_room_material(header);
        spin_unlock(&g_lock);
    }

    if (type == T7_POOL_IMAGE)
    {
        spin_lock(&g_lock);
        t7_pool_room_image(header);
        spin_unlock(&g_lock);
    }

    if (!can_grow(type))
        return;

    asset_pool_t* const pool = t7_asset_pool(type);

    if (pool->free || pool->single)
        return;

    spin_lock(&g_lock);
    grow_pool(type, pool);
    spin_unlock(&g_lock);
}

static uint64_t DB_AllocXAssetEntry_d(HOOK_ARGS)
{
    uintptr_t* const head = (uintptr_t*)game_offset(t7_addr::assets::g_freeAssetEntryHead);

    if (!*head)
    {
        const uintptr_t entries = game_offset(t7_addr::assets::g_assetEntryPool);
        const uintptr_t block = (uintptr_t)t7_pool_memory(ENTRY_SIZE * (ENTRY_STEP + 1));
        const uintptr_t first = block + ((entries - block) & (ENTRY_SIZE - 1));

        if (block > entries && (first + ENTRY_SIZE * ENTRY_STEP - entries) / ENTRY_SIZE < ENTRY_REACH)
        {
            t7_pool_chain(first, ENTRY_SIZE, ENTRY_STEP);
            *head = first;
            log_info("maps", "The game's asset list was full, %u more fit now.", ENTRY_STEP);
        }
        else
        {
            log_warning("maps", "The game's asset list is full and there is no memory for more.");
        }
    }

    return ((hook_passthrough_t)DB_AllocXAssetEntry_s)(HOOK_FORWARD);
}

void t7_asset_room_install()
{
    t7_pool_room_install();

    if (!HOOK(DB_AllocXAssetEntry, game_offset(t7_addr::assets::DB_AllocXAssetEntry)))
        log_warning("maps", "Big maps with big mods may not load, a hook failed.");
}
