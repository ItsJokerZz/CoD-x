#include "includes.hpp"
#include "SHARED/download/internal.hpp"

using namespace download;

static constexpr int CONNECTIONS = 24;
static constexpr int UNPACKERS = 7;
static constexpr int WRITERS = 1;
static constexpr int PARTS = CONNECTIONS + UNPACKERS * 2;
static constexpr int PARTS_MIN = 4;
static constexpr int PLAINS = 24;
static constexpr int PLAINS_MIN = 2;
static constexpr int PLAINS_SPARE = 2;
static constexpr int UNPACKERS_MIN = 2;
static constexpr int CONNECTIONS_MIN = 2;
static constexpr size_t MEMORY_KEPT = 32 * 1024 * 1024;
static constexpr size_t MEMORY_MIN = 12 * 1024 * 1024;
static constexpr size_t MEMORY_PER_UNPACKER = 6 * 1024 * 1024;
static constexpr size_t UNPACKER_SIZE = DEPOT_CHUNK_MAX + 512 * 1024;
static constexpr size_t THREAD_SIZE = 144 * 1024;
static constexpr int TRIES = 6;
static constexpr int STATUS_OK = 200;
static constexpr int WRITER_PRIORITY = 710;
static constexpr uint64_t HOLD_AFTER = 3ull * 1000 * 1000;
static constexpr int FILE_MODE = 0777;
static constexpr int NO_FILE = -1;
static constexpr unsigned WAIT_US = 100 * 1000;
static constexpr size_t READ_STEP = 64 * 1024;

static_assert(1 + CONNECTIONS + UNPACKERS + WRITERS <= THREADS, "more threads than stacks");

struct part_t
{
    uint8_t* data;
    size_t   size;
    uint32_t chunk;
    int      tries;
};

struct plain_t
{
    uint8_t* data;
    uint32_t chunk;
};

struct again_t
{
    uint32_t chunk;
    int      tries;
};

struct open_file_t
{
    int      fd;
    uint32_t left;
    uint64_t reserved;
};

struct stage_t
{
    uint8_t* data;
    uint32_t file;
    uint64_t offset;
    size_t   size;
};

struct plan_t
{
    int connections;
    int unpackers;
    int parts;
    int plains;
};

struct state_t
{
    const list_t*   list;
    const char*     folder;
    counters_t*     counters;
    ScePthreadMutex lock;
    ScePthreadCond  changed;
    ScePthreadMutex files_lock;
    open_file_t*    files;
    part_t          parts[PARTS];
    part_t*         free[PARTS];
    part_t*         ready[PARTS];
    again_t         again[PARTS];
    plain_t         plains[PLAINS];
    plain_t*        empty[PLAINS];
    plain_t*        full[PLAINS];
    int             empty_count;
    int             full_count;
    int             free_count;
    int             ready_count;
    int             again_count;
    uint8_t*        done;
    uint32_t        first;
    uint32_t        next;
    uint32_t        left;
    uint64_t        put_bytes;
    uint64_t        put_time;
    uint64_t        puts;
    volatile uint64_t unpack_time;
    volatile uint64_t unpack_bytes;
    volatile uint64_t receive_time;
    volatile uint64_t receive_bytes;
    volatile int    connections;
    volatile int    unpackers;
    volatile int    writers;
    volatile int    slots;
    aes256_t        key;
};

static state_t g_chunks = {};

static bool held()
{
    return crash_frame_age() > HOLD_AFTER;
}

static void wait_changed()
{
    scePthreadCondTimedwait(&g_chunks.changed, &g_chunks.lock, WAIT_US);
}

static int file_of(uint32_t index)
{
    open_file_t& file = g_chunks.files[index];
    char path[DOWNLOAD_PATH_SIZE];

    scePthreadMutexLock(&g_chunks.files_lock);

    if (file.fd < 0)
    {
        const bool named = snprintf(path, sizeof(path), "%s/%s", g_chunks.folder, g_chunks.list->files[index].name) < (int)sizeof(path);

        file.fd = named ? sceKernelOpen(path, SCE_KERNEL_O_RDWR | SCE_KERNEL_O_CREAT, FILE_MODE) : NO_FILE;

        if (file.fd < 0)
        {
            log_warning("download", "%s could not be opened: 0x%08X", path, (unsigned)file.fd);
            fetch_fail(download_error::Write);
        }
    }

    const int fd = file.fd;

    scePthreadMutexUnlock(&g_chunks.files_lock);

    return fd;
}

static void file_done(uint32_t index)
{
    open_file_t& file = g_chunks.files[index];

    scePthreadMutexLock(&g_chunks.files_lock);

    if (!--file.left && file.fd >= 0)
    {
        sceKernelClose(file.fd);
        file.fd = NO_FILE;
    }

    scePthreadMutexUnlock(&g_chunks.files_lock);
}

static part_t* take_free()
{
    part_t* part = nullptr;

    scePthreadMutexLock(&g_chunks.lock);

    while (!part && g_chunks.left && !fetch_ended())
    {
        if (held() || !g_chunks.free_count || (!g_chunks.again_count && g_chunks.next == g_chunks.list->chunks.chunk_count))
        {
            wait_changed();
            continue;
        }

        part = g_chunks.free[--g_chunks.free_count];

        if (g_chunks.again_count)
        {
            const again_t& again = g_chunks.again[--g_chunks.again_count];

            part->chunk = again.chunk;
            part->tries = again.tries;
        }
        else
        {
            part->chunk = g_chunks.next++;
            part->tries = 0;
        }
    }

    scePthreadMutexUnlock(&g_chunks.lock);

    return part;
}

static part_t* take_ready()
{
    part_t* part = nullptr;

    scePthreadMutexLock(&g_chunks.lock);

    while (!part && g_chunks.left && !fetch_ended())
    {
        if (held() || !g_chunks.ready_count)
        {
            wait_changed();
            continue;
        }

        int first = 0;

        for (int i = 1; i < g_chunks.ready_count; ++i)
            if (g_chunks.ready[i]->chunk < g_chunks.ready[first]->chunk)
                first = i;

        part = g_chunks.ready[first];
        g_chunks.ready[first] = g_chunks.ready[--g_chunks.ready_count];
    }

    scePthreadMutexUnlock(&g_chunks.lock);

    return part;
}

static void put_ready(part_t* part)
{
    scePthreadMutexLock(&g_chunks.lock);
    g_chunks.ready[g_chunks.ready_count++] = part;
    scePthreadCondBroadcast(&g_chunks.changed);
    scePthreadMutexUnlock(&g_chunks.lock);
}

static void put_free(part_t* part, bool again)
{
    scePthreadMutexLock(&g_chunks.lock);

    if (again)
        g_chunks.again[g_chunks.again_count++] = { part->chunk, part->tries };

    g_chunks.free[g_chunks.free_count++] = part;
    scePthreadCondBroadcast(&g_chunks.changed);
    scePthreadMutexUnlock(&g_chunks.lock);
}

static void chunk_done(uint32_t chunk)
{
    file_done(g_chunks.list->chunks.chunks[chunk].file);

    scePthreadMutexLock(&g_chunks.lock);
    --g_chunks.left;
    g_chunks.done[chunk] = 1;

    while (g_chunks.first < g_chunks.list->chunks.chunk_count && g_chunks.done[g_chunks.first])
        ++g_chunks.first;

    scePthreadCondBroadcast(&g_chunks.changed);
    scePthreadMutexUnlock(&g_chunks.lock);
}

static plain_t* take_empty()
{
    plain_t* plain = nullptr;

    scePthreadMutexLock(&g_chunks.lock);

    while (!plain && !fetch_ended())
    {
        if (g_chunks.empty_count)
            plain = g_chunks.empty[--g_chunks.empty_count];
        else
            wait_changed();
    }

    if (plain && !g_chunks.empty_count)
        scePthreadCondBroadcast(&g_chunks.changed);

    scePthreadMutexUnlock(&g_chunks.lock);

    return plain;
}

static plain_t* take_full()
{
    plain_t* plain = nullptr;

    scePthreadMutexLock(&g_chunks.lock);

    while (!plain && g_chunks.left && !fetch_ended())
    {
        if (held() || !g_chunks.full_count)
        {
            wait_changed();
            continue;
        }

        int first = 0;

        for (int i = 1; i < g_chunks.full_count; ++i)
            if (g_chunks.full[i]->chunk < g_chunks.full[first]->chunk)
                first = i;

        if (g_chunks.full[first]->chunk != g_chunks.first && g_chunks.empty_count)
        {
            wait_changed();
            continue;
        }

        plain = g_chunks.full[first];
        g_chunks.full[first] = g_chunks.full[--g_chunks.full_count];
    }

    scePthreadMutexUnlock(&g_chunks.lock);

    return plain;
}

static void put_plain(plain_t* plain, bool full)
{
    scePthreadMutexLock(&g_chunks.lock);

    if (full)
        g_chunks.full[g_chunks.full_count++] = plain;
    else
        g_chunks.empty[g_chunks.empty_count++] = plain;

    scePthreadCondBroadcast(&g_chunks.changed);
    scePthreadMutexUnlock(&g_chunks.lock);
}

static bool kept_chunk(const depot_chunk_t& chunk, uint8_t* room)
{
    if (g_chunks.list->files[chunk.file].kept < chunk.offset + chunk.size)
        return false;

    uint8_t digest[SHA1_SIZE];
    const int fd = file_of(chunk.file);

    if (fd < 0 || !file_get(fd, room, chunk.size, chunk.offset))
        return false;

    sha1(room, chunk.size, digest);

    return !memcmp(digest, chunk.id, SHA1_SIZE);
}

static bool receive_body(http_t* http, part_t* part)
{
    const size_t size = (size_t)http->total;

    if (!size || size > DEPOT_PACKED_MAX)
        return false;

    for (part->size = 0; part->size < size;)
    {
        const size_t left = size - part->size;
        const int got = http_read(http, part->data + part->size, left < READ_STEP ? left : READ_STEP);

        if (got <= 0)
            return false;

        part->size += (size_t)got;
        fetch_add(&g_chunks.counters->received, (uint64_t)got);
    }

    return true;
}

static bool receive(http_t* http, part_t* part, int* host_at)
{
    const list_t& list = *g_chunks.list;
    const depot_chunk_t& chunk = list.chunks.chunks[part->chunk];
    char id[SHA1_SIZE * 2 + 1];
    char url[HTTP_URL_SIZE];

    for (size_t i = 0; i < SHA1_SIZE; ++i)
        snprintf(id + i * 2, 3, "%02x", chunk.id[i]);

    if (part->tries)
        ++*host_at;

    for (; part->tries < TRIES && !fetch_ended(); ++part->tries, ++*host_at)
    {
        const char* const host = list.hosts.names[*host_at % list.hosts.count];

        snprintf(url, sizeof(url), "https://%s/depot/%u/chunk/%s", host, (unsigned)list.depot, id);

        const int status = http_get(http, url);

        if (status == STATUS_OK && receive_body(http, part))
            return true;

        if (!fetch_ended())
            log_warning("download", "%s answered %d, asking again", host, status);

        fetch_wait(part->tries);
    }

    if (!fetch_ended())
        fetch_fail(download_error::NoAnswer);

    return false;
}

static void* connection_thread(void*)
{
    http_t* const http = http_create(fetch_ended);
    int host_at = __sync_fetch_and_add(&g_chunks.slots, 1);

    if (!http)
        return nullptr;

    __sync_fetch_and_add(&g_chunks.connections, 1);

    while (part_t* const part = take_free())
    {
        const depot_chunk_t& chunk = g_chunks.list->chunks.chunks[part->chunk];
        const uint64_t began = sceKernelGetProcessTime();

        if (!part->tries && kept_chunk(chunk, part->data))
        {
            fetch_add(&g_chunks.counters->done, chunk.size);
            chunk_done(part->chunk);
            put_free(part, false);
        }
        else if (receive(http, part, &host_at))
        {
            fetch_add(&g_chunks.receive_time, sceKernelGetProcessTime() - began);
            fetch_add(&g_chunks.receive_bytes, part->size);
            put_ready(part);
        }
        else
        {
            put_free(part, false);
        }
    }

    http_free(http);

    return nullptr;
}

static bool unpack_part(depot_unpacker_t* unpacker, part_t* part, plain_t* plain)
{
    const depot_chunk_t& chunk = g_chunks.list->chunks.chunks[part->chunk];

    plain->chunk = part->chunk;

    if (depot_unpack(unpacker, g_chunks.key, part->data, part->size, plain->data, chunk.size, chunk.id))
    {
        put_free(part, false);
        return true;
    }

    if (unpacker->no_memory)
        return false;

    const bool again = ++part->tries < TRIES;

    log_warning("download", "a damaged part arrived%s", again ? ", asking again" : "");

    if (!again)
        fetch_fail(download_error::Damaged);

    put_free(part, again);

    return false;
}

static void* unpack_thread(void*)
{
    depot_unpacker_t unpacker = {};

    while (part_t* const part = take_ready())
    {
        plain_t* const plain = take_empty();

        if (!plain)
            break;

        const uint64_t began = sceKernelGetProcessTime();
        const bool unpacked = unpack_part(&unpacker, part, plain);

        fetch_add(&g_chunks.unpack_time, sceKernelGetProcessTime() - began);
        fetch_add(&g_chunks.unpack_bytes, g_chunks.list->chunks.chunks[plain->chunk].size);

        put_plain(plain, unpacked);

        if (!unpacked && unpacker.no_memory)
        {
            const bool last = __sync_sub_and_fetch(&g_chunks.unpackers, 1) <= 0;

            log_warning("download", "not enough memory to unpack with one more thread");
            put_ready(part);

            if (last)
                fetch_fail(download_error::Memory);

            break;
        }
    }

    depot_unpacker_free(&unpacker);

    return nullptr;
}

static bool stage_write(stage_t* stage)
{
    if (!stage->size)
        return true;

    const int fd = file_of(stage->file);
    const uint64_t end = stage->offset + stage->size;
    const uint64_t began = sceKernelGetProcessTime();
    open_file_t& file = g_chunks.files[stage->file];

    if (fd >= 0 && file.reserved < end)
        file.reserved = file_reserve(fd, g_chunks.list->files[stage->file].size, end);

    const bool wrote = fd >= 0 && file_write(fd, stage->data, stage->size, stage->offset);

    if (wrote)
    {
        g_chunks.put_time += sceKernelGetProcessTime() - began;
        g_chunks.put_bytes += stage->size;
        ++g_chunks.puts;
        fetch_add(&g_chunks.counters->written, stage->size);
    }

    stage->size = 0;

    return wrote;
}

static bool stage_add(stage_t* stage, uint32_t file, const uint8_t* data, size_t size, uint64_t offset)
{
    if (stage->size && (stage->file != file || stage->offset + stage->size != offset) && !stage_write(stage))
        return false;

    while (size)
    {
        if (!stage->size)
        {
            stage->file = file;
            stage->offset = offset;
        }

        const size_t room = STAGE_SIZE - (size_t)(offset % STAGE_SIZE);
        const size_t take = size < room ? size : room;

        memcpy(stage->data + stage->size, data, take);
        stage->size += take;
        data += take;
        size -= take;
        offset += take;

        if (take == room && !stage_write(stage))
            return false;
    }

    return true;
}

static void* write_thread(void*)
{
    stage_t stage = { stage_take(), 0, 0, 0 };

    __sync_fetch_and_add(&g_chunks.writers, 1);
    scePthreadSetprio(scePthreadSelf(), WRITER_PRIORITY);

    while (plain_t* const plain = take_full())
    {
        const depot_chunk_t& chunk = g_chunks.list->chunks.chunks[plain->chunk];

        if (stage_add(&stage, chunk.file, plain->data, chunk.size, chunk.offset))
        {
            fetch_add(&g_chunks.counters->fetched, chunk.size);
            fetch_add(&g_chunks.counters->done, chunk.size);
            chunk_done(plain->chunk);
        }

        put_plain(plain, false);
    }

    stage_write(&stage);
    stage_drop();

    return nullptr;
}

static int start_threads(ScePthread* threads, int* started, int count, void* (*entry)(void*), const char* name)
{
    const int before = *started;

    for (int i = 0; i < count; ++i)
        if (begin_thread(&threads[*started], entry, name, *started + 1))
            ++*started;

    return *started - before;
}

static int within(size_t value, int least, int most)
{
    return value < (size_t)least ? least : value > (size_t)most ? most : (int)value;
}

static plan_t make_plan()
{
    const size_t room = pool_room();
    const size_t memory = room > MEMORY_KEPT + MEMORY_MIN ? room - MEMORY_KEPT : MEMORY_MIN;
    plan_t plan = {};

    plan.unpackers = within(memory / MEMORY_PER_UNPACKER, UNPACKERS_MIN, UNPACKERS);
    plan.plains = within((size_t)(plan.unpackers + WRITERS + PLAINS_SPARE), PLAINS_MIN, PLAINS);

    const size_t taken = (size_t)plan.unpackers * (UNPACKER_SIZE + THREAD_SIZE) + (size_t)plan.plains * DEPOT_CHUNK_MAX;

    plan.parts = within(memory > taken ? (memory - taken) / (DEPOT_PACKED_MAX + THREAD_SIZE) : 0, PARTS_MIN, PARTS);
    plan.connections = within((size_t)(plan.parts * 9 / 10), CONNECTIONS_MIN, CONNECTIONS);

    return plan;
}

static bool make_state(const list_t& list, const char* folder, counters_t* counters, const plan_t& plan)
{
    memset(&g_chunks, 0, sizeof(g_chunks));
    g_chunks.list = &list;
    g_chunks.folder = folder;
    g_chunks.counters = counters;
    g_chunks.files = (open_file_t*)codx_malloc(sizeof(open_file_t) * (size_t)(list.file_count + 1));

    g_chunks.done = (uint8_t*)codx_calloc((size_t)list.chunks.chunk_count + 1, 1);

    if (!g_chunks.files || !g_chunks.done)
        return false;

    for (int i = 0; i < list.file_count; ++i)
        g_chunks.files[i] = { NO_FILE, 0, 0 };

    for (uint32_t i = 0; i < list.chunks.chunk_count; ++i)
        ++g_chunks.files[list.chunks.chunks[i].file].left;

    g_chunks.left = list.chunks.chunk_count;

    for (int i = 0; i < plan.parts; ++i)
    {
        part_t& part = g_chunks.parts[i];

        part.data = (uint8_t*)codx_malloc(DEPOT_PACKED_MAX);

        if (part.data)
            g_chunks.free[g_chunks.free_count++] = &part;
    }

    for (int i = 0; i < plan.plains; ++i)
    {
        plain_t& plain = g_chunks.plains[i];

        plain.data = (uint8_t*)codx_malloc(DEPOT_CHUNK_MAX);

        if (plain.data)
            g_chunks.empty[g_chunks.empty_count++] = &plain;
    }

    aes256_decrypt_key(&g_chunks.key, list.key);

    return g_chunks.free_count >= PARTS_MIN && g_chunks.empty_count >= PLAINS_MIN;
}

static void drop_state()
{
    for (part_t& part : g_chunks.parts)
        codx_free(part.data);

    for (plain_t& plain : g_chunks.plains)
        codx_free(plain.data);

    for (int i = 0; g_chunks.files && i < g_chunks.list->file_count; ++i)
        if (g_chunks.files[i].fd >= 0)
            sceKernelClose(g_chunks.files[i].fd);

    codx_free(g_chunks.files);
    codx_free(g_chunks.done);
    secure_zero(&g_chunks, sizeof(g_chunks));
}

bool download::fetch_chunks(const list_t& list, const char* folder, counters_t* counters)
{
    ScePthread threads[CONNECTIONS + UNPACKERS + WRITERS];
    int started = 0;
    const plan_t plan = make_plan();
    const uint64_t began = sceKernelGetProcessTime();
    bool worked = make_state(list, folder, counters, plan);

    if (worked)
    {
        log_info("download", "%d connections, %d unpackers, %d + %d buffers", plan.connections, plan.unpackers, plan.parts, plan.plains);
        g_chunks.unpackers = plan.unpackers;

        scePthreadMutexInit(&g_chunks.lock, nullptr, "codx_chunks");
        scePthreadMutexInit(&g_chunks.files_lock, nullptr, "codx_files");
        scePthreadCondInit(&g_chunks.changed, nullptr, "codx_chunks");

        const int writers = start_threads(threads, &started, WRITERS, write_thread, "codx_write");
        const int unpackers = start_threads(threads, &started, plan.unpackers, unpack_thread, "codx_unpack");
        const bool unpacking = __sync_sub_and_fetch(&g_chunks.unpackers, plan.unpackers - unpackers) > 0;

        if (!writers || !unpacking || !start_threads(threads, &started, plan.connections, connection_thread, "codx_download"))
            fetch_fail(download_error::Memory);

        for (int i = 0; i < started; ++i)
            scePthreadJoin(threads[i], nullptr);

        uint64_t part_size = 0;

        for (uint32_t i = 0; i < list.chunks.chunk_count; ++i)
            part_size += list.chunks.chunks[i].size;

        part_size /= list.chunks.chunk_count ? list.chunks.chunk_count : 1;

        const double passed = (double)(sceKernelGetProcessTime() - began);

        if (g_chunks.unpack_time && g_chunks.receive_time)
            log_info("download", "%d connection(s) were busy %.0f%% of the time at %.1f MB/s each, %d unpacker(s) %.0f%% at %.1f MB/s each", plan.connections, (double)g_chunks.receive_time * 100.0 / (passed * plan.connections), (double)g_chunks.receive_bytes / (double)g_chunks.receive_time, plan.unpackers, (double)g_chunks.unpack_time * 100.0 / (passed * plan.unpackers), (double)g_chunks.unpack_bytes / (double)g_chunks.unpack_time);

        if (g_chunks.put_time)
            log_info("download", "%llu MB in %llu writes (parts of %llu KB), %.1f MB/s overall, the drive took %.1f MB/s", (unsigned long long)(g_chunks.put_bytes >> 20), (unsigned long long)g_chunks.puts, (unsigned long long)(part_size >> 10), (double)g_chunks.put_bytes / (double)(sceKernelGetProcessTime() - began), (double)g_chunks.put_bytes / (double)g_chunks.put_time);

        worked = g_chunks.connections && g_chunks.unpackers && g_chunks.writers && (!g_chunks.left || fetch_ended());

        scePthreadCondDestroy(&g_chunks.changed);
        scePthreadMutexDestroy(&g_chunks.files_lock);
        scePthreadMutexDestroy(&g_chunks.lock);
    }

    drop_state();

    return worked;
}
