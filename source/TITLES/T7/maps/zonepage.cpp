#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/zonepage.hpp"
#include "SHARED/memory/arena.hpp"

static constexpr size_t PAGE = 64 * 1024;
static constexpr size_t RECORD_HEADER = 16;
static constexpr uint64_t SECTION_SIZE = 0x800000;
static constexpr uint32_t RECORD_MAX = 0x400000;
static constexpr size_t HEADER_COMPRESSION = 13;
static constexpr uint8_t COMPRESSION_STORED = 0;
static constexpr int CACHED_RECORDS = 64;
static constexpr uint32_t PREFETCH_BEHIND = 1;
static constexpr uint32_t PREFETCH_AHEAD = 3;
static constexpr size_t INFLATE_SCRATCH = 128 * 1024;
static constexpr int Z_FINISH = 4;
static constexpr int Z_STREAM_END = 1;
static constexpr char ZLIB_VERSION[] = "1.2.8";
static constexpr uint32_t LOCK_SPINS = 2000;
static constexpr uint32_t LOCK_SLEEP_US = 50;
static constexpr uint32_t PACKED_SLACK = 64 * 1024;
static constexpr uint32_t INDEX_WAIT_US = 100;
static constexpr size_t INDEX_STACK = 64 * 1024;
static constexpr size_t STACK_ALIGN = 16 * 1024;

struct page_z_stream_t
{
    const uint8_t* next_in;
    uint32_t       avail_in;
    uint64_t       total_in;
    uint8_t*       next_out;
    uint32_t       avail_out;
    uint64_t       total_out;
    const char*    msg;
    void*          state;
    void* (*zalloc)(void*, uint32_t, uint32_t);
    void (*zfree)(void*, void*);
    void*          opaque;
    int32_t        data_type;
    uint64_t       adler;
    uint64_t       reserved;
};

static_assert(sizeof(page_z_stream_t) == 112, "z_stream layout");

using page_inflate_init_t = int (*)(page_z_stream_t*, int, const char*, int);
using page_inflate_t = int (*)(page_z_stream_t*, int);
using page_inflate_end_t = int (*)(page_z_stream_t*);

struct page_record_t
{
    uint64_t out;
    uint64_t file;
    uint32_t packed;
    uint32_t unpacked;
};

struct page_cache_t
{
    int64_t  record;
    uint8_t* data;
};

struct inflate_scratch_t
{
    uint8_t data[INFLATE_SCRATCH] __attribute__((aligned(16)));
    size_t  used;
};

struct pager_t
{
    volatile bool    active;
    volatile int     lock;
    int              fd;
    uint8_t          compression;
    uint8_t*         window;
    size_t           window_size;
    uint64_t         zone_size;
    page_record_t*   records;
    uint32_t         record_capacity;
    volatile uint32_t indexed;
    volatile bool    index_done;
    volatile bool    index_running;
    volatile bool    stopping;
    uint64_t         file_size;
    uint32_t         chunk;
    uint32_t         packed_capacity;
    uint8_t*         index_buffer;
    uint8_t*         index_unpacked;
    uint8_t*         pool_memory;
    uint8_t*         pool;
    uint32_t         slots;
    off_t*           slot_physical;
    int32_t*         slot_owner;
    int32_t*         page_slot;
    uint32_t         pages;
    uint32_t         next_slot;
    uint8_t*         packed;
    page_cache_t     cache[CACHED_RECORDS];
    uint32_t         cache_next;
    bool             failed;
    char             error[128];
};

static pager_t g_pager = { false, 0, -1 };
static bool g_watch_installed = false;
static inflate_scratch_t g_fault_scratch;
static inflate_scratch_t g_index_scratch;
static uint8_t g_index_stack[INDEX_STACK] __attribute__((aligned(STACK_ALIGN)));
static ScePthread g_index_thread;
static bool g_index_started = false;

static void* scratch_alloc(void* opaque, uint32_t items, uint32_t size)
{
    inflate_scratch_t* const scratch = (inflate_scratch_t*)opaque;
    const size_t want = ((size_t)items * size + 15) & ~(size_t)15;

    if (scratch->used + want > sizeof(scratch->data))
        return nullptr;

    void* const at = scratch->data + scratch->used;

    scratch->used += want;
    memset(at, 0, want);

    return at;
}

static void scratch_free(void*, void*)
{
}

static void lock()
{
    uint32_t spins = 0;

    while (__sync_lock_test_and_set(&g_pager.lock, 1))
    {
        if (++spins < LOCK_SPINS)
            __builtin_ia32_pause();
        else
            sceKernelUsleep(LOCK_SLEEP_US);
    }
}

static void unlock()
{
    __sync_lock_release(&g_pager.lock);
}

static bool read_at(int fd, void* out, size_t size, uint64_t offset)
{
    uint8_t* const bytes = (uint8_t*)out;
    size_t done = 0;

    while (done < size)
    {
        const ssize_t got = sceKernelPread(fd, bytes + done, size - done, (off_t)(offset + done));

        if (got <= 0)
            return false;

        done += (size_t)got;
    }

    return true;
}

static uint32_t u32_at(const uint8_t* at)
{
    uint32_t value;

    memcpy(&value, at, sizeof(value));

    return value;
}

static bool inflate_record(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, inflate_scratch_t* scratch)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    page_z_stream_t stream;

    memset(&stream, 0, sizeof(stream));
    scratch->used = 0;
    stream.zalloc = scratch_alloc;
    stream.zfree = scratch_free;
    stream.opaque = scratch;

    if (((page_inflate_init_t)(base + t7_addr::assets::inflateInit2_))(&stream, 0, ZLIB_VERSION, (int)sizeof(stream)) != 0)
        return false;

    stream.next_in = in;
    stream.avail_in = (uint32_t)in_size;
    stream.next_out = out;
    stream.avail_out = (uint32_t)out_size;

    const int result = ((page_inflate_t)(base + t7_addr::assets::inflate))(&stream, Z_FINISH);
    const uint64_t produced = stream.total_out;

    ((page_inflate_end_t)(base + t7_addr::assets::inflateEnd))(&stream);

    return result == Z_STREAM_END && produced == out_size;
}

static void set_error(const char* text)
{
    if (!g_pager.failed)
        str_copy(g_pager.error, sizeof(g_pager.error), text);

    g_pager.failed = true;
}

static const char* unpack(uint32_t index, uint8_t* packed, uint8_t* out, inflate_scratch_t* scratch)
{
    const page_record_t& r = g_pager.records[index];

    if (!read_at(g_pager.fd, packed, r.packed, r.file))
        return "a zone record could not be read";

    if (g_pager.compression == COMPRESSION_STORED)
        memcpy(out, packed, r.unpacked);
    else if (!inflate_record(packed, r.packed, out, r.unpacked, scratch))
        return "a zone record could not be unpacked";

    return nullptr;
}

static int cache_slot_of(uint32_t index)
{
    for (int i = 0; i < CACHED_RECORDS; ++i)
        if (g_pager.cache[i].record == (int64_t)index)
            return i;

    return -1;
}

static const uint8_t* record_bytes(uint32_t index)
{
    const int cached = cache_slot_of(index);

    if (cached >= 0)
        return g_pager.cache[cached].data;

    page_cache_t& c = g_pager.cache[g_pager.cache_next++ % CACHED_RECORDS];

    c.record = -1;

    const char* const failure = unpack(index, g_pager.packed, c.data, &g_fault_scratch);

    if (failure)
    {
        set_error(failure);
        return nullptr;
    }

    c.record = index;

    return c.data;
}

static uint64_t indexed_end()
{
    const uint32_t count = g_pager.indexed;

    if (!count)
        return 0;

    const page_record_t& last = g_pager.records[count - 1];

    return last.out + last.unpacked;
}

static uint32_t record_for(uint64_t offset)
{
    uint32_t low = 0;
    uint32_t high = g_pager.indexed;

    while (high - low > 1)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (g_pager.records[middle].out <= offset)
            low = middle;
        else
            high = middle;
    }

    return low;
}

static uint64_t page_end(uint32_t page)
{
    const uint64_t end = (uint64_t)page * PAGE + PAGE;

    return end < g_pager.zone_size ? end : g_pager.zone_size;
}

static bool page_cached(uint32_t page)
{
    const uint64_t start = (uint64_t)page * PAGE;

    if (start >= g_pager.zone_size || indexed_end() < page_end(page))
        return false;

    const uint32_t last = record_for(page_end(page) - 1);

    for (uint32_t r = record_for(start); r <= last; ++r)
        if (cache_slot_of(r) < 0)
            return false;

    return true;
}

static void fill_page(uint8_t* page, uint64_t start)
{
    const uint64_t end = start + PAGE < g_pager.zone_size ? start + PAGE : g_pager.zone_size;
    uint64_t at = start;

    while (at < end)
    {
        if (!g_pager.indexed)
        {
            memset(page + (at - start), 0, (size_t)(end - at));
            return;
        }

        const uint32_t index = record_for(at);
        const page_record_t& r = g_pager.records[index];
        const uint8_t* const bytes = record_bytes(index);
        const uint64_t record_end = r.out + r.unpacked;
        const uint64_t stop = record_end < end ? record_end : end;

        if (!bytes || at < r.out || stop <= at)
        {
            memset(page + (at - start), 0, (size_t)(end - at));
            return;
        }

        memcpy(page + (at - start), bytes + (at - r.out), (size_t)(stop - at));
        at = stop;
    }

    if (end < start + PAGE)
        memset(page + (end - start), 0, (size_t)(start + PAGE - end));
}

bool t7_zonepage_owns(const void* address)
{
    const uint8_t* const at = (const uint8_t*)address;

    return g_pager.active && at >= g_pager.window && at < g_pager.window + g_pager.window_size;
}

static bool map_page(uint32_t page)
{
    const uint32_t slot = g_pager.next_slot++ % g_pager.slots;
    const int32_t previous = g_pager.slot_owner[slot];

    if (previous >= 0)
    {
        sceKernelMprotect(g_pager.window + (size_t)previous * PAGE, PAGE, 0);
        g_pager.page_slot[previous] = -1;
    }

    fill_page(g_pager.pool + (size_t)slot * PAGE, (uint64_t)page * PAGE);
    __sync_synchronize();

    void* at = g_pager.window + (size_t)page * PAGE;

    if (sceKernelMapDirectMemory(&at, PAGE, SCE_KERNEL_PROT_CPU_RW, SCE_KERNEL_MAP_FIXED, g_pager.slot_physical[slot], PAGE) < 0)
    {
        g_pager.slot_owner[slot] = -1;
        set_error("a zone page could not be mapped");
        return false;
    }

    g_pager.slot_owner[slot] = (int32_t)page;
    g_pager.page_slot[page] = (int32_t)slot;

    return true;
}

bool t7_zonepage_fault(int signal, uint64_t fault, uint64_t rip, uint64_t rsp)
{
    (void)rip;
    (void)rsp;

    if ((signal != SIGSEGV && signal != SIGBUS) || !t7_zonepage_owns((const void*)(uintptr_t)fault))
        return false;

    const uint32_t wanted = (uint32_t)(((uint8_t*)(uintptr_t)fault - g_pager.window) / PAGE);

    while (!g_pager.index_done && !g_pager.stopping && indexed_end() < page_end(wanted))
        sceKernelUsleep(INDEX_WAIT_US);

    lock();

    const uint32_t page = (uint32_t)(((uint8_t*)(uintptr_t)fault - g_pager.window) / PAGE);

    if (g_pager.page_slot[page] >= 0)
    {
        unlock();
        return true;
    }

    if (!map_page(page))
    {
        unlock();
        return false;
    }

    const uint32_t first = page > PREFETCH_BEHIND ? page - PREFETCH_BEHIND : 0;
    const uint32_t last = page + PREFETCH_AHEAD < g_pager.pages ? page + PREFETCH_AHEAD : g_pager.pages - 1;

    for (uint32_t near = first; near <= last && g_pager.slots > PREFETCH_BEHIND + PREFETCH_AHEAD + 1; ++near)
        if (near != page && g_pager.page_slot[near] < 0 && page_cached(near))
            map_page(near);

    unlock();

    return true;
}

static bool add_record(uint64_t out, uint64_t file, uint32_t packed, uint32_t unpacked)
{
    if (g_pager.indexed >= g_pager.record_capacity)
        return false;

    g_pager.records[g_pager.indexed] = { out, file, packed, unpacked };
    __sync_synchronize();
    g_pager.indexed = g_pager.indexed + 1;

    return true;
}

static void prefill(uint32_t record)
{
    lock();

    if (cache_slot_of(record) < 0)
    {
        page_cache_t& c = g_pager.cache[g_pager.cache_next++ % CACHED_RECORDS];
        uint8_t* const spare = c.data;

        c.data = g_pager.index_unpacked;
        c.record = record;
        g_pager.index_unpacked = spare;
    }

    const page_record_t& r = g_pager.records[record];
    const uint32_t first = (uint32_t)(r.out / PAGE);
    const uint32_t last = (uint32_t)((r.out + r.unpacked - 1) / PAGE);

    for (uint32_t page = first; page <= last && g_pager.next_slot < g_pager.slots; ++page)
        if (g_pager.page_slot[page] < 0 && page_cached(page))
            map_page(page);

    unlock();
}

static void* index_main(void*)
{
    uint64_t at = ZONE_HEADER_SIZE;
    uint64_t out = 0;
    uint8_t header[RECORD_HEADER];
    bool have_header = false;
    const char* failure = nullptr;

    while (!g_pager.stopping)
    {
        if (!have_header)
        {
            if (at + RECORD_HEADER > g_pager.file_size)
                break;

            if (!read_at(g_pager.fd, header, sizeof(header), at))
            {
                failure = "a record header could not be read";
                break;
            }
        }

        have_header = false;

        const uint32_t packed = u32_at(header);
        const uint32_t unpacked = u32_at(header + 4);
        const uint32_t aligned = u32_at(header + 8);

        if (!packed && !unpacked && !aligned)
            break;

        if (!unpacked)
        {
            at = (at + SECTION_SIZE - 1) & ~(SECTION_SIZE - 1);
            continue;
        }

        if (unpacked > g_pager.chunk || packed > aligned || aligned > g_pager.packed_capacity || at + RECORD_HEADER + aligned > g_pager.file_size)
        {
            failure = "a record header is damaged";
            break;
        }

        const uint32_t record = g_pager.indexed;
        const bool fill = g_pager.next_slot < g_pager.slots;

        if (fill)
        {
            const bool next = at + RECORD_HEADER + aligned + RECORD_HEADER <= g_pager.file_size;
            const size_t want = aligned + (next ? RECORD_HEADER : 0);

            if (!read_at(g_pager.fd, g_pager.index_buffer, want, at + RECORD_HEADER))
            {
                failure = "a zone record could not be read";
                break;
            }

            if (next)
            {
                memcpy(header, g_pager.index_buffer + aligned, RECORD_HEADER);
                have_header = true;
            }

            if (g_pager.compression == COMPRESSION_STORED)
                memcpy(g_pager.index_unpacked, g_pager.index_buffer, unpacked);
            else if (!inflate_record(g_pager.index_buffer, packed, g_pager.index_unpacked, unpacked, &g_index_scratch))
            {
                failure = "a zone record could not be unpacked";
                break;
            }
        }

        if (!add_record(out, at + RECORD_HEADER, packed, unpacked))
        {
            failure = "the zone has more records than its size allows";
            break;
        }

        out += unpacked;
        at += RECORD_HEADER + aligned;

        if (fill)
            prefill(record);
    }

    if (!failure && !g_pager.stopping && out != g_pager.zone_size)
        failure = "the records do not add up to the zone size";

    if (failure)
    {
        lock();
        set_error(failure);
        unlock();
    }

    __sync_synchronize();
    g_pager.index_done = true;
    g_pager.index_running = false;

    return nullptr;
}

static bool prepare_index(char* error, size_t error_size)
{
    uint8_t header[RECORD_HEADER];

    if (!read_at(g_pager.fd, header, sizeof(header), ZONE_HEADER_SIZE))
        return snprintf(error, error_size, "the first record header could not be read") < 0;

    g_pager.chunk = u32_at(header + 4);

    if (!g_pager.chunk || g_pager.chunk > RECORD_MAX)
        return snprintf(error, error_size, "the first record header is damaged") < 0;

    g_pager.packed_capacity = g_pager.chunk + PACKED_SLACK;
    g_pager.record_capacity = (uint32_t)(g_pager.zone_size / g_pager.chunk) + 2;
    g_pager.records = (page_record_t*)codx_malloc(sizeof(page_record_t) * g_pager.record_capacity);
    g_pager.packed = (uint8_t*)codx_malloc(g_pager.packed_capacity);
    g_pager.index_buffer = (uint8_t*)codx_malloc(g_pager.packed_capacity + RECORD_HEADER);
    g_pager.index_unpacked = (uint8_t*)codx_malloc(g_pager.chunk);

    if (!g_pager.records || !g_pager.packed || !g_pager.index_buffer || !g_pager.index_unpacked)
        return snprintf(error, error_size, "out of memory for the record index") < 0;

    for (page_cache_t& c : g_pager.cache)
    {
        c.record = -1;
        c.data = (uint8_t*)codx_malloc(g_pager.chunk);

        if (!c.data)
            return snprintf(error, error_size, "out of memory for the record cache") < 0;
    }

    return true;
}

static void release()
{
    g_pager.active = false;
    __sync_synchronize();

    if (g_pager.window)
        sceKernelMunmap(g_pager.window, g_pager.window_size);

    for (page_cache_t& c : g_pager.cache)
    {
        codx_free(c.data);
        c.data = nullptr;
        c.record = -1;
    }

    codx_free(g_pager.packed);
    codx_free(g_pager.index_buffer);
    codx_free(g_pager.index_unpacked);
    codx_free(g_pager.records);
    codx_free(g_pager.pool_memory);
    codx_free(g_pager.slot_physical);
    codx_free(g_pager.slot_owner);
    codx_free(g_pager.page_slot);

    if (g_pager.fd >= 0)
        sceKernelClose(g_pager.fd);

    const bool failed = g_pager.failed;
    char error[sizeof(g_pager.error)];

    memcpy(error, g_pager.error, sizeof(error));
    memset(&g_pager, 0, sizeof(g_pager));
    g_pager.fd = -1;
    g_pager.failed = failed;
    memcpy(g_pager.error, error, sizeof(error));
}

bool t7_zonepage_open(const char* path, uint64_t zone_size, size_t pool_bytes, uint8_t** zone, char* error, size_t error_size)
{
    if (g_pager.active || !path || !zone_size || pool_bytes < PAGE * 4)
        return snprintf(error, error_size, "paging is busy or the request is empty") < 0;

    release();
    g_pager.failed = false;
    g_pager.error[0] = 0;
    g_pager.zone_size = zone_size;

    uint64_t file_bytes = 0;

    if (!file_size(path, &file_bytes) || (g_pager.fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0)) < 0)
    {
        release();
        return snprintf(error, error_size, "the zone file cannot be opened") < 0;
    }

    uint8_t header[ZONE_HEADER_SIZE];

    if (!read_at(g_pager.fd, header, sizeof(header), 0))
    {
        release();
        return snprintf(error, error_size, "the zone header cannot be read") < 0;
    }

    g_pager.compression = header[HEADER_COMPRESSION];
    g_pager.file_size = file_bytes;

    if (!prepare_index(error, error_size))
    {
        release();
        return false;
    }

    g_pager.window_size = (size_t)((zone_size + PAGE - 1) & ~(uint64_t)(PAGE - 1));
    g_pager.pages = (uint32_t)(g_pager.window_size / PAGE);
    g_pager.slots = (uint32_t)(pool_bytes / PAGE);

    if (g_pager.slots > g_pager.pages)
        g_pager.slots = g_pager.pages;

    g_pager.pool_memory = (uint8_t*)codx_malloc((size_t)g_pager.slots * PAGE + PAGE);
    g_pager.slot_physical = (off_t*)codx_malloc(sizeof(off_t) * g_pager.slots);
    g_pager.slot_owner = (int32_t*)codx_malloc(sizeof(int32_t) * g_pager.slots);
    g_pager.page_slot = (int32_t*)codx_malloc(sizeof(int32_t) * g_pager.pages);

    if (!g_pager.pool_memory || !g_pager.slot_physical || !g_pager.slot_owner || !g_pager.page_slot)
    {
        release();
        return snprintf(error, error_size, "out of memory for the page pool") < 0;
    }

    g_pager.pool = (uint8_t*)(((uintptr_t)g_pager.pool_memory + PAGE - 1) & ~(uintptr_t)(PAGE - 1));

    for (uint32_t i = 0; i < g_pager.slots; ++i)
    {
        g_pager.slot_owner[i] = -1;

        if (!arena_physical(g_pager.pool + (size_t)i * PAGE, PAGE, &g_pager.slot_physical[i]) || (g_pager.slot_physical[i] & (off_t)(PAGE - 1)))
        {
            release();
            return snprintf(error, error_size, "the converter memory has no direct pages to page with") < 0;
        }
    }

    for (uint32_t i = 0; i < g_pager.pages; ++i)
        g_pager.page_slot[i] = -1;

    void* range = nullptr;

    if (sceKernelReserveVirtualRange(&range, g_pager.window_size, 0, PAGE) < 0)
    {
        release();
        return snprintf(error, error_size, "no %zu MB address range is free for the zone", g_pager.window_size >> 20) < 0;
    }

    g_pager.window = (uint8_t*)range;

    if (!g_watch_installed)
    {
        crash_set_watch(t7_zonepage_fault);
        g_watch_installed = true;
    }

    __sync_synchronize();
    g_pager.active = true;
    g_pager.index_running = true;

    if (!(g_index_started = thread_start_background(&g_index_thread, index_main, "codx_zoneindex", g_index_stack, sizeof(g_index_stack))))
    {
        g_pager.index_running = false;
        release();
        return snprintf(error, error_size, "the record index thread could not start") < 0;
    }

    *zone = g_pager.window;

    return true;
}

void t7_zonepage_close()
{
    if (!g_pager.active && !g_pager.window)
        return;

    g_pager.stopping = true;
    __sync_synchronize();

    if (g_index_started)
    {
        scePthreadJoin(g_index_thread, nullptr);
        g_index_started = false;
    }

    lock();
    release();
}

const char* t7_zonepage_error()
{
    return g_pager.failed ? g_pager.error : nullptr;
}
