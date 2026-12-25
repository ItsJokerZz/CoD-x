#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonepage.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/zone_internal.hpp"

using namespace t7_zones;

static constexpr size_t PMEM_STACK_SIZE = 3944;
static constexpr size_t PMEM_TOPS = 16;
static constexpr size_t PMEM_LAST_TOP = 48;
static constexpr size_t PMEM_MARK_COUNT = 56;
static constexpr size_t PMEM_MARKS = 64;
static constexpr size_t PMEM_MARK_SIZE = 48;
static constexpr size_t PMEM_POOL_DESCS = 3904;
static constexpr size_t PMEM_DESC_CAPACITY = 24;
static constexpr uint32_t PMEM_MARKS_MAX = 80;
static constexpr int PMEM_POOL_MAIN = 0;
static constexpr size_t PMEM_PAGE = 64 * 1024;
static constexpr size_t PMEM_ALIGN = 64 * 1024;
static constexpr size_t PMEM_SPARE = 64ull * 1024 * 1024;
static constexpr size_t SECOND_MINIMUM = 16ull * 1024 * 1024;
static constexpr int PMEM_CANDIDATES[] = { 9, 8 };
static const char PMEM_MARK_NAME[] = "CoDxMapConvert";

using pmem_free_t = void (*)(const char* name);

static bool g_borrowed = false;
static uintptr_t g_second = 0;
static size_t g_second_size = 0;
static volatile int g_block_lock = 0;
static volatile int g_trial_lock = 0;

static uintptr_t pmem_stack(int stack)
{
    return (uintptr_t)get_base_address() + t7_addr::memory::pmemStacks + (size_t)stack * PMEM_STACK_SIZE;
}

static size_t pmem_free_bytes(int stack)
{
    const uintptr_t at = pmem_stack(stack);
    const uintptr_t desc = *(const uintptr_t*)(at + PMEM_POOL_DESCS + PMEM_POOL_MAIN * sizeof(uintptr_t));

    if (!desc)
        return 0;

    const uint64_t capacity = *(const uint64_t*)(desc + PMEM_DESC_CAPACITY);
    const uint64_t top = (*(const uint64_t*)(at + PMEM_TOPS + PMEM_POOL_MAIN * sizeof(uint64_t)) + PMEM_ALIGN - 1) & ~(uint64_t)(PMEM_ALIGN - 1);

    return capacity > top ? (size_t)(capacity - top) : 0;
}

void t7_zones::block_lock()
{
    while (__sync_lock_test_and_set(&g_block_lock, 1))
        sceKernelUsleep(50);
}

void t7_zones::block_unlock()
{
    __sync_lock_release(&g_block_lock);
}

void t7_zones::trial_lock()
{
    while (__sync_lock_test_and_set(&g_trial_lock, 1))
        sceKernelUsleep(50);
}

void t7_zones::trial_unlock()
{
    __sync_lock_release(&g_trial_lock);
}

void t7_zones::return_block()
{
    block_lock();

    if (g_borrowed)
    {
        g_borrowed = false;
        g_block = 0;
        g_block_size = 0;
        g_second = 0;
        g_second_size = 0;
        ((pmem_free_t)((uintptr_t)get_base_address() + t7_addr::memory::PMem_Free))(PMEM_MARK_NAME);
    }

    block_unlock();
}

static constexpr uint8_t WRAPPED_SST_KIND = 2;
static constexpr size_t LEND_KEEP_SLACK = 32ull * 1024 * 1024;
static constexpr size_t LEND_KEEP_SHARE = 4;
static constexpr uint64_t LEND_IDLE_US = 5000000;
static constexpr uint32_t LEND_PAGE_END = 0x7FFFF;
static constexpr int LEND_LISTS = 2;
static constexpr int LEND_TAKE_ATTEMPTS = 20;
static constexpr uint32_t LEND_TAKE_WAIT_US = 50000;
static constexpr uint32_t LEND_PAGE_ENTRIES = 0x40000;
static constexpr uint64_t LEND_ENTRY_KEEP = 0xFFF0000000000000ull;
static constexpr uint32_t LEND_NEXT_SHIFT = 33;
static constexpr uint64_t LEND_IN_POOL = 1;
static constexpr int32_t LEND_PROT = SCE_KERNEL_PROT_CPU_RW;
static constexpr uint32_t LEND_SETTLE_US = 200000;
static constexpr int LEND_SETTLE_ROUNDS = 5;

using lend_take_t = uint64_t (*)(uint64_t pages);
using lend_flush_t = void (*)(uint64_t* fence);

static bool g_lent = false;
static bool g_lend_ready = false;
volatile bool t7_zones::g_lend_soon = false;
volatile bool t7_zones::g_level_new = false;
static char g_level_map[ZONE_NAME_SIZE] = "";
static char g_lend_zone[ZONE_NAME_SIZE] = "";
static uint32_t g_lent_pages = 0;
static uint32_t g_lent_first = 0;
static size_t g_lent_keep = 0;
static size_t g_held_size = 0;
static uint64_t g_idle_since = 0;
uint64_t* t7_zones::g_page_phys = nullptr;
uint8_t* t7_zones::g_page_gpu = nullptr;
uint64_t* t7_zones::g_page_sorted = nullptr;
uint32_t t7_zones::g_page_capacity = 0;

size_t t7_zones::usable_block_size()
{
    return g_lent ? g_lent_keep : (g_held_size ? g_held_size : g_block_size);
}

static size_t lend_keep_size(bool menu)
{
    int64_t need = 0;

    if (!menu)
    {
        for (const zoneload_streams_t& set : g_streams)
        {
            const port_stream_t* const items = set.items;
            const uint32_t count = set.count;

            if (!items)
                continue;

            for (uint32_t i = 0; i < count; ++i)
            {
                if (items[i].kind == PORT_STREAM_WRAPPED && items[i].wrapped_kind == WRAPPED_SST_KIND)
                    continue;

                const int64_t size = items[i].pc_size + items[i].ps4_size;

                if (size > need)
                    need = size;
            }
        }
    }

    size_t keep = need > 0 ? (size_t)need + (size_t)need / LEND_KEEP_SHARE + LEND_KEEP_SLACK : 0;

    if (keep < LEND_KEEP_MIN)
        keep = LEND_KEEP_MIN;

    return (keep + LEND_PAGE - 1) & ~(LEND_PAGE - 1);
}

static void lend_lock(volatile int32_t* lock)
{
    while (!__sync_bool_compare_and_swap(lock, 0, 1))
        sceKernelUsleep(20);
}

static void lend_unlock(volatile int32_t* lock)
{
    __sync_synchronize();
    *lock = 0;
}

static bool lend_pages(bool menu)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (!g_owned || g_lent || g_block_size <= LEND_KEEP_MIN)
        return false;

    const uintptr_t floor = g_block + LEND_KEEP_MIN;

    if (!g_lend_ready)
    {
        const uint32_t all = (uint32_t)((g_block_size - LEND_KEEP_MIN) / LEND_PAGE);

        if (all > g_page_capacity)
            return false;

        for (uint32_t i = 0; i < all; ++i)
        {
            off_t physical = 0;

            if (!arena_physical((const void*)(floor + (size_t)i * LEND_PAGE), LEND_PAGE, &physical) || (physical & (off_t)(LEND_PAGE - 1)) ||
                (uint64_t)physical / LEND_PAGE >= LEND_PAGE_ENTRIES)
                return false;

            g_page_phys[i] = (uint64_t)physical;
        }

        arena_page_physical((const void*)floor, (size_t)all * LEND_PAGE, g_page_phys, LEND_PAGE);
        g_lend_ready = true;
    }

    const size_t usable = usable_block_size();
    const size_t keep = lend_keep_size(menu);

    if (usable <= keep)
        return false;

    const size_t lend_size = (usable - keep) & ~(LEND_PAGE - 1);
    const uint32_t pages = (uint32_t)(lend_size / LEND_PAGE);
    const uint32_t first = (uint32_t)((keep - LEND_KEEP_MIN) / LEND_PAGE);
    const uintptr_t start = g_block + keep;

    if (!pages || (size_t)first + pages > g_page_capacity)
        return false;

    if (sceKernelMunmap((void*)start, lend_size) < 0)
        return false;

    void* reserved = (void*)start;
    sceKernelReserveVirtualRange(&reserved, lend_size, SCE_KERNEL_MAP_FIXED, LEND_PAGE);

    uint64_t* const table = (uint64_t*)(base + t7_addr::memory::pmemPageTable);
    volatile uint32_t* const head = (volatile uint32_t*)(base + t7_addr::memory::pmemPageListHead);
    volatile int32_t* const free_count = (volatile int32_t*)(base + t7_addr::memory::pmemPageListFree);
    volatile uint64_t* const budget = (volatile uint64_t*)(base + t7_addr::memory::pmemPageBudget);

    lend_lock((volatile int32_t*)(base + t7_addr::memory::pmemPageLock));

    for (uint32_t i = 0; i < pages; ++i)
    {
        const uint64_t index = g_page_phys[first + i] / LEND_PAGE;

        table[index] = (table[index] & LEND_ENTRY_KEEP) | ((uint64_t)*head << LEND_NEXT_SHIFT) | LEND_IN_POOL;
        *head = (uint32_t)index;
        *free_count = *free_count + 1;
    }

    lend_unlock((volatile int32_t*)(base + t7_addr::memory::pmemPageLock));
    lend_lock((volatile int32_t*)(base + t7_addr::memory::pmemBudgetLock));
    budget[0] += pages;
    budget[1] += pages;
    lend_unlock((volatile int32_t*)(base + t7_addr::memory::pmemBudgetLock));

    g_lent = true;
    g_lent_pages = pages;
    g_lent_first = first;
    g_lent_keep = keep;

    t7_stream_names_prepare();

    return true;
}

static uint32_t first_duplicate_page(uint32_t mapped)
{
    const uint32_t valid = g_lent_first + mapped;

    memcpy(g_page_sorted, g_page_phys, sizeof(uint64_t) * valid);
    qsort(g_page_sorted, valid, sizeof(uint64_t), compare_u64);

    uint64_t repeated = ~0ull;

    for (uint32_t i = 1; i < valid && repeated == ~0ull; ++i)
        if (g_page_sorted[i] == g_page_sorted[i - 1])
            repeated = g_page_sorted[i];

    if (repeated == ~0ull)
        return mapped;

    for (uint32_t i = 0; i < mapped; ++i)
        if (g_page_phys[g_lent_first + i] == repeated)
            return i;

    return mapped;
}

static constexpr size_t SETTLE_STEP = 4096;
static constexpr size_t SETTLE_LINE = 64;

static void settle_mark(uint8_t* page)
{
    for (size_t at = 0; at < LEND_PAGE; at += SETTLE_STEP)
    {
        memset(page + at, 0, SETTLE_LINE);
        __builtin_ia32_clflush(page + at);
    }
}

static bool settle_marks_kept(const uint8_t* page)
{
    bool kept = true;

    for (size_t at = 0; at < LEND_PAGE; at += SETTLE_STEP)
    {
        const uint64_t* const words = (const uint64_t*)(page + at);

        for (size_t i = 0; i < SETTLE_LINE / sizeof(uint64_t); ++i)
            kept = kept && !words[i];

        __builtin_ia32_clflush(page + at);
    }

    return kept;
}

static uint32_t settle_gpu_pages(uintptr_t start, uint32_t mapped)
{
    uint32_t gpu = 0;

    for (uint32_t i = 0; i < mapped; ++i)
        if (g_page_gpu[g_lent_first + i])
        {
            settle_mark((uint8_t*)(start + (size_t)i * LEND_PAGE));
            ++gpu;
        }

    if (!gpu)
        return mapped;

    __sync_synchronize();

    uint32_t first_bad = mapped;

    for (int round = 0; round < LEND_SETTLE_ROUNDS; ++round)
    {
        sceKernelUsleep(LEND_SETTLE_US);

        first_bad = mapped;

        for (uint32_t i = 0; i < mapped; ++i)
        {
            uint8_t* const page = (uint8_t*)(start + (size_t)i * LEND_PAGE);

            if (!g_page_gpu[g_lent_first + i] || settle_marks_kept(page))
                continue;

            if (first_bad == mapped)
                first_bad = i;

            settle_mark(page);
        }

        if (first_bad == mapped)
            return mapped;
    }

    return first_bad;
}

void t7_zones::take_back_pages()
{
    if (!g_lent)
        return;

    const uintptr_t base = (uintptr_t)get_base_address();
    const uint32_t wanted = g_lent_pages;
    uint64_t* const table = (uint64_t*)(base + t7_addr::memory::pmemPageTable);
    volatile uint32_t* const head = (volatile uint32_t*)(base + t7_addr::memory::pmemPageListHead);
    volatile int32_t* const free_count = (volatile int32_t*)(base + t7_addr::memory::pmemPageListFree);
    uint32_t taken = 0;

    for (int attempt = 0; attempt < LEND_TAKE_ATTEMPTS && taken < wanted; ++attempt)
    {
        if (attempt)
            sceKernelUsleep(LEND_TAKE_WAIT_US);

        const uint64_t got = ((lend_take_t)(base + t7_addr::memory::PMem_TakePages))(wanted - taken);
        uint32_t popped = 0;

        lend_lock((volatile int32_t*)(base + t7_addr::memory::pmemPageLock));

    uint64_t* const fence = (uint64_t*)(base + t7_addr::memory::pmemMapFence);

    if (*fence)
        ((lend_flush_t)(base + t7_addr::memory::PMem_WaitFence))(fence);

    uint64_t* const batch_count = (uint64_t*)(base + t7_addr::memory::pmemMapBatchCount);

    if (*batch_count)
    {
        int done = 0;

        sceKernelBatchMap((SceKernelBatchMapEntry*)(base + t7_addr::memory::pmemMapBatch), (int)*batch_count, &done);
        *batch_count = 0;
    }

        for (int list = 0; list < LEND_LISTS; ++list)
        {
            volatile uint32_t* const list_head = head + list;
            volatile int32_t* const list_free = free_count + list;

            while (popped < got && *list_head != LEND_PAGE_END)
            {
                const uint32_t index = *list_head;
                const off_t physical = (off_t)index * (off_t)LEND_PAGE;

                *list_head = (uint32_t)((table[index] >> LEND_NEXT_SHIFT) & LEND_PAGE_END);
                table[index] = (table[index] & LEND_ENTRY_KEEP) | ((uint64_t)LEND_PAGE_END << LEND_NEXT_SHIFT);
                *list_free = *list_free - 1;
                ++popped;

                if (list)
                {
                    off_t again = 0;

                    sceKernelReleaseDirectMemory(physical, LEND_PAGE);

                    if (sceKernelAllocateDirectMemory(physical, physical + (off_t)LEND_PAGE, LEND_PAGE, LEND_PAGE, SCE_KERNEL_WB_ONION, &again) < 0 ||
                        again != physical)
                        continue;
                }

                g_page_gpu[g_lent_first + taken] = list ? 1 : 0;
                g_page_phys[g_lent_first + taken++] = (uint64_t)physical;
            }
        }

        lend_unlock((volatile int32_t*)(base + t7_addr::memory::pmemPageLock));

        if (popped < got)
        {
            volatile uint64_t* const budget = (volatile uint64_t*)(base + t7_addr::memory::pmemPageBudget);

            lend_lock((volatile int32_t*)(base + t7_addr::memory::pmemBudgetLock));
            budget[0] += got - popped;
            budget[1] += got - popped;
            lend_unlock((volatile int32_t*)(base + t7_addr::memory::pmemBudgetLock));
        }
    }

    uint32_t mapped = 0;
    const uintptr_t start = g_block + g_lent_keep;

    for (; mapped < taken; ++mapped)
    {
        void* at = (void*)(start + (size_t)mapped * LEND_PAGE);

        if (sceKernelMapDirectMemory(&at, LEND_PAGE, LEND_PROT, SCE_KERNEL_MAP_FIXED, (off_t)g_page_phys[g_lent_first + mapped], LEND_PAGE) < 0)
            break;
    }

    const uint32_t duplicate = first_duplicate_page(mapped);
    const uint32_t usable = settle_gpu_pages(start, duplicate < mapped ? duplicate : mapped);

    g_lent = false;
    g_lent_pages = usable;
    g_held_size = g_lent_keep + (size_t)usable * LEND_PAGE;

    if (usable < wanted)
        log_strict("maps", "Only %zu MB of the converter's memory is free", g_held_size >> 20);
}

void t7_zoneload_level_start(const char* map)
{
    str_copy(g_level_map, sizeof(g_level_map), map ? map : "");
    str_copy(g_lend_zone, sizeof(g_lend_zone), g_level_map);
    __sync_synchronize();
    g_level_new = true;
    t7_streamhook_hold_segments(true);
    t7_itemcache_level(g_level_map);
    t7_streamhook_hold_segments(false);
    t7_filecache_level(g_level_map);
}

void t7_zoneload_level_last(const char* zone)
{
    str_copy(g_lend_zone, sizeof(g_lend_zone), zone);
}

static bool lent_keep_too_small()
{
    return g_lent && g_lent_keep < lend_keep_size(false);
}

void t7_zones::lend_after_load(const char* zone)
{
    if (!g_owned || (g_lent && !lent_keep_too_small()) || !g_lend_zone[0] || strcasecmp(zone, g_lend_zone))
        return;

    if (__sync_lock_test_and_set(&g_trial_lock, 1))
    {
        g_lend_soon = true;
        return;
    }

    if (__sync_lock_test_and_set(&g_block_lock, 1))
    {
        trial_unlock();
        g_lend_soon = true;
        return;
    }

    if (lent_keep_too_small())
        take_back_pages();

    lend_pages(false);
    block_unlock();
    trial_unlock();
}

void t7_zoneload_frame()
{
    const uint64_t now = sceKernelGetProcessTime();

    const int32_t* const connection = t7_join_ui_field(0, JOIN_UI_CONN_STATE);
    const bool menu = !connection || *connection == JOIN_STATE_DISCONNECTED;
    const bool settled = menu || *connection == JOIN_STATE_ACTIVE;
    const bool soon = g_lend_soon;

    if (!g_owned || g_lent || g_session.state != SESSION_IDLE || (!settled && !soon))
    {
        g_idle_since = now;
        return;
    }

    if ((!soon && now - g_idle_since < LEND_IDLE_US) || __sync_lock_test_and_set(&g_trial_lock, 1))
        return;

    if (__sync_lock_test_and_set(&g_block_lock, 1))
    {
        trial_unlock();
        return;
    }

    g_lend_soon = false;

    if (!lend_pages(menu))
        g_idle_since = now;

    block_unlock();
    trial_unlock();
}

static bool open_block()
{
    if (!g_block || !arena_open_at((void*)g_block, usable_block_size()))
        return false;

    if (g_second)
        arena_add_region((void*)g_second, g_second_size);

    return true;
}

static uintptr_t borrow_stack(int stack, size_t size)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uintptr_t at = pmem_stack(stack);
    const uint32_t count = *(const uint32_t*)(at + PMEM_MARK_COUNT);

    if (count >= PMEM_MARKS_MAX)
        return 0;

    const uintptr_t mark = at + PMEM_MARKS + (size_t)count * PMEM_MARK_SIZE;
    *(const char**)at = PMEM_MARK_NAME;
    *(const char**)mark = PMEM_MARK_NAME;
    memcpy((void*)(mark + sizeof(uintptr_t)), (const void*)(at + PMEM_TOPS), PMEM_LAST_TOP + sizeof(uint64_t) - PMEM_TOPS);
    *(uint32_t*)(at + PMEM_MARK_COUNT) = count + 1;

    const uintptr_t memory = ((pmem_alloc_t)(base + t7_addr::memory::PMem_Alloc))(size, PMEM_ALIGN, PMEM_POOL_MAIN, stack);
    *(const char**)at = nullptr;
    g_borrowed = true;

    return memory;
}

bool t7_zones::borrow_memory()
{
    if (g_owned)
    {
        take_back_pages();
        return open_block();
    }

    return_block();

    const uintptr_t base = (uintptr_t)get_base_address();
    const uint64_t pages = *(const uint64_t*)(base + t7_addr::memory::pmemFreePages);
    size_t physical = (size_t)pages * PMEM_PAGE;
    size_t rooms[sizeof(PMEM_CANDIDATES) / sizeof(PMEM_CANDIDATES[0])];
    int order[sizeof(PMEM_CANDIDATES) / sizeof(PMEM_CANDIDATES[0])];
    const int candidates = (int)(sizeof(PMEM_CANDIDATES) / sizeof(PMEM_CANDIDATES[0]));

    for (int i = 0; i < candidates; ++i)
    {
        rooms[i] = pmem_free_bytes(PMEM_CANDIDATES[i]);
        order[i] = i;
    }

    for (int i = 1; i < candidates; ++i)
        for (int k = i; k > 0 && rooms[order[k]] > rooms[order[k - 1]]; --k)
        {
            const int swap = order[k];
            order[k] = order[k - 1];
            order[k - 1] = swap;
        }

    size_t wanted = ARENA_WANTED;
    int taken = 0;
    size_t sizes[2] = {};
    uintptr_t blocks[2] = {};

    for (int n = 0; n < candidates && taken < 2 && wanted; ++n)
    {
        const int stack = PMEM_CANDIDATES[order[n]];
        size_t size = rooms[order[n]] < wanted ? rooms[order[n]] : wanted;

        if (physical <= PMEM_SPARE)
            break;

        if (size > physical - PMEM_SPARE)
            size = physical - PMEM_SPARE;

        size &= ~(PMEM_ALIGN - 1);

        if (size < (taken ? SECOND_MINIMUM : ARENA_MINIMUM))
            continue;

        const uintptr_t memory = borrow_stack(stack, size);

        if (!memory)
            continue;

        blocks[taken] = memory;
        sizes[taken] = size;
        ++taken;
        wanted -= size;
        physical -= size;
    }

    if (!taken)
    {
        if (g_borrowed)
            return_block();

        return false;
    }

    g_block = blocks[0];
    g_block_size = sizes[0];
    g_second = blocks[1];
    g_second_size = sizes[1];

    if (!open_block())
    {
        return_block();
        return false;
    }

    return true;
}

void t7_zones::release_memory()
{
    t7_zonepage_close();
    arena_close();
}

bool t7_zoneload_stream_begin()
{
    block_lock();

    if (!g_block || g_session.state != SESSION_IDLE || !open_block())
    {
        block_unlock();
        return false;
    }

    return true;
}

uintptr_t t7_zoneload_cache(size_t* size)
{
    *size = g_cache_size;
    return g_cache_block;
}

void t7_zoneload_stream_end()
{
    arena_close();
    block_unlock();
}

uint64_t t7_zoneload_needed(uint64_t zone_size)
{
    const uint64_t whole = whole_needed(zone_size);
    const uint64_t paged = paged_needed(zone_size);

    return paged < whole ? paged : whole;
}

uint64_t t7_zoneload_capacity()
{
    return g_owned ? (uint64_t)g_block_size : 0;
}

bool t7_zoneload_borrow_block()
{
    trial_lock();
    block_lock();

    if (g_owned && g_session.state == SESSION_IDLE && arena_open_at((void*)g_block, usable_block_size()))
        return true;

    block_unlock();
    trial_unlock();
    return false;
}

bool t7_zoneload_try_borrow_block()
{
    if (__sync_lock_test_and_set(&g_trial_lock, 1))
        return false;

    if (__sync_lock_test_and_set(&g_block_lock, 1))
    {
        trial_unlock();
        return false;
    }

    if (g_owned && g_session.state == SESSION_IDLE && arena_open_at((void*)g_block, usable_block_size()))
        return true;

    block_unlock();
    trial_unlock();
    return false;
}

void t7_zoneload_release_borrowed()
{
    if (!g_borrowed || __sync_lock_test_and_set(&g_trial_lock, 1))
        return;

    if (g_borrowed && g_session.state == SESSION_IDLE)
        return_block();

    trial_unlock();
}

void t7_zoneload_return_block()
{
    arena_close();
    block_unlock();
    trial_unlock();
}
