#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"

using namespace t7_stream;

static constexpr int DEFER_SLOTS = 512;
static constexpr uint32_t DEFER_QUEUE = 256;
static constexpr uint64_t DEFER_BYTES_MAX = 192ull << 20;
static constexpr int64_t DEFER_ITEM_MAX = 64ll << 20;
static constexpr size_t DEFER_STACK = 256 * 1024;
static constexpr uint32_t DEFER_IDLE_US = 2000;

struct defer_slot_t
{
    uint64_t id;
    int32_t  state;
};

struct defer_job_t
{
    const port_stream_t* stream;
    uint64_t             id;
    uint8_t*             input;
    int64_t              size;
};

static defer_slot_t g_defer_slots[DEFER_SLOTS];
static defer_job_t g_defer_jobs[DEFER_QUEUE];
static uint32_t g_defer_head = 0;
static uint32_t g_defer_tail = 0;
static uint64_t g_defer_bytes = 0;
static int g_defer_used = 0;
static volatile int g_defer_lock = 0;
static volatile int g_defer_started = 0;
static bool g_defer_running = false;
static ScePthread g_defer_thread;
static uint8_t g_defer_stack[DEFER_STACK] __attribute__((aligned(16)));

static defer_slot_t* defer_find(uint64_t id)
{
    for (int i = 0; i < DEFER_SLOTS && g_defer_used; ++i)
        if (g_defer_slots[i].state != DEFER_FREE && g_defer_slots[i].id == id)
            return &g_defer_slots[i];

    return nullptr;
}

int t7_stream::defer_state(uint64_t id)
{
    if (!g_defer_used)
        return DEFER_FREE;

    spin_lock(&g_defer_lock);
    const defer_slot_t* const slot = defer_find(id);
    const int state = slot ? slot->state : DEFER_FREE;
    spin_unlock(&g_defer_lock);

    return state;
}

void t7_stream::defer_forget(uint64_t id)
{
    if (!g_defer_used)
        return;

    spin_lock(&g_defer_lock);

    defer_slot_t* const slot = defer_find(id);

    if (slot && slot->state == DEFER_DONE)
    {
        slot->state = DEFER_FREE;
        --g_defer_used;
    }

    spin_unlock(&g_defer_lock);
}

static void defer_finish(uint64_t id)
{
    spin_lock(&g_defer_lock);

    defer_slot_t* const slot = defer_find(id);

    if (slot)
        slot->state = DEFER_DONE;

    spin_unlock(&g_defer_lock);
}

static void defer_convert(const defer_job_t& job)
{
    const int64_t pc_size = job.stream->pc_size;
    const bool borrowed = t7_zoneload_stream_begin();
    uint64_t pos = 0;
    uint8_t* const kept = t7_itemcache_begin((size_t)job.size, &pos);
    char error[XPAK_ERROR_SIZE];

    error[0] = 0;

    if (kept)
    {
        memcpy(kept, job.input, (size_t)pc_size);
        memset(kept + pc_size, 0, (size_t)(job.size - pc_size));

        if (!port_stream_convert(job.stream, job.input, (size_t)pc_size, kept, (size_t)job.size, error, sizeof(error)) && !error[0])
            snprintf(error, sizeof(error), "conversion failed");

        t7_itemcache_end(job.id, pos, kept, (size_t)job.size, !error[0]);
    }

    if (borrowed)
        t7_zoneload_stream_end();
}

static void* defer_main(void*)
{
    for (;;)
    {
        defer_job_t job;
        bool have = false;

        spin_lock(&g_defer_lock);

        if (g_defer_tail != g_defer_head)
        {
            job = g_defer_jobs[g_defer_tail % DEFER_QUEUE];
            ++g_defer_tail;
            have = true;
        }

        spin_unlock(&g_defer_lock);

        if (!have)
        {
            sceKernelUsleep(DEFER_IDLE_US);
            continue;
        }

        if (!g_level_loading)
            defer_convert(job);

        codx_free(job.input);

        spin_lock(&g_defer_lock);
        g_defer_bytes -= (uint64_t)job.stream->pc_size;
        spin_unlock(&g_defer_lock);

        defer_finish(job.id);
    }

    return nullptr;
}

static bool defer_ready()
{
    if (__sync_bool_compare_and_swap(&g_defer_started, 0, 1))
        g_defer_running = thread_start_background(&g_defer_thread, defer_main, "codx_streamconv", g_defer_stack, sizeof(g_defer_stack));

    return g_defer_running;
}

bool t7_stream::defer_start(const port_stream_t* stream, uint64_t id, const uint8_t* dest, int64_t size)
{
    const int64_t pc_size = stream->pc_size;

    if (size > DEFER_ITEM_MAX || !defer_ready())
        return false;

    spin_lock(&g_defer_lock);
    const bool room = g_defer_head - g_defer_tail < DEFER_QUEUE && g_defer_used < DEFER_SLOTS && g_defer_bytes + (uint64_t)pc_size <= DEFER_BYTES_MAX;
    spin_unlock(&g_defer_lock);

    if (!room)
        return false;

    uint8_t* const input = (uint8_t*)codx_malloc((size_t)pc_size);

    if (!input)
        return false;

    if (!run_copy(dest, (size_t)size, input, (size_t)pc_size))
        copy_from_gpu(input, dest, (size_t)pc_size);

    spin_lock(&g_defer_lock);

    int free_slot = -1;

    for (int i = 0; i < DEFER_SLOTS && free_slot < 0; ++i)
        if (g_defer_slots[i].state == DEFER_FREE)
            free_slot = i;

    const bool queued = free_slot >= 0 && !defer_find(id) && g_defer_head - g_defer_tail < DEFER_QUEUE && g_defer_bytes + (uint64_t)pc_size <= DEFER_BYTES_MAX;

    if (queued)
    {
        g_defer_slots[free_slot].id = id;
        g_defer_slots[free_slot].state = DEFER_PENDING;
        ++g_defer_used;
        g_defer_bytes += (uint64_t)pc_size;
        g_defer_jobs[g_defer_head % DEFER_QUEUE] = { stream, id, input, size };
        ++g_defer_head;
    }

    spin_unlock(&g_defer_lock);

    if (!queued)
    {
        codx_free(input);
        return false;
    }

    return true;
}
