#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/zone_internal.hpp"

using namespace t7_zones;

static constexpr uint32_t SOUND_STOCK = 0x120412E0;
static constexpr uint32_t SOUND_WANTED = 0x30000000;
static constexpr uint32_t LUI_STOCK = 0x3C00000;
static constexpr uint32_t LUI_WANTED = 0x8000000;
static constexpr uint32_t SHARE_ALIGN = 4 * 1024 * 1024;
static constexpr uint64_t FULL_SHARE_FROM = 5416ull * 1024 * 1024;
static constexpr uint64_t EXTRA_SHARE_FROM = 4096ull * 1024 * 1024;
static constexpr uint64_t DIRECT_STOCK = 0x156800000ull;
static constexpr uint64_t DIRECT_EXTRA_MINIMUM_PS4 = 1024ull * 1024 * 1024;
static constexpr uint64_t DIRECT_EXTRA_MINIMUM_PS5 = 256ull * 1024 * 1024;
static constexpr size_t ARENA_EXTRA_ALIGN = 2ull * 1024 * 1024;
static constexpr size_t NAME_CACHE_SIZE = 64ull * 1024 * 1024;

bool t7_zones::g_owned = false;
uintptr_t t7_zones::g_block = 0;
size_t t7_zones::g_block_size = 0;
static size_t g_extra_unclaimed = 0;
uintptr_t t7_zones::g_cache_block = 0;
size_t t7_zones::g_cache_size = 0;
static size_t g_zones_kept = 0;

static constexpr size_t RECORD_POOL_SIZE = 192ull * 1024 * 1024;
static constexpr size_t SPARE_HEAP_SIZE = 112ull * 1024 * 1024;
static constexpr size_t GAME_EXTRA_NEEDED = 2048ull * 1024 * 1024;
static constexpr size_t GAME_SHARE_DENOMINATOR = 8;
static constexpr size_t GAME_SHARE_MINIMUM = 256ull * 1024 * 1024;
static constexpr size_t GAME_SHARE_MAXIMUM = 1024ull * 1024 * 1024;
static constexpr size_t GAME_SHARE_ALIGN = 64ull * 1024 * 1024;

static size_t g_game_share = 0;
static uintptr_t g_sound_block = 0;
static uint32_t g_sound_size = SOUND_WANTED;
static uint32_t g_lui_size = LUI_WANTED;

static uint64_t fair_share(uint64_t wanted, uint64_t free_now)
{
    if (free_now >= FULL_SHARE_FROM)
        return wanted;

    return wanted * (free_now >> 20) / (FULL_SHARE_FROM >> 20) & ~(uint64_t)(SHARE_ALIGN - 1);
}

static uint32_t above_stock(uint32_t stock, uint32_t wanted, uint64_t free_now)
{
    if (free_now >= FULL_SHARE_FROM)
        return wanted;

    if (free_now <= EXTRA_SHARE_FROM)
        return stock;

    const uint64_t extra = (uint64_t)(wanted - stock) * ((free_now - EXTRA_SHARE_FROM) >> 20) / ((FULL_SHARE_FROM - EXTRA_SHARE_FROM) >> 20);

    return (uint32_t)((stock + extra) & ~(uint64_t)(SHARE_ALIGN - 1));
}

static uintptr_t sound_memory(size_t size, size_t align, uint32_t flags, int32_t stack)
{
    if (g_sound_block && size == g_sound_size)
        return g_sound_block;

    return ((pmem_alloc_t)((uintptr_t)get_base_address() + t7_addr::memory::PMem_Alloc))(SOUND_STOCK, align, flags, stack);
}

static void reserve_sound(uintptr_t base)
{
    char info[ARENA_INFO_SIZE];
    size_t mapped = 0;
    const uint32_t size = g_sound_size;

    if (size <= SOUND_STOCK)
        return;

    void* const block = arena_map_block(size, size, &mapped, info, sizeof(info));

    if (!block || mapped < size)
        return;

    const bool sized = patch_value(base + t7_addr::sound::SND_Init_memorySize, size) && patch_value(base + t7_addr::sound::SND_Init_memoryClear, size) &&
                       patch_value(base + t7_addr::sound::SND_Init_memoryLimit, size);

    if (!sized || !patch_call(base + t7_addr::sound::SND_Init_memoryAlloc, (uintptr_t)&sound_memory))
    {
        patch_restore(base + t7_addr::sound::SND_Init_memorySize);
        patch_restore(base + t7_addr::sound::SND_Init_memoryClear);
        patch_restore(base + t7_addr::sound::SND_Init_memoryLimit);
        log_error("maps", "Couldn't patch the game's sound memory, some PC maps may miss sounds");
        return;
    }

    g_sound_block = (uintptr_t)block;
}

static uintptr_t g_lui_block = 0;

static uintptr_t lui_memory(size_t size, size_t align, uint32_t flags, int32_t stack)
{
    if (g_lui_block && size == g_lui_size)
        return g_lui_block;

    return ((pmem_alloc_t)((uintptr_t)get_base_address() + t7_addr::memory::PMem_Alloc))(LUI_STOCK, align, flags, stack);
}

static void reserve_lui(uintptr_t base)
{
    char info[ARENA_INFO_SIZE];
    size_t mapped = 0;
    const uint32_t size = g_lui_size;

    if (size <= LUI_STOCK)
        return;

    void* const block = arena_map_block(size, size, &mapped, info, sizeof(info));

    if (!block || mapped < size)
        return;

    const bool sized = patch_value(base + t7_addr::memory::Com_Init_luiPoolSize, size) && patch_value(base + t7_addr::memory::LUI_CoD_Init_poolSize, size);

    if (!sized || !patch_call(base + t7_addr::memory::Com_Init_luiPoolAlloc, (uintptr_t)&lui_memory))
    {
        patch_restore(base + t7_addr::memory::Com_Init_luiPoolSize);
        patch_restore(base + t7_addr::memory::LUI_CoD_Init_poolSize);
        log_error("maps", "Couldn't patch the game's menu memory");
        return;
    }

    g_lui_block = (uintptr_t)block;
}

uint64_t t7_lui_pool_bytes()
{
    return g_lui_block ? g_lui_size : LUI_STOCK;
}

static constexpr uint64_t GAME_POOL_MOST = 0x127800000ull;
static constexpr uint64_t GAME_POOL_MOST_PRO = 0x156200000ull;
static constexpr int32_t GAME_POOL_MARGIN = 8;
static constexpr uint64_t GAME_POOL_STEP = 8ull * 1024 * 1024;
static constexpr uint64_t GAME_POOL_LEAST = 1024ull * 1024 * 1024;

static bool game_pool_fits(uint64_t pool)
{
    const size_t second = (size_t)(pool >> 18) * LEND_PAGE;
    const size_t first = (size_t)(pool >> 16) * LEND_PAGE - second;
    const off_t end = (off_t)sceKernelGetDirectMemorySize();
    off_t first_at = 0;
    off_t second_at = 0;

    if (sceKernelAllocateDirectMemory(0, end, first, LEND_PAGE, SCE_KERNEL_WC_GARLIC, &first_at) < 0)
        return false;

    const bool fits = sceKernelAllocateDirectMemory(0, end, second, LEND_PAGE, SCE_KERNEL_WB_ONION, &second_at) >= 0;

    if (fits)
        sceKernelReleaseDirectMemory(second_at, second);

    sceKernelReleaseDirectMemory(first_at, first);

    return fits;
}

static int32_t fit_game_pool(int32_t megabytes)
{
    const uint64_t most = sceKernelIsNeoMode() ? GAME_POOL_MOST_PRO : GAME_POOL_MOST;

    if (megabytes <= GAME_POOL_MARGIN)
        return megabytes;

    const uint64_t asked = (uint64_t)(megabytes - GAME_POOL_MARGIN) << 20;
    const uint64_t start = asked < most ? asked : most;
    uint64_t pool = start;

    while (pool > GAME_POOL_LEAST && !game_pool_fits(pool))
        pool -= GAME_POOL_STEP;

    if (pool == start)
        return megabytes;

    log_warning("memory", "The free memory is in pieces, the game gets %d MB instead of %d MB", (int)(pool >> 20) + GAME_POOL_MARGIN, megabytes);

    return (int32_t)(pool >> 20) + GAME_POOL_MARGIN;
}

static void* PMem_Init_s = nullptr;

static uint64_t PMem_Init_d(HOOK_ARGS)
{
    int32_t* const megabytes = (int32_t*)((uintptr_t)get_base_address() + t7_addr::memory::directMemoryMegabytes);
    const int32_t measured = (int32_t)(arena_direct_free() >> 20);
    const int32_t available = measured > 0 && measured < *megabytes ? measured : *megabytes;
    const int32_t unclaimed = (int32_t)(g_extra_unclaimed >> 20);
    const size_t maps = g_block_size + (g_record_pool_ready ? RECORD_POOL_SIZE : 0) + g_cache_size + g_zones_kept;
    size_t flexible = 0;

    *megabytes = fit_game_pool(available - (unclaimed < available ? unclaimed : 0));

    sceKernelAvailableFlexibleMemorySize(&flexible);
    log_info("memory", "%d MB for the game, %u MB for PC maps, %u MB for sounds, %u MB for menus, %u KB for threads", *megabytes, (unsigned)(maps >> 20),
        (unsigned)((g_sound_block ? g_sound_size : SOUND_STOCK) >> 20), (unsigned)((g_lui_block ? g_lui_size : LUI_STOCK) >> 20), (unsigned)(flexible / 1024));

    return ((hook_passthrough_t)PMem_Init_s)(HOOK_FORWARD);
}

void t7_zoneload_reserve()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uint64_t pool = *(const uint64_t*)(base + t7_addr::memory::mainPoolSize);

    if (pool)
    {
        log_error("maps", "CoD-x started too late to keep memory for PC maps");
        t7_render_fit(0);
        return;
    }

    if (!HOOK(PMem_Init, base + t7_addr::memory::PMem_Init))
    {
        log_error("maps", "Couldn't hook the game's memory setup, no memory is kept for PC maps");
        t7_render_fit(0);
        return;
    }

    char info[ARENA_INFO_SIZE];
    size_t mapped = 0;
    const uint64_t direct_total = (uint64_t)sceKernelGetDirectMemorySize();
    const uint64_t extra_minimum = is_ps5() ? DIRECT_EXTRA_MINIMUM_PS5 : DIRECT_EXTRA_MINIMUM_PS4;
    const size_t reported = direct_total >= DIRECT_STOCK + extra_minimum ? (size_t)(direct_total - DIRECT_STOCK) : 0;
    const size_t free_now = arena_direct_free();
    const size_t block_wanted = (size_t)fair_share(ARENA_WANTED, free_now);
    size_t extra = 0;

    g_sound_size = above_stock(SOUND_STOCK, SOUND_WANTED, free_now);
    g_lui_size = above_stock(LUI_STOCK, LUI_WANTED, free_now);

    if (reported)
    {
        const size_t usable = free_now > DIRECT_STOCK ? free_now - (size_t)DIRECT_STOCK : 0;

        extra = (usable < reported ? usable : reported) & ~(ARENA_EXTRA_ALIGN - 1);
    }

    const size_t extra_found = extra;

    if (extra > NAME_CACHE_SIZE * 2)
    {
        char cache_info[ARENA_INFO_SIZE];
        size_t cache_mapped = 0;
        void* const cache = arena_map_block(NAME_CACHE_SIZE, NAME_CACHE_SIZE, &cache_mapped, cache_info, sizeof(cache_info));

        if (cache)
        {
            g_cache_block = (uintptr_t)cache;
            g_cache_size = cache_mapped;
            extra -= cache_mapped;
        }
    }

    const size_t render = t7_render_fit(extra & ~(GAME_SHARE_ALIGN - 1));

    if (extra >= GAME_EXTRA_NEEDED)
    {
        size_t share = extra / GAME_SHARE_DENOMINATOR;

        if (share < GAME_SHARE_MINIMUM)
            share = GAME_SHARE_MINIMUM;

        if (share > GAME_SHARE_MAXIMUM)
            share = GAME_SHARE_MAXIMUM;

        g_game_share = (share + render) & ~(GAME_SHARE_ALIGN - 1);
        extra -= g_game_share;
    }
    else if (render)
    {
        g_game_share = (render + GAME_SHARE_ALIGN - 1) & ~(GAME_SHARE_ALIGN - 1);
        extra -= g_game_share;
    }

    const size_t extra_all = extra;

    g_zones_kept = t7_zonecache_reserve(extra_all);
    extra -= g_zones_kept;

    void* block = extra ? arena_map_block(ARENA_WANTED + extra, ARENA_WANTED + extra, &mapped, info, sizeof(info)) : nullptr;

    if (!block)
    {
        extra = 0;
        block = arena_map_block(block_wanted, block_wanted, &mapped, info, sizeof(info));

        if (!block && block_wanted > ARENA_MINIMUM)
            block = arena_map_block(block_wanted, ARENA_MINIMUM, &mapped, info, sizeof(info));
    }

    const size_t claimed = extra + g_cache_size + g_zones_kept + g_game_share;

    g_extra_unclaimed = extra_found > claimed ? extra_found - claimed : 0;

    if (block)
    {
        g_block = (uintptr_t)block;
        g_block_size = mapped;
        g_owned = true;
    }

    if (g_owned && g_block_size > RECORD_POOL_SIZE + ARENA_MINIMUM)
    {
        g_block_size -= RECORD_POOL_SIZE;
        heap_init(&g_record_pool, (void*)(g_block + g_block_size), RECORD_POOL_SIZE - SPARE_HEAP_SIZE);
        arena_spare_attach((void*)(g_block + g_block_size + RECORD_POOL_SIZE - SPARE_HEAP_SIZE), SPARE_HEAP_SIZE);
        g_record_pool_ready = true;
    }

    if (g_record_pool_ready && g_block_size > LEND_KEEP_MIN)
    {
        const uint32_t pages = (uint32_t)((g_block_size - LEND_KEEP_MIN) / LEND_PAGE);

        g_page_phys = (uint64_t*)arena_spare_alloc(sizeof(uint64_t) * pages);
        g_page_sorted = (uint64_t*)arena_spare_alloc(sizeof(uint64_t) * pages);
        g_page_gpu = (uint8_t*)arena_spare_alloc(pages);

        if (g_page_phys && g_page_sorted && g_page_gpu)
        {
            memset(g_page_gpu, 0, pages);
            g_page_capacity = pages;
        }
    }

    if (!g_owned)
        log_warning("maps", "No memory could be kept for PC maps, big maps may not load");

    if (g_owned)
        reserve_sound(base);

    reserve_lui(base);
}
