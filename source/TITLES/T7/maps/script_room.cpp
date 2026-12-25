#include "TITLES/T7/includes.hpp"

static constexpr uintptr_t VAR_INSTANCE_STRIDE = 0x100;
static constexpr uintptr_t VAR_POOL = 0x80;
static constexpr size_t VAR_SIZE = 64;
static constexpr uintptr_t VAR_TYPE = 8;
static constexpr uintptr_t VAR_NEXT_FREE = 24;
static constexpr uint32_t VAR_FREE_TYPE = 0x1B;
static constexpr uint32_t VAR_STOCK[] = { 130000, 65000 };
static constexpr uint32_t VAR_GROWTH = 64;
static constexpr size_t VAR_PAGE = 0x10000;
static constexpr size_t VAR_STEP_MAX = 0x100000;
static constexpr size_t VAR_STEP_MIN = 0x10000;
static constexpr uint64_t RETRY_US = 2000000;
static constexpr int PROTECTION_MASK = 0x37;

static constexpr uint32_t MENU_FIELD_SET = 7;
static constexpr uint32_t MENU_FIELD_ROOM = 4;

static constexpr uint32_t FIELD_SLOTS = 4096;
static constexpr uint64_t FIELD_HASH = 0x9E3779B97F4A7C15ull;
static constexpr uint32_t FIELD_HASH_SHIFT = 40;
static constexpr uint64_t FIELD_PAIR_US = 30000000;
static constexpr uint32_t FIELD_SET_ALL_PLAYERS = 3;
static constexpr uint32_t FIELD_SET_PLAYER = 4;
static constexpr uint64_t SCRIPT_STRING_STRIDE = 28;
static constexpr uint64_t SCRIPT_STRING_TEXT = 4;
static constexpr uint32_t FIELD_LOG_MAX = 16;

using register_field_t = uint64_t (*)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double, uint64_t, uint64_t);

enum class field_side
{
    NONE,
    SERVER,
    CLIENT
};

struct var_pool_t
{
    int lock;
    bool failed;
    uint32_t count;
    uintptr_t base;
    uintptr_t range;
    size_t range_size;
    size_t committed;
    size_t lead;
    uint64_t retry_after;
};

static var_pool_t g_vars[2];

static register_field_t BG_RegisterClientField_s = nullptr;
static uint64_t* g_server_fields = nullptr;
static uint64_t g_server_fields_at = 0;
static field_side g_last_side = field_side::NONE;
static uint32_t g_fields_skipped = 0;

static bool map_again(uintptr_t range, uintptr_t from, uintptr_t to)
{
    for (uintptr_t at = from; at < to;)
    {
        SceKernelVirtualQueryInfo info;

        memset(&info, 0, sizeof(info));

        if (sceKernelVirtualQuery((const void*)at, 0, &info, sizeof(info)) != 0 || !info.isDirectMemory || (uintptr_t)info.start > at)
            return false;

        const uintptr_t end = (uintptr_t)info.end < to ? (uintptr_t)info.end : to;
        const off_t physical = info.offset + (off_t)(at - (uintptr_t)info.start);
        void* const wanted = (void*)(range + (at - from));
        void* mapped = wanted;

        if (sceKernelMapDirectMemory(&mapped, end - at, (info.protection & PROTECTION_MASK) | SCE_KERNEL_PROT_CPU_RW, SCE_KERNEL_MAP_FIXED, physical, 0) != 0 || mapped != wanted)
            return false;

        at = end;
    }

    return true;
}

static bool relocate(var_pool_t& pool, uint32_t instance)
{
    const size_t bytes = (size_t)pool.count * VAR_SIZE;
    const uintptr_t from = pool.base & ~(uintptr_t)(VAR_PAGE - 1);
    const uintptr_t to = (pool.base + bytes) & ~(uintptr_t)(VAR_PAGE - 1);
    void* range = nullptr;

    if (to <= from)
        return false;

    pool.lead = pool.base - from;
    pool.range_size = (bytes * VAR_GROWTH + pool.lead + VAR_PAGE - 1) & ~(VAR_PAGE - 1);

    if (sceKernelReserveVirtualRange(&range, pool.range_size, 0, VAR_PAGE) != 0 || !range)
        return false;

    if (!map_again((uintptr_t)range, from, to))
    {
        sceKernelMunmap(range, pool.range_size);
        log_warning("gsc", "The %s script variables cannot be made bigger on this console.", instance ? "client" : "server");
        return false;
    }

    pool.range = (uintptr_t)range;
    pool.committed = to - from;

    return true;
}

static size_t commit(uintptr_t at, size_t room)
{
    for (size_t step = room < VAR_STEP_MAX ? room : VAR_STEP_MAX; step >= VAR_STEP_MIN; step /= 2)
    {
        off_t physical = 0;
        void* mapped = (void*)at;

        if (sceKernelAllocateDirectMemory(0, sceKernelGetDirectMemorySize(), step, VAR_PAGE, SCE_KERNEL_WB_ONION, &physical) != 0)
            continue;

        if (sceKernelMapDirectMemory(&mapped, step, SCE_KERNEL_PROT_CPU_RW, SCE_KERNEL_MAP_FIXED, physical, 0) == 0 && (uintptr_t)mapped == at)
            return step;

        sceKernelReleaseDirectMemory(physical, step);
    }

    return 0;
}

static uint32_t grow_locked(var_pool_t& pool, uint32_t instance)
{
    uintptr_t* const slot = (uintptr_t*)(game_offset(t7_addr::server::scrVarGlob) + VAR_INSTANCE_STRIDE * instance + VAR_POOL);
    const char* const side = instance ? "client" : "server";

    if (!pool.count)
    {
        pool.count = VAR_STOCK[instance];
        pool.base = *slot;
    }

    if (pool.failed || !pool.base || *slot != pool.base || *(const uint32_t*)(pool.base + VAR_NEXT_FREE) != 0)
        return 0;

    if (pool.retry_after && sceKernelGetProcessTime() < pool.retry_after)
        return 0;

    const bool first = pool.range == 0;
    const uint32_t old_count = pool.count;
    const uintptr_t old_base = pool.base;

    if (first && !relocate(pool, instance))
    {
        pool.failed = true;
        return 0;
    }

    const size_t room = pool.range_size - pool.committed;
    const size_t step = commit(pool.range + pool.committed, room);

    if (!step)
    {
        pool.failed = room < VAR_STEP_MIN;
        pool.retry_after = sceKernelGetProcessTime() + RETRY_US;

        if (first)
        {
            sceKernelMunmap((void*)pool.range, pool.range_size);
            pool.range = 0;
            pool.committed = 0;
        }

        log_warning("gsc", "The %s script variables are all used (%u) and there is no memory for more.", side, old_count);
        return 0;
    }

    const uintptr_t new_base = pool.range + pool.lead;

    if (first)
    {
        const uintptr_t end = old_base + (size_t)old_count * VAR_SIZE;
        const uintptr_t shared = end & ~(uintptr_t)(VAR_PAGE - 1);

        if (end > shared)
            memcpy((void*)(pool.range + pool.committed), (const void*)shared, end - shared);
    }

    pool.committed += step;

    const uint32_t new_count = (uint32_t)((pool.committed - pool.lead) / VAR_SIZE);

    for (uint32_t i = old_count; i < new_count; ++i)
    {
        uint8_t* const entry = (uint8_t*)(new_base + (size_t)i * VAR_SIZE);

        *(uint32_t*)(entry + VAR_TYPE) = VAR_FREE_TYPE;
        *(uint32_t*)(entry + VAR_NEXT_FREE) = i + 1 < new_count ? i + 1 : 0;
    }

    pool.count = new_count;
    pool.base = new_base;

    if (first)
        *slot = new_base;

    log_info("gsc", "The %s script variables were all used (%u), there are %u now.", side, old_count, new_count);

    return old_count;
}

static uintptr_t Scr_VariablesFull_mid(hook_context_t* context)
{
    const uint32_t instance = (uint32_t)context->rbx;

    if (instance > 1)
        return 0;

    var_pool_t& pool = g_vars[instance];

    spin_lock(&pool.lock);
    const uint32_t index = grow_locked(pool, instance);
    spin_unlock(&pool.lock);

    if (!index)
        return 0;

    context->r13 = index;
    context->rax = *(const uint64_t*)context->r12;

    return game_offset(t7_addr::maps::Scr_AllocVariable_found);
}

static uintptr_t BG_ClientFieldRoom_mid(hook_context_t* context)
{
    if ((uint32_t)context->rax == MENU_FIELD_SET)
        context->rcx = (uint32_t)context->rcx * MENU_FIELD_ROOM;

    return 0;
}

static bool field_known(uint64_t key, bool insert)
{
    const uint32_t start = (uint32_t)((key * FIELD_HASH) >> FIELD_HASH_SHIFT) % FIELD_SLOTS;

    for (uint32_t probe = 0; probe < FIELD_SLOTS; ++probe)
    {
        uint64_t& slot = g_server_fields[(start + probe) % FIELD_SLOTS];

        if (slot == key)
            return true;

        if (!slot)
        {
            if (insert)
                slot = key;

            return false;
        }
    }

    return true;
}

static void note_skipped(uint32_t name, uint32_t set)
{
    if (g_fields_skipped++ >= FIELD_LOG_MAX)
        return;

    const uintptr_t strings = *(const uintptr_t*)game_offset(t7_addr::server::scrStringTable);
    const uintptr_t text = strings + SCRIPT_STRING_STRIDE * name + SCRIPT_STRING_TEXT;

    log_info("gsc", "Clientfield %s of set %u is left out, only the map's client scripts use it.", strings && readable(text, 1) ? (const char*)text : "", set);
}

static uint64_t BG_RegisterClientField_d(uint64_t a1, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7, uint64_t s0, uint64_t s1)
{
    const uintptr_t from = (uintptr_t)__builtin_return_address(0);
    const uint32_t set = (uint32_t)a1 == FIELD_SET_ALL_PLAYERS ? FIELD_SET_PLAYER : (uint32_t)a1;
    const uint64_t key = ((uint64_t)(set + 1) << 32) | (uint32_t)a2;

    if (from == game_offset(t7_addr::maps::Scr_RegisterClientField_return))
    {
        if (g_last_side == field_side::CLIENT)
        {
            memset(g_server_fields, 0, FIELD_SLOTS * sizeof(uint64_t));
            g_fields_skipped = 0;
        }

        g_last_side = field_side::SERVER;
        g_server_fields_at = sceKernelGetProcessTime();
        field_known(key, true);
    }
    else if (from == game_offset(t7_addr::maps::CScr_RegisterClientField_return))
    {
        g_last_side = field_side::CLIENT;

        if (g_server_fields_at && sceKernelGetProcessTime() - g_server_fields_at < FIELD_PAIR_US && (uint32_t)a2 && !t7_join_loading_map() && !field_known(key, false))
        {
            note_skipped((uint32_t)a2, (uint32_t)a1);
            return 1;
        }
    }

    return BG_RegisterClientField_s(a1, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7, s0, s1);
}

void t7_script_room_install()
{
    g_server_fields = (uint64_t*)codx_calloc(FIELD_SLOTS, sizeof(uint64_t));

    if (!g_server_fields || !HOOK(BG_RegisterClientField, game_offset(t7_addr::maps::BG_RegisterClientField)))
        log_warning("gsc", "Maps and mods with uneven clientfields may not start, a hook failed.");

    if (!hook_mid("BG_ClientFieldRoom", game_offset(t7_addr::maps::BG_ClientFieldRoom), BG_ClientFieldRoom_mid))
        log_warning("gsc", "Mods with a lot of menu fields may not start, a hook failed.");

    if (!hook_mid("Scr_VariablesFull", game_offset(t7_addr::maps::Scr_AllocVariable_full), Scr_VariablesFull_mid))
        log_warning("gsc", "Big scripts may run out of variables, a hook failed.");
}
