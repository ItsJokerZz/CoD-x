#include "includes.hpp"
#include "SHARED/download/internal.hpp"

extern "C" int ioctl(int fd, unsigned long request, ...);
extern "C" int* __error();

using namespace download;

static constexpr int TRIES = 6;
static constexpr int DAMAGED_TRIES = 2;
static constexpr unsigned WAIT_STEP_US = 100 * 1000;
static constexpr int WAIT_STEPS_FIRST = 10;
static constexpr size_t STREAM_BUFFER = 256 * 1024;
static constexpr int STATUS_OK = 200;
static constexpr int STATUS_PART = 206;
static constexpr int FILE_MODE = 0777;
static constexpr uint32_t ERROR_FULL = 0x8002001C;
static constexpr uint32_t ERROR_BIG = 0x8002001B;
static constexpr unsigned long EXTEND_FILE = 0xC02066A1;
static constexpr uint64_t RESERVE_BLOCK = 64 * 1024;
static constexpr uint64_t RESERVE_STEP = 256ull * 1024 * 1024;
static constexpr uint64_t RESERVE_SLOW = 500 * 1000;
static constexpr int ERROR_NOT_SUPPORTED = 25;
static constexpr size_t STAGE_PAGE = 64 * 1024;
static constexpr unsigned STAGE_WAIT_US = 200;
static constexpr int WEB_WORKERS = 6;
static constexpr int SHARE_WORKERS = 3;
static constexpr uint32_t PARTS_MAGIC = 0x54524150;
static constexpr uint32_t WHOLE_FILE = 0xFFFFFFFF;

struct parts_head_t
{
    uint32_t magic;
    uint32_t count;
};

struct piece_t
{
    int      file;
    uint32_t part;
};

struct fetch_t
{
    list_t*            list;
    piece_t*           pieces;
    int                piece_count;
    volatile int       ready;
    const char*        folder;
    counters_t*        counters;
    net_stop_t         stopped;
    volatile int       next;
    volatile int       error;
};

struct worker_t
{
    http_t*  http;
    uint8_t* packed;
    int      fd;
    int      file;
};

static fetch_t g_fetch = {};
static uint8_t g_stage[STAGE_SIZE + STAGE_PAGE];
static volatile int g_stage_taken = 0;

bool download::fetch_ended()
{
    return g_fetch.error || g_fetch.stopped();
}

void download::fetch_fail(download_error error)
{
    __sync_bool_compare_and_swap(&g_fetch.error, 0, (int)error);
}

void download::fetch_add(volatile uint64_t* counter, uint64_t amount)
{
    __sync_fetch_and_add(counter, amount);
}

static bool path_of(const file_t& file, char* out, size_t size)
{
    return snprintf(out, size, "%s/%s", g_fetch.folder, file.name) < (int)size;
}

uint64_t download::file_reserve(int fd, uint64_t size, uint64_t end)
{
    SceKernelStat info;

    if (!is_ps5() || sceKernelFstat(fd, &info) != SCE_OK)
        return size;

    const uint64_t had = (uint64_t)info.st_size;
    uint64_t to = (end + RESERVE_STEP - 1) & ~(RESERVE_STEP - 1);

    if (to >= size)
        to = (size + RESERVE_BLOCK - 1) & ~(RESERVE_BLOCK - 1);

    if (had >= size || had >= to)
        return had;

    int64_t wanted[4] = { (int64_t)to };
    const uint64_t began = sceKernelGetProcessTime();
    const int result = ioctl(fd, EXTEND_FILE, wanted);
    const int code = result ? *__error() : 0;
    const uint64_t took = sceKernelGetProcessTime() - began;

    if (!result && to > size)
        sceKernelFtruncate(fd, (off_t)size);

    if (code && code != ERROR_NOT_SUPPORTED)
        log_warning("download", "%llu MB could not be reserved (error %d)", (unsigned long long)(to >> 20), code);
    else if (took > RESERVE_SLOW)
        log_info("download", "reserving up to %llu MB took %llu ms", (unsigned long long)(to >> 20), (unsigned long long)(took / 1000));

    return code ? size : to;
}

uint8_t* download::stage_take()
{
    while (__sync_lock_test_and_set(&g_stage_taken, 1))
        sceKernelUsleep(STAGE_WAIT_US);

    return (uint8_t*)(((uintptr_t)g_stage + STAGE_PAGE - 1) & ~(uintptr_t)(STAGE_PAGE - 1));
}

void download::stage_drop()
{
    __sync_lock_release(&g_stage_taken);
}

bool download::file_write(int fd, const uint8_t* data, size_t size, uint64_t offset)
{
    while (size)
    {
        const ssize_t wrote = sceKernelPwrite(fd, data, size, (off_t)offset);

        if (wrote <= 0)
        {
            const uint32_t code = (uint32_t)wrote;

            log_warning("download", "writing failed: 0x%08X", code);
            fetch_fail(code == ERROR_FULL ? download_error::Full : code == ERROR_BIG ? download_error::BigFiles : download_error::Write);
            return false;
        }

        data += wrote;
        size -= (size_t)wrote;
        offset += (uint64_t)wrote;
    }

    return true;
}

bool download::file_put(int fd, const uint8_t* data, size_t size, uint64_t offset)
{
    bool wrote = true;

    while (size && wrote)
    {
        const size_t part = size < STAGE_SIZE ? size : STAGE_SIZE;
        uint8_t* const stage = stage_take();

        memcpy(stage, data, part);
        wrote = file_write(fd, stage, part, offset);
        stage_drop();
        data += part;
        size -= part;
        offset += part;
    }

    return wrote;
}

bool download::file_get(int fd, uint8_t* out, size_t size, uint64_t offset)
{
    while (size)
    {
        const ssize_t got = sceKernelPread(fd, out, size, (off_t)offset);

        if (got <= 0)
            return false;

        out += got;
        size -= (size_t)got;
        offset += (uint64_t)got;
    }

    return true;
}

void download::fetch_wait(int tried)
{
    for (int i = 0; i < WAIT_STEPS_FIRST << (tried < 4 ? tried : 4) && !fetch_ended(); ++i)
        sceKernelUsleep(WAIT_STEP_US);
}

static bool open_file(worker_t* worker, int index)
{
    char path[DOWNLOAD_PATH_SIZE];

    if (worker->fd >= 0 && worker->file == index)
        return true;

    if (worker->fd >= 0)
        sceKernelClose(worker->fd);

    worker->fd = path_of(g_fetch.list->files[index], path, sizeof(path)) ? sceKernelOpen(path, SCE_KERNEL_O_RDWR | SCE_KERNEL_O_CREAT, FILE_MODE) : -1;
    worker->file = index;

    if (worker->fd >= 0)
    {
        if (g_fetch.list->files[index].part_count)
            for (uint64_t to = 0, size = g_fetch.list->files[index].size; to < size && !fetch_ended();)
                to = file_reserve(worker->fd, size, to + 1);

        return true;
    }

    log_warning("download", "%s could not be opened: 0x%08X", path, (unsigned)worker->fd);
    fetch_fail(download_error::Write);

    return false;
}

static bool hash_kept(worker_t* worker, const file_t& file, sha1_t* hash, uint64_t* at)
{
    uint64_t length = file.kept < file.size ? file.kept : file.size;

    *at = 0;
    sha1_begin(hash);

    if (!file.hashed)
    {
        *at = length;
        return true;
    }

    while (*at < length && !fetch_ended())
    {
        const size_t part = length - *at < STREAM_BUFFER ? (size_t)(length - *at) : STREAM_BUFFER;

        if (!file_get(worker->fd, worker->packed, part, *at))
            return false;

        sha1_add(hash, worker->packed, part);
        *at += part;
    }

    return true;
}

static void start_over(sha1_t* hash, uint64_t* at)
{
    __sync_fetch_and_sub(&g_fetch.counters->done, *at);
    *at = 0;
    sha1_begin(hash);
}

static bool stream_file(worker_t* worker, const file_t& file, const char* url, sha1_t* hash, uint64_t* at)
{
    const int status = http_get(worker->http, url, *at);

    if (status != STATUS_OK && status != STATUS_PART)
    {
        if (!fetch_ended())
            log_warning("download", "%s answered %d", url, status);

        return false;
    }

    if (status == STATUS_OK && *at)
        start_over(hash, at);

    while (*at < file.size && !fetch_ended())
    {
        const uint64_t left = file.size - *at;
        const int got = http_read(worker->http, worker->packed, left < STREAM_BUFFER ? (size_t)left : STREAM_BUFFER);

        if (got <= 0)
            return false;

        if (!file_put(worker->fd, worker->packed, (size_t)got, *at))
            return false;

        if (file.hashed)
            sha1_add(hash, worker->packed, (size_t)got);

        *at += (uint64_t)got;
        fetch_add(&g_fetch.counters->done, (uint64_t)got);
        fetch_add(&g_fetch.counters->fetched, (uint64_t)got);
        fetch_add(&g_fetch.counters->received, (uint64_t)got);
        fetch_add(&g_fetch.counters->written, (uint64_t)got);
    }

    return *at == file.size;
}

static bool matches(const file_t& file, sha1_t hash)
{
    uint8_t digest[SHA1_SIZE];

    if (!file.hashed)
        return true;

    sha1_end(&hash, digest);

    return !memcmp(digest, file.sha1, SHA1_SIZE);
}

static void take_file(worker_t* worker, int index)
{
    const file_t& file = g_fetch.list->files[index];
    char escaped[HTTP_URL_SIZE];
    char url[HTTP_URL_SIZE];
    sha1_t hash;
    uint64_t at = 0;

    if (file.folder || !open_file(worker, index))
        return;

    if (!http_url_escape(file.name, escaped, sizeof(escaped)) || snprintf(url, sizeof(url), "%s/%s", g_fetch.list->base, escaped) >= (int)sizeof(url))
    {
        fetch_fail(download_error::NotThere);
        return;
    }

    if (!hash_kept(worker, file, &hash, &at))
    {
        at = 0;
        sha1_begin(&hash);
    }

    fetch_add(&g_fetch.counters->done, at);

    download_error last = download_error::NoAnswer;
    uint64_t reached = at;
    int damaged = 0;

    for (int tried = 0; tried < TRIES && !fetch_ended();)
    {
        if (at == file.size || stream_file(worker, file, url, &hash, &at))
        {
            if (matches(file, hash))
                return;

            log_warning("download", "%s arrived damaged, asking again", file.name);
            last = download_error::Damaged;
            start_over(&hash, &at);
            reached = 0;

            if (++damaged > DAMAGED_TRIES)
                break;
        }

        if (fetch_ended())
            return;

        if (at > reached)
            tried = 0;

        reached = at;
        fetch_wait(tried++);
    }

    if (!fetch_ended())
        fetch_fail(last);
}

uint64_t download::part_length(const file_t& file, uint32_t part)
{
    const uint64_t left = file.size - part * PART_SIZE;

    return left < PART_SIZE ? left : PART_SIZE;
}

static bool parts_path(const char* path, char* out, size_t size)
{
    return snprintf(out, size, "%s%s", path, PARTS_EXTENSION) < (int)size;
}

bool download::parts_read(const char* path, file_t* file)
{
    char name[DOWNLOAD_PATH_SIZE + 256];
    size_t size = 0;

    if (!parts_path(path, name, sizeof(name)))
        return false;

    uint8_t* const data = file_read_all(name, sizeof(parts_head_t) + (size_t)(file->size / PART_SIZE) + 2, &size);

    if (!data)
        return false;

    const parts_head_t* const head = (const parts_head_t*)data;
    const uint32_t count = (uint32_t)((file->size + PART_SIZE - 1) / PART_SIZE);

    codx_free(file->parts);
    file->part_count = count;
    file->parts = (uint8_t*)codx_calloc(count + 1, 1);

    if (file->parts && size == sizeof(parts_head_t) + count && head->magic == PARTS_MAGIC && head->count == count)
        memcpy(file->parts, data + sizeof(parts_head_t), count);

    codx_free(data);

    return file->parts != nullptr;
}

static bool parts_begin(file_t& file)
{
    char path[DOWNLOAD_PATH_SIZE];
    char name[DOWNLOAD_PATH_SIZE + 256];

    if (!path_of(file, path, sizeof(path)) || !parts_path(path, name, sizeof(name)))
        return false;

    if (!file.parts)
    {
        file.part_count = (uint32_t)((file.size + PART_SIZE - 1) / PART_SIZE);
        file.parts = (uint8_t*)codx_calloc(file.part_count + 1, 1);

        if (!file.parts)
            return false;

        for (uint32_t part = 0; part < file.part_count; ++part)
            file.parts[part] = part * PART_SIZE + part_length(file, part) <= file.kept;
    }

    const size_t size = sizeof(parts_head_t) + file.part_count;
    uint8_t* const data = (uint8_t*)codx_malloc(size);

    if (!data)
        return false;

    const parts_head_t head = { PARTS_MAGIC, file.part_count };

    memcpy(data, &head, sizeof(head));
    memcpy(data + sizeof(head), file.parts, file.part_count);

    const bool wrote = file_write(name, data, size);

    codx_free(data);
    file.parts_left = (int)file.part_count;

    return wrote;
}

static bool parts_drop(file_t& file)
{
    char path[DOWNLOAD_PATH_SIZE];
    char name[DOWNLOAD_PATH_SIZE + 256];

    codx_free(file.parts);
    file.parts = nullptr;
    file.part_count = 0;

    return path_of(file, path, sizeof(path)) && parts_path(path, name, sizeof(name)) && file_remove(name);
}

static bool part_mark(const file_t& file, uint32_t part)
{
    static constexpr uint8_t DONE = 1;
    char path[DOWNLOAD_PATH_SIZE];
    char name[DOWNLOAD_PATH_SIZE + 256];

    if (!path_of(file, path, sizeof(path)) || !parts_path(path, name, sizeof(name)))
        return false;

    const int fd = sceKernelOpen(name, SCE_KERNEL_O_WRONLY, FILE_MODE);

    if (fd < 0)
        return false;

    const bool wrote = file_put(fd, &DONE, sizeof(DONE), sizeof(parts_head_t) + part);

    sceKernelClose(fd);

    return wrote;
}

static bool url_of(const file_t& file, char* out, size_t size)
{
    char escaped[HTTP_URL_SIZE];

    return http_url_escape(file.name, escaped, sizeof(escaped)) && snprintf(out, size, "%s/%s", g_fetch.list->base, escaped) < (int)size;
}

static bool whole_matches(worker_t* worker, const file_t& file)
{
    sha1_t hash;

    sha1_begin(&hash);

    if (!file.hashed)
        return true;

    for (uint64_t at = 0; at < file.size && !fetch_ended();)
    {
        const size_t part = file.size - at < STREAM_BUFFER ? (size_t)(file.size - at) : STREAM_BUFFER;

        if (!file_get(worker->fd, worker->packed, part, at))
            return false;

        sha1_add(&hash, worker->packed, part);
        at += part;
    }

    return fetch_ended() || matches(file, hash);
}

static void part_done(worker_t* worker, file_t& file)
{
    if (__sync_sub_and_fetch(&file.parts_left, 1) != 0)
        return;

    if (!whole_matches(worker, file))
    {
        log_warning("download", "%s arrived damaged", file.name);
        fetch_fail(download_error::Damaged);
        return;
    }

    if (!fetch_ended())
        parts_drop(file);
}

static bool stream_part(worker_t* worker, const char* url, uint64_t end, uint64_t* at)
{
    const int status = http_get(worker->http, url, *at, end - 1);

    if (status != STATUS_PART)
    {
        if (!fetch_ended())
            log_warning("download", "%s answered %d for a part", url, status);

        return false;
    }

    while (*at < end && !fetch_ended())
    {
        const uint64_t left = end - *at;
        const int got = http_read(worker->http, worker->packed, left < STREAM_BUFFER ? (size_t)left : STREAM_BUFFER);

        if (got <= 0 || !file_put(worker->fd, worker->packed, (size_t)got, *at))
            return false;

        *at += (uint64_t)got;
        fetch_add(&g_fetch.counters->done, (uint64_t)got);
        fetch_add(&g_fetch.counters->fetched, (uint64_t)got);
        fetch_add(&g_fetch.counters->received, (uint64_t)got);
        fetch_add(&g_fetch.counters->written, (uint64_t)got);
    }

    return *at == end;
}

static void take_part(worker_t* worker, const piece_t& piece)
{
    file_t& file = g_fetch.list->files[piece.file];
    const uint64_t length = part_length(file, piece.part);
    const uint64_t end = piece.part * PART_SIZE + length;
    uint64_t at = end - length;
    char url[HTTP_URL_SIZE];

    if (!open_file(worker, piece.file))
        return;

    if (file.parts[piece.part])
    {
        fetch_add(&g_fetch.counters->done, length);
        part_done(worker, file);
        return;
    }

    if (!url_of(file, url, sizeof(url)))
    {
        fetch_fail(download_error::NotThere);
        return;
    }

    uint64_t reached = at;

    for (int tried = 0; tried < TRIES && !fetch_ended();)
    {
        if (stream_part(worker, url, end, &at))
        {
            if (!part_mark(file, piece.part))
            {
                fetch_fail(download_error::Write);
                return;
            }

            file.parts[piece.part] = 1;
            part_done(worker, file);
            return;
        }

        if (at > reached)
            tried = 0;

        reached = at;
        fetch_wait(tried++);
    }

    if (!fetch_ended())
        fetch_fail(download_error::NoAnswer);
}

static bool splits(const file_t& file)
{
    return !file.folder && file.size >= SPLIT_MIN;
}

static bool server_splits()
{
    const list_t& list = *g_fetch.list;
    bool split = false;

    if (list.kind != kind_t::Web)
        return false;

    for (int i = 0; i < list.file_count; ++i)
    {
        char url[HTTP_URL_SIZE];

        if (!splits(list.files[i]) || !url_of(list.files[i], url, sizeof(url)))
            continue;

        http_t* const http = http_create(fetch_ended);

        split = http && http_get(http, url, 1, 1) == STATUS_PART && http->total == 1;
        http_free(http);
        break;
    }

    return split;
}

static download_error make_pieces()
{
    list_t& list = *g_fetch.list;
    const bool split = server_splits();
    int count = 0;

    for (int i = 0; i < list.file_count; ++i)
    {
        file_t& file = list.files[i];

        if (split && splits(file))
        {
            if (!parts_begin(file))
                return download_error::Write;

            count += (int)file.part_count;
            continue;
        }

        if (file.parts)
        {
            parts_drop(file);
            file.kept = 0;
        }

        ++count;
    }

    g_fetch.pieces = (piece_t*)codx_malloc(sizeof(piece_t) * (size_t)(count + 1));

    if (!g_fetch.pieces)
        return download_error::Memory;

    for (int i = 0; i < list.file_count; ++i)
    {
        const uint32_t parts = list.files[i].part_count;

        for (uint32_t part = 0; part < (parts ? parts : 1); ++part)
            g_fetch.pieces[g_fetch.piece_count++] = { i, parts ? part : WHOLE_FILE };
    }

    return download_error::None;
}

static void* worker_thread(void*)
{
    worker_t worker = {};

    worker.fd = -1;
    worker.http = http_create(fetch_ended);
    worker.packed = (uint8_t*)codx_malloc(STREAM_BUFFER);

    if (worker.http && worker.packed)
    {
        __sync_fetch_and_add(&g_fetch.ready, 1);

        while (!fetch_ended())
        {
            const int index = __sync_fetch_and_add(&g_fetch.next, 1);

            if (index >= g_fetch.piece_count)
                break;

            if (g_fetch.pieces[index].part == WHOLE_FILE)
                take_file(&worker, g_fetch.pieces[index].file);
            else
                take_part(&worker, g_fetch.pieces[index]);
        }
    }

    if (worker.fd >= 0)
        sceKernelClose(worker.fd);

    codx_free(worker.packed);
    http_free(worker.http);

    return nullptr;
}

static bool fetch_files(const list_t& list)
{
    ScePthread threads[WEB_WORKERS];
    const int workers = list.kind == kind_t::Web ? WEB_WORKERS : SHARE_WORKERS;
    int started = 0;

    for (int i = 0; i < workers; ++i)
        if (begin_thread(&threads[started], worker_thread, "codx_download", started + 1))
            ++started;

    for (int i = 0; i < started; ++i)
        scePthreadJoin(threads[i], nullptr);

    return g_fetch.ready > 0;
}

download_error download::fetch_all(list_t& list, const char* folder, counters_t* counters, net_stop_t stopped)
{
    memset(&g_fetch, 0, sizeof(g_fetch));
    g_fetch.list = &list;
    g_fetch.folder = folder;
    g_fetch.counters = counters;
    g_fetch.stopped = stopped;

    bool worked = false;

    if (list.kind == kind_t::Steam)
    {
        worked = fetch_chunks(list, folder, counters);
    }
    else
    {
        const download_error error = make_pieces();

        worked = error == download_error::None && fetch_files(list);
        codx_free(g_fetch.pieces);
        g_fetch.pieces = nullptr;

        if (error != download_error::None)
            return error;
    }

    if (stopped())
        return download_error::Cancelled;

    if (g_fetch.error)
        return (download_error)g_fetch.error;

    return worked ? download_error::None : download_error::Memory;
}
