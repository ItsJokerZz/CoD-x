#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/zone_internal.hpp"

using namespace t7_zones;

static constexpr uint32_t SOUND_STOCK = 0x120412E0;
static constexpr uint32_t SOUND_WANTED = 0x30000000;
static constexpr uint32_t LUI_STOCK = 0x3C00000;
static constexpr uint32_t LUI_WANTED = 0x8000000;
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

static uintptr_t sound_memory(size_t size, size_t align, uint32_t flags, int32_t stack)
{
    if (g_sound_block && size == SOUND_WANTED)
        return g_sound_block;

    return ((pmem_alloc_t)((uintptr_t)get_base_address() + t7_addr::memory::PMem_Alloc))(SOUND_STOCK, align, flags, stack);
}

static void reserve_sound(uintptr_t base)
{
    char info[ARENA_INFO_SIZE];
    size_t mapped = 0;
    void* const block = arena_map_block(SOUND_WANTED, SOUND_WANTED, &mapped, info, sizeof(info));

    if (!block || mapped < SOUND_WANTED)
        return;

    const uint32_t size = SOUND_WANTED;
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
    if (g_lui_block && size == LUI_WANTED)
        return g_lui_block;

    return ((pmem_alloc_t)((uintptr_t)get_base_address() + t7_addr::memory::PMem_Alloc))(LUI_STOCK, align, flags, stack);
}

static void reserve_lui(uintptr_t base)
{
    char info[ARENA_INFO_SIZE];
    size_t mapped = 0;
    void* const block = arena_map_block(LUI_WANTED, LUI_WANTED, &mapped, info, sizeof(info));

    if (!block || mapped < LUI_WANTED)
        return;

    const uint32_t size = LUI_WANTED;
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
    return g_lui_block ? LUI_WANTED : LUI_STOCK;
}

static void* PMem_Init_s = nullptr;

static uint64_t PMem_Init_d(HOOK_ARGS)
{
    int32_t* const megabytes = (int32_t*)((uintptr_t)get_base_address() + t7_addr::memory::directMemoryMegabytes);
    const size_t converter = g_block_size + (g_record_pool_ready ? RECORD_POOL_SIZE : 0) + g_cache_size + g_zones_kept;
    const int32_t taken = (int32_t)((converter + (1u << 20) - 1) >> 20) + (g_sound_block ? (int32_t)(SOUND_WANTED >> 20) : 0) + (g_lui_block ? (int32_t)(LUI_WANTED >> 20) : 0) +
        (int32_t)((crash_stack_pool_bytes() + (1u << 20) - 1) >> 20);

    if (taken > 0 && *megabytes > taken)
    {
        const int32_t before = *megabytes;
        const int32_t unclaimed = (int32_t)(g_extra_unclaimed >> 20);

        *megabytes = before - taken - (unclaimed < before - taken ? unclaimed : 0);
    }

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
    size_t extra = 0;

    if (reported)
    {
        const size_t free_now = arena_direct_free();
        const size_t usable = free_now > DIRECT_STOCK ? free_now - (size_t)DIRECT_STOCK : 0;

        extra = (usable < reported ? usable : reported) & ~(ARENA_EXTRA_ALIGN - 1);
    }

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
        block = arena_map_block(ARENA_WANTED, ARENA_MINIMUM, &mapped, info, sizeof(info));
    }

    const size_t claimed = extra + g_cache_size + g_zones_kept + g_game_share;

    g_extra_unclaimed = reported > claimed ? reported - claimed : 0;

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
