#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/parallel.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"

using namespace t7_stream;

static constexpr uintptr_t IMAGE_WIDTH = 238;
static constexpr uintptr_t IMAGE_HEIGHT = 240;
static constexpr size_t PC_IMAGE_WIDTH = 192;
static constexpr size_t PC_IMAGE_HEIGHT = 194;

void* t7_stream::Zip_Inflate_s = nullptr;
uintptr_t t7_stream::g_inflate_return = 0;

static constexpr int RUN_SLOTS = 256;
static constexpr size_t RUN_BYTES_MAX = 40ull << 20;
static constexpr size_t RUN_ITEM_MAX = 24ull << 20;
static constexpr size_t RUN_GROW = 1ull << 20;
static constexpr size_t RUN_SEGMENT = 8ull << 20;
static constexpr int RUN_SEGMENTS_MAX = 32;
static constexpr uint64_t RUN_SEGMENT_AGE_US = 10000000;
static constexpr size_t RUN_CHECK_STEP = 64 * 1024;
static constexpr size_t RUN_CHECK_BYTES = 64;

bool t7_stream::stream_fits(const port_stream_t* stream, void* context)
{
    const fit_t* const fit = (const fit_t*)context;

    if (stream->ps4_size != fit->size)
        return false;

    if (fit->kind != KIND_IMAGE || stream->kind != PORT_STREAM_IMAGE || !readable(fit->item + IMAGE_HEIGHT, sizeof(uint16_t)))
        return true;

    return zb_read16(stream->data + PC_IMAGE_WIDTH) == *(const uint16_t*)(fit->item + IMAGE_WIDTH) &&
           zb_read16(stream->data + PC_IMAGE_HEIGHT) == *(const uint16_t*)(fit->item + IMAGE_HEIGHT);
}

struct run_t
{
    uint8_t* dest;
    uint8_t* data;
    size_t   length;
    size_t   capacity;
    uint64_t serial;
    bool     segment;
    uint64_t pos;
    uint64_t when;
};

static run_t g_runs[RUN_SLOTS] = {};
static volatile int g_run_lock = 0;
static size_t g_run_bytes = 0;
static uint64_t g_run_serial = 0;
static int g_run_segments = 0;
static bool g_run_segments_held = false;

static void run_lock()
{
    while (__sync_lock_test_and_set(&g_run_lock, 1))
        sceKernelUsleep(10);
}

static void run_unlock()
{
    __sync_lock_release(&g_run_lock);
}

static void run_drop(run_t& r)
{
    if (r.segment)
    {
        t7_itemcache_end(0, r.pos, r.data, r.capacity, false);
        --g_run_segments;
    }
    else
    {
        codx_free(r.data);
        g_run_bytes -= r.capacity;
    }

    r = {};
}

static int run_oldest(int skip, bool segment)
{
    int oldest = -1;

    for (int i = 0; i < RUN_SLOTS; ++i)
        if (i != skip && g_runs[i].data && g_runs[i].segment == segment && (oldest < 0 || g_runs[i].serial < g_runs[oldest].serial))
            oldest = i;

    return oldest;
}

static int run_free_slot(int skip)
{
    const uint64_t now = sceKernelGetProcessTime();
    int free_slot = -1;

    for (int i = 0; i < RUN_SLOTS; ++i)
    {
        if (i != skip && g_runs[i].data && g_runs[i].segment && now - g_runs[i].when > RUN_SEGMENT_AGE_US)
            run_drop(g_runs[i]);

        if (!g_runs[i].data && free_slot < 0)
            free_slot = i;
    }

    if (free_slot >= 0)
        return free_slot;

    free_slot = run_oldest(skip, false);

    if (free_slot < 0)
        free_slot = run_oldest(skip, true);

    run_drop(g_runs[free_slot]);

    return free_slot;
}

static void run_trim(const uint8_t* dest, size_t length)
{
    for (run_t& r : g_runs)
    {
        if (!r.data || r.dest >= dest + length || r.dest + r.length <= dest)
            continue;

        if (r.dest < dest)
            r.length = (size_t)(dest - r.dest);
        else
            run_drop(r);
    }
}

static int run_segment(int from, uint8_t* dest)
{
    if (g_run_segments_held)
        return -1;

    if (g_run_segments >= RUN_SEGMENTS_MAX)
    {
        const int oldest = run_oldest(from, true);

        if (oldest < 0)
            return -1;

        run_drop(g_runs[oldest]);
    }

    const int at = run_free_slot(from);
    uint64_t pos = 0;
    uint8_t* const data = t7_itemcache_begin(RUN_SEGMENT, &pos);

    if (!data)
        return -1;

    g_runs[at] = {};
    g_runs[at].dest = dest;
    g_runs[at].data = data;
    g_runs[at].capacity = RUN_SEGMENT;
    g_runs[at].segment = true;
    g_runs[at].pos = pos;
    ++g_run_segments;

    return at;
}

void t7_streamhook_hold_segments(bool hold)
{
    run_lock();
    g_run_segments_held = hold;

    if (hold)
        for (run_t& r : g_runs)
            if (r.data && r.segment)
                run_drop(r);

    run_unlock();
}

static bool run_matches(const run_t& r, const uint8_t* from, const uint8_t* to)
{
    uint8_t real[RUN_CHECK_BYTES] __attribute__((aligned(RUN_CHECK_BYTES)));

    for (const uint8_t* at = from; at < to; at += RUN_CHECK_STEP)
    {
        const size_t size = (size_t)(to - at) < RUN_CHECK_BYTES ? (size_t)(to - at) : RUN_CHECK_BYTES;

        copy_from_gpu(real, at, size);

        if (memcmp(real, r.data + (at - r.dest), size))
            return false;
    }

    return true;
}

static void run_append(uint8_t* dest, const uint8_t* src, size_t length)
{
    run_lock();
    run_trim(dest, length);

    int at = -1;

    for (int i = 0; i < RUN_SLOTS && at < 0; ++i)
        if (g_runs[i].data && g_runs[i].dest + g_runs[i].length == dest)
            at = i;

    if (at < 0)
    {
        at = run_free_slot(-1);
        g_runs[at] = {};
        g_runs[at].dest = dest;
    }
    else if (g_runs[at].length + length > RUN_SEGMENT && length <= RUN_SEGMENT)
    {
        const int next = run_segment(at, dest);

        if (next >= 0)
        {
            at = next;
        }
        else if (g_runs[at].segment)
        {
            run_unlock();
            return;
        }
    }

    run_t& r = g_runs[at];
    const size_t need = r.length + length;

    if (need > RUN_ITEM_MAX)
    {
        if (r.data)
            run_drop(r);
        else
            r = {};

        run_unlock();
        return;
    }

    if (need > r.capacity)
    {
        size_t grown = r.capacity ? r.capacity * 2 : RUN_GROW;

        while (grown < need)
            grown *= 2;

        if (grown > RUN_ITEM_MAX)
            grown = RUN_ITEM_MAX;

        while (g_run_bytes - r.capacity + grown > RUN_BYTES_MAX)
        {
            const int oldest = run_oldest(at, false);

            if (oldest < 0)
                break;

            run_drop(g_runs[oldest]);
        }

        uint8_t* const data = g_run_bytes - r.capacity + grown <= RUN_BYTES_MAX ? (uint8_t*)codx_heap_realloc(r.data, grown) : nullptr;

        if (!data)
        {
            if (r.data)
                run_drop(r);
            else
                r = {};

            run_unlock();
            return;
        }

        g_run_bytes += grown - r.capacity;
        r.data = data;
        r.capacity = grown;
    }

    memcpy(r.data + r.length, src, length);
    r.length = need;
    r.serial = ++g_run_serial;
    r.when = r.segment ? sceKernelGetProcessTime() : 0;
    run_unlock();
}

bool t7_stream::run_copy(const uint8_t* dest, size_t item_size, uint8_t* out, size_t need)
{
    bool found = false;

    run_lock();

    const uint8_t* at = dest;
    const uint8_t* const end = dest + need;

    while (at < end)
    {
        int piece = -1;

        for (int i = 0; i < RUN_SLOTS && piece < 0; ++i)
            if (g_runs[i].data && at >= g_runs[i].dest && at < g_runs[i].dest + g_runs[i].length)
                piece = i;

        if (piece < 0)
            break;

        run_t& r = g_runs[piece];
        const uint8_t* const piece_end = r.dest + r.length < end ? r.dest + r.length : end;

        if (!run_matches(r, at, piece_end))
        {
            run_drop(r);
            break;
        }

        parallel_copy(out + (at - dest), r.data + (at - r.dest), (size_t)(piece_end - at));
        at = piece_end;
    }

    found = at >= end;

    if (found)
        for (int i = 0; i < RUN_SLOTS; ++i)
            if (g_runs[i].data && g_runs[i].dest >= dest && g_runs[i].dest + g_runs[i].length <= dest + item_size)
                run_drop(g_runs[i]);

    run_unlock();

    return found;
}

uintptr_t t7_stream::DecodeCopy_mid(hook_context_t* context)
{
    if (g_active && context->rdx && context->rdi && context->rsi)
        run_append((uint8_t*)context->rdi, (const uint8_t*)context->rsi, (size_t)context->rdx);

    return 0;
}

static constexpr int INFLATE_BUFFERS = 8;
static constexpr size_t INFLATE_BUFFER_SIZE = 256 * 1024;

static uint8_t g_inflate_buffers[INFLATE_BUFFERS][INFLATE_BUFFER_SIZE] __attribute__((aligned(64)));
static volatile int g_inflate_busy[INFLATE_BUFFERS] = {};

static int inflate_take()
{
    for (int i = 0; i < INFLATE_BUFFERS; ++i)
        if (__sync_bool_compare_and_swap(&g_inflate_busy[i], 0, 1))
            return i;

    return -1;
}

uint64_t t7_stream::Zip_Inflate_d(HOOK_ARGS)
{
    if (!g_active || !a3 || (uintptr_t)__builtin_return_address(0) != g_inflate_return)
        return ((hook_passthrough_t)Zip_Inflate_s)(HOOK_FORWARD);

    const int slot = inflate_take();

    if (slot < 0)
        return ((hook_passthrough_t)Zip_Inflate_s)(HOOK_FORWARD);

    uint8_t* const buffer = g_inflate_buffers[slot];
    const uint32_t capacity = (uint32_t)a4 < INFLATE_BUFFER_SIZE ? (uint32_t)a4 : (uint32_t)INFLATE_BUFFER_SIZE;
    const uint64_t result = ((hook_passthrough_t)Zip_Inflate_s)(a1, a2, (uint64_t)buffer, capacity, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    if ((int32_t)result <= 0 || (uint32_t)result > capacity)
    {
        __sync_lock_release(&g_inflate_busy[slot]);
        return ((hook_passthrough_t)Zip_Inflate_s)(HOOK_FORWARD);
    }

    memcpy((void*)a3, buffer, (uint32_t)result);
    run_append((uint8_t*)a3, buffer, (uint32_t)result);
    __sync_lock_release(&g_inflate_busy[slot]);

    return result;
}
