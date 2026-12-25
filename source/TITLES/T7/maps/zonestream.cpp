#include "TITLES/T7/includes.hpp"
#include "SHARED/memory/arena.hpp"

struct z_stream_t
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

static_assert(sizeof(z_stream_t) == 112, "z_stream layout");

using inflate_init_t = int (*)(z_stream_t*, int, const char*, int);
using inflate_t = int (*)(z_stream_t*, int);
using inflate_end_t = int (*)(z_stream_t*);

static constexpr size_t HEADER_COMPRESSION = 13;
static constexpr size_t HEADER_ENCRYPTED = 15;
static constexpr size_t BLOCK_RECORD = 16;
static constexpr uint64_t SECTION_SIZE = 0x800000;
static constexpr uint32_t BLOCK_MAX = 0x400000;
static constexpr uint8_t COMPRESSION_STORED = 0;
static constexpr uint8_t COMPRESSION_ZLIB = 1;
static constexpr uint8_t COMPRESSION_ZLIB_HIGH = 2;
static constexpr int Z_FINISH = 4;
static constexpr int Z_STREAM_END = 1;
static constexpr char ZLIB_VERSION[] = "1.2.8";

static void* zone_alloc(void*, uint32_t items, uint32_t size)
{
    return codx_heap_calloc(items, size);
}

static void zone_free(void*, void* block)
{
    codx_free(block);
}

static bool inflate_block(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    z_stream_t stream;

    memset(&stream, 0, sizeof(stream));
    stream.zalloc = zone_alloc;
    stream.zfree = zone_free;

    if (((inflate_init_t)(base + t7_addr::assets::inflateInit2_))(&stream, 0, ZLIB_VERSION, (int)sizeof(stream)) != 0)
        return false;

    stream.next_in = in;
    stream.avail_in = (uint32_t)in_size;
    stream.next_out = out;
    stream.avail_out = (uint32_t)out_size;

    const int result = ((inflate_t)(base + t7_addr::assets::inflate))(&stream, Z_FINISH);
    const uint64_t produced = stream.total_out;

    ((inflate_end_t)(base + t7_addr::assets::inflateEnd))(&stream);

    return result == Z_STREAM_END && produced == out_size;
}

static bool read_at(int fd, void* out, size_t size, uint64_t offset)
{
    uint8_t* bytes = (uint8_t*)out;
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

static bool grow(uint8_t** buffer, size_t* capacity, size_t want)
{
    if (want <= *capacity)
        return true;

    uint8_t* const grown = (uint8_t*)codx_heap_realloc(*buffer, want);

    if (!grown)
        return false;

    *buffer = grown;
    *capacity = want;

    return true;
}

static bool fail(zone_stream_t* stream, const char* reason)
{
    if (!stream->failed)
        str_copy(stream->error, sizeof(stream->error), reason);

    stream->failed = true;

    return false;
}

static bool next_block(zone_stream_t* stream)
{
    while (stream->record_at + BLOCK_RECORD <= stream->file_size)
    {
        uint8_t record[BLOCK_RECORD];

        if (!read_at(stream->fd, record, sizeof(record), stream->record_at))
            return fail(stream, "a block record could not be read");

        const uint32_t compressed = read_u32(record);
        const uint32_t decompressed = read_u32(record + 4);
        const uint32_t aligned = read_u32(record + 8);

        if (!compressed && !decompressed && !aligned)
            break;

        if (!decompressed)
        {
            stream->record_at = (stream->record_at + SECTION_SIZE - 1) & ~(SECTION_SIZE - 1);
            continue;
        }

        if (decompressed > BLOCK_MAX || compressed > aligned || stream->record_at + BLOCK_RECORD + aligned > stream->file_size)
            return fail(stream, "a block record is damaged");

        if (!grow(&stream->packed, &stream->packed_capacity, compressed) || !grow(&stream->unpacked, &stream->unpacked_capacity, decompressed))
            return fail(stream, "out of memory for one block");

        if (!read_at(stream->fd, stream->packed, compressed, stream->record_at + BLOCK_RECORD))
            return fail(stream, "a block could not be read");

        if (stream->compression == COMPRESSION_STORED)
            memcpy(stream->unpacked, stream->packed, decompressed);
        else if (!inflate_block(stream->packed, compressed, stream->unpacked, decompressed))
            return fail(stream, "a block could not be unpacked");

        stream->record_at += BLOCK_RECORD + aligned;
        stream->chunk_size = decompressed;
        stream->chunk_used = 0;

        return true;
    }

    stream->ended = true;

    return false;
}

bool t7_zone_stream_open(zone_stream_t* stream, const char* path)
{
    memset(stream, 0, sizeof(*stream));
    stream->fd = -1;

    if (!file_size(path, &stream->file_size))
        return fail(stream, "the file cannot be read");

    stream->fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (stream->fd < 0)
        return fail(stream, "the file cannot be opened");

    if (stream->file_size < ZONE_HEADER_SIZE || !read_at(stream->fd, stream->header, sizeof(stream->header), 0))
        return fail(stream, "the file is too short for a fastfile");

    if (!t7_zone_header_magic(stream->header))
        return fail(stream, "not a TAff0000 fastfile");

    stream->compression = stream->header[HEADER_COMPRESSION];

    if (stream->header[HEADER_ENCRYPTED])
        return fail(stream, "the fastfile is encrypted");

    if (stream->compression != COMPRESSION_STORED && stream->compression != COMPRESSION_ZLIB && stream->compression != COMPRESSION_ZLIB_HIGH)
        return fail(stream, "unknown block compression");

    stream->record_at = ZONE_HEADER_SIZE;

    return true;
}

void t7_zone_stream_close(zone_stream_t* stream)
{
    if (stream->fd >= 0)
        sceKernelClose(stream->fd);

    codx_free(stream->packed);
    codx_free(stream->unpacked);

    stream->fd = -1;
    stream->packed = nullptr;
    stream->unpacked = nullptr;
    stream->packed_capacity = 0;
    stream->unpacked_capacity = 0;
}

bool t7_zone_stream_chunk(zone_stream_t* stream, const uint8_t** data, size_t* size)
{
    if (stream->failed)
        return false;

    while (stream->chunk_used >= stream->chunk_size)
        if (!next_block(stream))
            return false;

    *data = stream->unpacked + stream->chunk_used;
    *size = stream->chunk_size - stream->chunk_used;

    return true;
}

void t7_zone_stream_consume(zone_stream_t* stream, size_t size)
{
    const size_t left = stream->chunk_size - stream->chunk_used;
    const size_t used = size < left ? size : left;

    stream->chunk_used += used;
    stream->consumed += used;
}

bool t7_zone_stream_read(zone_stream_t* stream, void* out, size_t size)
{
    uint8_t* bytes = (uint8_t*)out;

    while (size)
    {
        const uint8_t* data;
        size_t available;

        if (!t7_zone_stream_chunk(stream, &data, &available))
            return fail(stream, "the zone ended early");

        const size_t now = available < size ? available : size;

        if (bytes)
        {
            memcpy(bytes, data, now);
            bytes += now;
        }

        t7_zone_stream_consume(stream, now);
        size -= now;
    }

    return true;
}

static constexpr int PARALLEL_WORKERS = 8;
static constexpr size_t PARALLEL_STACK = 128 * 1024;
static constexpr size_t STACK_ALIGN = 16 * 1024;
static constexpr uint32_t SECTION_RECORDS_MAX = 4096;
static constexpr uint32_t PARALLEL_WAIT_US = 50;

struct section_record_t
{
    uint32_t at;
    uint32_t compressed;
    uint32_t decompressed;
};

struct section_reader_t
{
    uint8_t*          buffer;
    section_record_t* records;
};

struct parallel_read_t
{
    volatile int      lock;
    int               fd;
    uint8_t           compression;
    uint64_t          file_size;
    uint8_t*          out;
    uint64_t          size;
    uint32_t          sections;
    volatile uint32_t next_section;
    volatile uint32_t resolved;
    volatile int      started;
    volatile int      running;
    volatile bool     failed;
    volatile bool     ended;
    uint32_t          end_section;
    uint8_t*          parsed;
    uint64_t*         produced;
    uint64_t*         base;
    section_reader_t  readers[PARALLEL_WORKERS];
    const char*       error;
};

static parallel_read_t* g_parallel = nullptr;
static uint8_t g_reader_stacks[PARALLEL_WORKERS][PARALLEL_STACK] __attribute__((aligned(STACK_ALIGN)));
static volatile int g_parallel_busy = 0;

static void parallel_lock(parallel_read_t* p)
{
    while (__sync_lock_test_and_set(&p->lock, 1))
        sceKernelUsleep(PARALLEL_WAIT_US);
}

static void parallel_unlock(parallel_read_t* p)
{
    __sync_lock_release(&p->lock);
}

static void parallel_fail(parallel_read_t* p, const char* error)
{
    parallel_lock(p);

    if (!p->failed)
        p->error = error;

    p->failed = true;
    parallel_unlock(p);
}

static uint64_t section_start(uint32_t section)
{
    return section ? (uint64_t)section * SECTION_SIZE : ZONE_HEADER_SIZE;
}

static void resolve(parallel_read_t* p)
{
    while (p->resolved < p->sections && p->parsed[p->resolved])
    {
        const uint32_t k = p->resolved;

        if (k + 1 < p->sections)
            p->base[k + 1] = p->base[k] + p->produced[k];

        __sync_synchronize();
        p->resolved = k + 1;
    }
}

static bool read_section(parallel_read_t* p, section_reader_t* reader, uint32_t section)
{
    const uint64_t start = section_start(section);
    const uint64_t end = (uint64_t)(section + 1) * SECTION_SIZE < p->file_size ? (uint64_t)(section + 1) * SECTION_SIZE : p->file_size;
    const size_t length = (size_t)(end - start);

    if (!read_at(p->fd, reader->buffer, length, start))
    {
        parallel_fail(p, "a zone section could not be read");
        return false;
    }

    uint32_t count = 0;
    uint64_t produced = 0;
    size_t pos = 0;
    bool ended = false;

    while (pos + BLOCK_RECORD <= length)
    {
        const uint32_t compressed = read_u32(reader->buffer + pos);
        const uint32_t decompressed = read_u32(reader->buffer + pos + 4);
        const uint32_t aligned = read_u32(reader->buffer + pos + 8);

        if (!compressed && !decompressed && !aligned)
        {
            ended = true;
            break;
        }

        if (!decompressed)
            break;

        if (decompressed > BLOCK_MAX || compressed > aligned || pos + BLOCK_RECORD + aligned > length || count >= SECTION_RECORDS_MAX)
        {
            parallel_fail(p, "a block record is damaged");
            return false;
        }

        reader->records[count++] = { (uint32_t)(pos + BLOCK_RECORD), compressed, decompressed };
        produced += decompressed;
        pos += BLOCK_RECORD + aligned;
    }

    parallel_lock(p);
    p->produced[section] = produced;

    if (ended && (!p->ended || section < p->end_section))
    {
        p->ended = true;
        p->end_section = section;
    }

    __sync_synchronize();
    p->parsed[section] = 1;
    resolve(p);
    parallel_unlock(p);

    while (p->resolved <= section && !p->failed)
        sceKernelUsleep(PARALLEL_WAIT_US);

    if (p->failed)
        return false;

    uint64_t at = p->base[section];

    for (uint32_t i = 0; i < count; ++i)
    {
        const section_record_t& r = reader->records[i];

        if (at + r.decompressed > p->size)
        {
            if (p->ended && section > p->end_section)
                return true;

            parallel_fail(p, "the blocks hold more than the zone size");
            return false;
        }

        bool ok = true;

        if (p->compression == COMPRESSION_STORED)
            memcpy(p->out + at, reader->buffer + r.at, r.decompressed);
        else
            ok = inflate_block(reader->buffer + r.at, r.compressed, p->out + at, r.decompressed);

        if (!ok)
        {
            parallel_fail(p, "a block could not be unpacked");
            return false;
        }

        at += r.decompressed;
    }

    return true;
}

static void* parallel_worker(void*)
{
    parallel_read_t* const p = g_parallel;
    const int index = __sync_fetch_and_add(&p->started, 1);

    if (index >= 0 && index < PARALLEL_WORKERS)
    {
        section_reader_t* const reader = &p->readers[index];

        while (!p->failed)
        {
            const uint32_t section = __sync_fetch_and_add(&p->next_section, 1);

            if (section >= p->sections || (p->ended && section > p->end_section))
                break;

            if (!read_section(p, reader, section))
                break;
        }
    }

    __sync_fetch_and_sub(&p->running, 1);

    return nullptr;
}

static void parallel_free(parallel_read_t* p)
{
    if (!p)
        return;

    for (section_reader_t& reader : p->readers)
    {
        codx_free(reader.buffer);
        codx_free(reader.records);
    }

    codx_free(p->parsed);
    codx_free(p->produced);
    codx_free(p->base);
    codx_free(p);
}

static bool parallel_read(zone_stream_t* stream, uint8_t* out, size_t size)
{
    if (stream->record_at != ZONE_HEADER_SIZE || __sync_lock_test_and_set(&g_parallel_busy, 1))
        return false;

    parallel_read_t* const p = (parallel_read_t*)codx_calloc(1, sizeof(parallel_read_t));
    bool memory = p != nullptr;

    if (memory)
    {
        p->fd = stream->fd;
        p->compression = stream->compression;
        p->file_size = stream->file_size;
        p->out = out;
        p->size = size;
        p->sections = (uint32_t)((stream->file_size + SECTION_SIZE - 1) / SECTION_SIZE);
        p->parsed = (uint8_t*)codx_calloc(p->sections, 1);
        p->produced = (uint64_t*)codx_calloc(p->sections, sizeof(uint64_t));
        p->base = (uint64_t*)codx_calloc(p->sections, sizeof(uint64_t));
        memory = p->sections && p->parsed && p->produced && p->base;

        for (int i = 0; memory && i < PARALLEL_WORKERS; ++i)
        {
            p->readers[i].buffer = (uint8_t*)codx_malloc(SECTION_SIZE);
            p->readers[i].records = (section_record_t*)codx_malloc(sizeof(section_record_t) * SECTION_RECORDS_MAX);
            memory = p->readers[i].buffer && p->readers[i].records;
        }
    }

    bool used = false;
    bool ok = false;

    if (memory)
    {
        g_parallel = p;

        ScePthread threads[PARALLEL_WORKERS];
        int started_threads = 0;

        for (int i = 0; i < PARALLEL_WORKERS; ++i)
        {
            __sync_fetch_and_add(&p->running, 1);

            if (!thread_start_background(&threads[started_threads], parallel_worker, "codx_zoneread", g_reader_stacks[i], PARALLEL_STACK))
            {
                __sync_fetch_and_sub(&p->running, 1);
                break;
            }

            ++started_threads;
        }

        used = started_threads > 0;

        for (int i = 0; i < started_threads; ++i)
            scePthreadJoin(threads[i], nullptr);

        uint64_t total = 0;

        for (uint32_t k = 0; k < p->resolved; ++k)
            total += p->produced[k];

        if (used && p->failed)
            fail(stream, p->error ? p->error : "the zone could not be read");
        else if (used && total < size)
            fail(stream, "the zone ended early");
        else
            ok = used;
    }

    g_parallel = nullptr;
    parallel_free(p);
    __sync_lock_release(&g_parallel_busy);

    if (ok)
    {
        stream->chunk_size = 0;
        stream->chunk_used = 0;
        stream->consumed += size;
        stream->ended = true;
    }

    return ok;
}

bool t7_zone_stream_read_all(zone_stream_t* stream, void* out, size_t size)
{
    if (stream->failed)
        return false;

    if (!stream->consumed && !stream->chunk_size && size >= SECTION_SIZE && parallel_read(stream, (uint8_t*)out, size))
        return true;

    if (stream->failed)
        return false;

    return t7_zone_stream_read(stream, out, size);
}

struct zone_block_t
{
    uint64_t file;
    uint64_t stream;
    uint32_t packed;
    uint32_t unpacked;
};

struct zone_map_t
{
    char          path[ZONE_MAP_PATH];
    zone_block_t* blocks;
    uint32_t      count;
    uint32_t      largest_packed;
    uint32_t      largest_unpacked;
    uint8_t       compression;
    bool          failed;
};

static constexpr int ZONE_MAPS = 4;
static constexpr uint32_t ZONE_MAP_GROW = 512;

static zone_map_t g_zone_maps[ZONE_MAPS] = {};

static bool map_fail(char* error, size_t error_size, const char* path, const char* reason)
{
    if (error && error_size)
        snprintf(error, error_size, "%s: %s", path, reason);

    return false;
}

static bool build_map(zone_map_t* map, const char* path, char* error, size_t error_size)
{
    uint64_t size = 0;

    if (!file_size(path, &size))
        return map_fail(error, error_size, path, "the file cannot be read");

    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (fd < 0)
        return map_fail(error, error_size, path, "the file cannot be opened");

    uint8_t header[ZONE_HEADER_SIZE];
    bool ok = size >= ZONE_HEADER_SIZE && read_at(fd, header, sizeof(header), 0);

    if (!ok || !t7_zone_header_magic(header) || header[HEADER_ENCRYPTED])
    {
        sceKernelClose(fd);
        return map_fail(error, error_size, path, "not a readable TAff0000 fastfile");
    }

    map->compression = header[HEADER_COMPRESSION];

    if (map->compression != COMPRESSION_STORED && map->compression != COMPRESSION_ZLIB && map->compression != COMPRESSION_ZLIB_HIGH)
    {
        sceKernelClose(fd);
        return map_fail(error, error_size, path, "unknown block compression");
    }

    uint32_t capacity = 0;
    uint64_t at = ZONE_HEADER_SIZE;
    uint64_t stream = 0;

    while (at + BLOCK_RECORD <= size)
    {
        uint8_t record[BLOCK_RECORD];

        if (!read_at(fd, record, sizeof(record), at))
        {
            ok = false;
            break;
        }

        const uint32_t compressed = read_u32(record);
        const uint32_t decompressed = read_u32(record + 4);
        const uint32_t aligned = read_u32(record + 8);

        if (!compressed && !decompressed && !aligned)
            break;

        if (!decompressed)
        {
            at = (at + SECTION_SIZE - 1) & ~(SECTION_SIZE - 1);
            continue;
        }

        if (decompressed > BLOCK_MAX || compressed > aligned || at + BLOCK_RECORD + aligned > size)
        {
            ok = false;
            break;
        }

        if (map->count == capacity)
        {
            zone_block_t* const grown = (zone_block_t*)codx_heap_realloc(map->blocks, (size_t)(capacity + ZONE_MAP_GROW) * sizeof(zone_block_t));

            if (!grown)
            {
                ok = false;
                break;
            }

            map->blocks = grown;
            capacity += ZONE_MAP_GROW;
        }

        map->blocks[map->count++] = { at + BLOCK_RECORD, stream, compressed, decompressed };
        map->largest_packed = compressed > map->largest_packed ? compressed : map->largest_packed;
        map->largest_unpacked = decompressed > map->largest_unpacked ? decompressed : map->largest_unpacked;
        stream += decompressed;
        at += BLOCK_RECORD + aligned;
    }

    sceKernelClose(fd);

    if (!ok || !map->count)
        return map_fail(error, error_size, path, "the block records are damaged or could not be read");

    return true;
}

static zone_map_t* zone_map(const char* path, char* error, size_t error_size)
{
    zone_map_t* empty = nullptr;

    for (zone_map_t& map : g_zone_maps)
    {
        if (map.path[0] && !strcmp(map.path, path))
        {
            if (!map.failed)
                return &map;

            map_fail(error, error_size, path, "its block records could not be read earlier");
            return nullptr;
        }

        if (!map.path[0] && !empty)
            empty = &map;
    }

    if (!empty)
    {
        map_fail(error, error_size, path, "too many fastfiles are mapped");
        return nullptr;
    }

    str_copy(empty->path, sizeof(empty->path), path);

    if (!build_map(empty, path, error, error_size))
    {
        codx_free(empty->blocks);
        empty->blocks = nullptr;
        empty->count = 0;
        empty->failed = true;
        return nullptr;
    }

    return empty;
}

static volatile int g_zone_map_lock = 0;

static zone_map_t* zone_map_locked(const char* path, char* error, size_t error_size)
{
    while (__sync_lock_test_and_set(&g_zone_map_lock, 1))
        scePthreadYield();

    zone_map_t* const map = zone_map(path, error, error_size);

    __sync_lock_release(&g_zone_map_lock);

    return map;
}

struct zone_cached_t
{
    uint32_t block;
    uint32_t used;
    uint8_t* data;
};

struct zone_reader_t
{
    const zone_map_t* map;
    int               fd;
    uint8_t*          packed;
    zone_cached_t*    cache;
    int               slots;
    uint32_t          clock;
    char              path[ZONE_MAP_PATH];
};

zone_reader_t* t7_zone_reader_open(const char* path, int cache_blocks, char* error, size_t error_size)
{
    zone_map_t* const map = zone_map_locked(path, error, error_size);

    if (!map)
        return nullptr;

    const int slots = cache_blocks < 1 ? 1 : cache_blocks;
    zone_reader_t* const reader = (zone_reader_t*)codx_calloc(1, sizeof(zone_reader_t));
    zone_cached_t* const cache = (zone_cached_t*)codx_calloc((size_t)slots, sizeof(zone_cached_t));
    uint8_t* const packed = (uint8_t*)codx_malloc(map->largest_packed);
    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (!reader || !cache || !packed || fd < 0)
    {
        map_fail(error, error_size, path, fd < 0 ? "the file cannot be opened" : "out of memory for the block reader");

        if (fd >= 0)
            sceKernelClose(fd);

        codx_free(reader);
        codx_free(cache);
        codx_free(packed);
        return nullptr;
    }

    reader->map = map;
    reader->fd = fd;
    reader->packed = packed;
    reader->cache = cache;
    reader->slots = slots;
    str_copy(reader->path, sizeof(reader->path), path);

    return reader;
}

void t7_zone_reader_close(zone_reader_t* reader)
{
    if (!reader)
        return;

    for (int i = 0; i < reader->slots; ++i)
        codx_free(reader->cache[i].data);

    if (reader->fd >= 0)
        sceKernelClose(reader->fd);

    codx_free(reader->cache);
    codx_free(reader->packed);
    codx_free(reader);
}

static const uint8_t* reader_block(zone_reader_t* reader, uint32_t index, char* error, size_t error_size)
{
    zone_cached_t* victim = &reader->cache[0];

    ++reader->clock;

    for (int i = 0; i < reader->slots; ++i)
    {
        zone_cached_t& slot = reader->cache[i];

        if (slot.data && slot.block == index)
        {
            slot.used = reader->clock;
            return slot.data;
        }

        if (victim->data && (!slot.data || slot.used < victim->used))
            victim = &slot;
    }

    const zone_block_t& block = reader->map->blocks[index];

    if (!victim->data && !(victim->data = (uint8_t*)codx_malloc(reader->map->largest_unpacked)))
    {
        map_fail(error, error_size, reader->path, "out of memory for one block");
        return nullptr;
    }

    victim->used = reader->clock;
    victim->block = UINT32_MAX;

    if (!read_at(reader->fd, reader->packed, block.packed, block.file))
    {
        map_fail(error, error_size, reader->path, "a block could not be read");
        return nullptr;
    }

    if (reader->map->compression == COMPRESSION_STORED)
        memcpy(victim->data, reader->packed, block.unpacked);
    else if (!inflate_block(reader->packed, block.packed, victim->data, block.unpacked))
    {
        map_fail(error, error_size, reader->path, "a block could not be unpacked");
        return nullptr;
    }

    victim->block = index;

    return victim->data;
}

bool t7_zone_reader_read(zone_reader_t* reader, uint64_t offset, size_t size, uint8_t* out, char* error, size_t error_size)
{
    const zone_map_t* const map = reader->map;
    uint32_t low = 0;
    uint32_t high = map->count;

    while (high - low > 1)
    {
        const uint32_t middle = (low + high) / 2;

        if (map->blocks[middle].stream <= offset)
            low = middle;
        else
            high = middle;
    }

    size_t done = 0;

    for (uint32_t b = low; done < size; ++b)
    {
        if (b >= map->count)
            return map_fail(error, error_size, reader->path, "the range runs past the end of the fastfile");

        const zone_block_t& block = map->blocks[b];
        const uint64_t at = offset + done;

        if (at < block.stream || at >= block.stream + block.unpacked)
            return map_fail(error, error_size, reader->path, "the range falls outside the block records");

        const uint8_t* const data = reader_block(reader, b, error, error_size);

        if (!data)
            return false;

        const size_t inside = (size_t)(at - block.stream);
        const size_t take = block.unpacked - inside < size - done ? block.unpacked - inside : size - done;

        memcpy(out + done, data + inside, take);
        done += take;
    }

    return true;
}

bool t7_zone_read_range(const char* path, uint64_t offset, size_t size, uint8_t* out, char* error, size_t error_size)
{
    zone_reader_t* const reader = t7_zone_reader_open(path, 1, error, error_size);

    if (!reader)
        return false;

    const bool ok = t7_zone_reader_read(reader, offset, size, out, error, error_size);

    t7_zone_reader_close(reader);

    return ok;
}

static constexpr size_t INFLATE_INPUT = 256 * 1024;
static constexpr int Z_NO_FLUSH = 0;
static constexpr int Z_OK = 0;

struct zone_inflate_t
{
    z_stream_t stream;
    int        fd;
    uint64_t   file_at;
    uint64_t   file_size;
    uint8_t*   input;
    bool       ended;
    bool       failed;
};

zone_inflate_t* t7_zone_inflate_open(const char* path, uint64_t offset)
{
    uint64_t size = 0;

    if (!file_size(path, &size) || offset >= size)
        return nullptr;

    zone_inflate_t* const z = (zone_inflate_t*)codx_calloc(1, sizeof(zone_inflate_t));
    uint8_t* const input = (uint8_t*)codx_malloc(INFLATE_INPUT);
    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (!z || !input || fd < 0)
    {
        if (fd >= 0)
            sceKernelClose(fd);

        codx_free(z);
        codx_free(input);
        return nullptr;
    }

    z->fd = fd;
    z->file_at = offset;
    z->file_size = size;
    z->input = input;
    z->stream.zalloc = zone_alloc;
    z->stream.zfree = zone_free;

    const uintptr_t base = (uintptr_t)get_base_address();

    if (((inflate_init_t)(base + t7_addr::assets::inflateInit2_))(&z->stream, 0, ZLIB_VERSION, (int)sizeof(z->stream)) != Z_OK)
    {
        sceKernelClose(fd);
        codx_free(input);
        codx_free(z);
        return nullptr;
    }

    return z;
}

size_t t7_zone_inflate_read(zone_inflate_t* z, uint8_t* out, size_t size)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    size_t produced = 0;

    while (produced < size && !z->ended && !z->failed)
    {
        if (!z->stream.avail_in)
        {
            const uint64_t left = z->file_size - z->file_at;
            const size_t want = left < INFLATE_INPUT ? (size_t)left : INFLATE_INPUT;

            if (!want || !read_at(z->fd, z->input, want, z->file_at))
            {
                z->failed = true;
                break;
            }

            z->file_at += want;
            z->stream.next_in = z->input;
            z->stream.avail_in = (uint32_t)want;
        }

        z->stream.next_out = out + produced;
        z->stream.avail_out = (uint32_t)(size - produced);

        const uint32_t before = z->stream.avail_out;
        const int result = ((inflate_t)(base + t7_addr::assets::inflate))(&z->stream, Z_NO_FLUSH);

        produced += before - z->stream.avail_out;

        if (result == Z_STREAM_END)
            z->ended = true;
        else if (result != Z_OK)
            z->failed = true;
    }

    return produced;
}

bool t7_zone_inflate_failed(const zone_inflate_t* z)
{
    return z->failed;
}

void t7_zone_inflate_close(zone_inflate_t* z)
{
    if (!z)
        return;

    ((inflate_end_t)((uintptr_t)get_base_address() + t7_addr::assets::inflateEnd))(&z->stream);
    sceKernelClose(z->fd);
    codx_free(z->input);
    codx_free(z);
}

struct zone_sections_t
{
    int      fd;
    uint64_t file_size;
    uint8_t  compression;
    uint32_t sections;
    uint8_t* packed;
};

zone_sections_t* t7_zone_sections_open(const char* path)
{
    uint64_t size = 0;
    uint8_t header[ZONE_HEADER_SIZE];

    if (!file_size(path, &size) || size < ZONE_HEADER_SIZE)
        return nullptr;

    zone_sections_t* const z = (zone_sections_t*)codx_calloc(1, sizeof(zone_sections_t));
    uint8_t* const packed = (uint8_t*)codx_malloc(SECTION_SIZE);
    const int fd = sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0);

    if (!z || !packed || fd < 0 || !read_at(fd, header, sizeof(header), 0) || header[HEADER_ENCRYPTED] ||
        (header[HEADER_COMPRESSION] != COMPRESSION_STORED && header[HEADER_COMPRESSION] != COMPRESSION_ZLIB && header[HEADER_COMPRESSION] != COMPRESSION_ZLIB_HIGH))
    {
        if (fd >= 0)
            sceKernelClose(fd);

        codx_free(packed);
        codx_free(z);
        return nullptr;
    }

    z->fd = fd;
    z->file_size = size;
    z->compression = header[HEADER_COMPRESSION];
    z->sections = (uint32_t)((size + SECTION_SIZE - 1) / SECTION_SIZE);
    z->packed = packed;

    return z;
}

bool t7_zone_sections_unpack(zone_sections_t* z, uint32_t section, uint8_t** data, size_t* length, bool* last)
{
    *data = nullptr;
    *length = 0;
    *last = section + 1 >= z->sections;

    if (section >= z->sections)
        return false;

    const uint64_t start = section_start(section);
    const uint64_t end = (uint64_t)(section + 1) * SECTION_SIZE < z->file_size ? (uint64_t)(section + 1) * SECTION_SIZE : z->file_size;
    const size_t span = (size_t)(end - start);

    if (!read_at(z->fd, z->packed, span, start))
        return false;

    size_t total = 0;
    size_t pos = 0;

    while (pos + BLOCK_RECORD <= span)
    {
        const uint32_t compressed = read_u32(z->packed + pos);
        const uint32_t decompressed = read_u32(z->packed + pos + 4);
        const uint32_t aligned = read_u32(z->packed + pos + 8);

        if (!compressed && !decompressed && !aligned)
        {
            *last = true;
            break;
        }

        if (!decompressed)
            break;

        if (decompressed > BLOCK_MAX || compressed > aligned || pos + BLOCK_RECORD + aligned > span)
            return false;

        total += decompressed;
        pos += BLOCK_RECORD + aligned;
    }

    if (!total)
        return true;

    uint8_t* const out = (uint8_t*)codx_malloc(total);

    if (!out)
        return false;

    size_t at = 0;

    pos = 0;

    while (at < total)
    {
        const uint32_t compressed = read_u32(z->packed + pos);
        const uint32_t decompressed = read_u32(z->packed + pos + 4);
        const uint32_t aligned = read_u32(z->packed + pos + 8);
        const uint8_t* const block = z->packed + pos + BLOCK_RECORD;

        if (z->compression == COMPRESSION_STORED)
            memcpy(out + at, block, decompressed);
        else if (!inflate_block(block, compressed, out + at, decompressed))
        {
            codx_free(out);
            return false;
        }

        at += decompressed;
        pos += BLOCK_RECORD + aligned;
    }

    *data = out;
    *length = total;

    return true;
}

uint32_t t7_zone_sections_count(const zone_sections_t* z)
{
    return z->sections;
}

void t7_zone_sections_close(zone_sections_t* z)
{
    if (!z)
        return;

    sceKernelClose(z->fd);
    codx_free(z->packed);
    codx_free(z);
}
