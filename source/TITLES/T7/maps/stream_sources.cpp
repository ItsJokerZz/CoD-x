#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/stream_internal.hpp"

using namespace t7_stream;

bool t7_stream::read_fd(void* context, uint64_t offset, void* buffer, size_t size)
{
    const int fd = (int)(intptr_t)context;
    size_t done = 0;

    while (done < size)
    {
        const ssize_t got = sceKernelPread(fd, (uint8_t*)buffer + done, size - done, (off_t)(offset + done));

        if (got <= 0)
            return false;

        done += (size_t)got;
    }

    return true;
}

static constexpr uint64_t READ_WINDOW = 0x8000;
static constexpr uint64_t READ_CHUNK = 0x100000;
static constexpr uint64_t READ_GAP = READ_CHUNK;
static constexpr uint64_t VIRTUAL_DATA = READ_CHUNK;
static constexpr uint64_t VIRTUAL_ALIGN = 0x8000;
static constexpr uintptr_t XPAK_FILE_SIZE_AT = 0x10;
static constexpr uintptr_t XPAK_SECTIONS_AT = 0x18;
static constexpr uintptr_t XPAK_SECTION_BYTES = 24;
static constexpr int XPAK_SECTION_FIELDS = 3;
static constexpr int XPAK_SECTION_DATA = 0;
static constexpr int XPAK_SECTION_HASHES = 1;
static constexpr int XPAK_SECTION_KEYS = 2;
static constexpr int XPAK_SECTION_INDEX = 3;
static constexpr size_t HASH_ENTRY_BYTES = 24;
static constexpr uintptr_t BLOCK_COMMANDS = 8;
static constexpr uint32_t COMMAND_LENGTH_MASK = 0xFFFFFF;
static constexpr int COMMAND_TYPE_SHIFT = 24;
static constexpr uint8_t COMMAND_TYPE_MAX = 4;
static constexpr uint32_t PRINT_REJECTED = 8;
static constexpr uintptr_t FILE_ENTRY_SIZE = 344;
static constexpr uintptr_t FILE_ENTRY_FIOS = 256;
static constexpr uintptr_t FILE_ENTRY_USED = 260;
static constexpr uint64_t FIOS_ERROR_EOF = 0x80820010;
static constexpr uint64_t FILE_HIT_READ = 1;
static constexpr int ACTUAL_OVERRIDES = 16;
static constexpr int FILE_HANDLES = 128;
static constexpr int PATH_TAIL_COMPONENTS = 2;
static constexpr uint64_t FIOS_EVENT_COMPLETE = 1;
static constexpr uint64_t FIOS_EVENT_DELETE = 2;
static constexpr int FIOS_UNTRIED = 0;
static constexpr int FIOS_OPEN = 1;
static constexpr int FIOS_FAILED = 2;
static constexpr int FIOS_BUSY = 3;
static constexpr size_t FIOS_ATTR_SIZE = 64;
static constexpr uintptr_t FIOS_ATTR_CALLBACK = 8;
static constexpr uintptr_t FIOS_ATTR_CONTEXT = 16;

using fios_open_t = int32_t (*)(const void* attr, int32_t* handle, const char* path, const void* params);
using fios_close_t = int32_t (*)(const void* attr, int32_t handle);
using fios_callback_t = int32_t (*)(void* context, uint64_t op, uint64_t event, uint64_t error);

struct source_t
{
    char      name[NAME_SIZE];
    char      path[PATH_SIZE];
    xpak_t    xpak;
    bool      ready;
    uint64_t* rejected;
    uint32_t  rejected_count;
    uint8_t   header[XPAK_HEADER_SIZE];
    int32_t   fios;
    int       fios_state;
    int       fios_reads;
    uint64_t  fios_used;
    int       fd;
    uint64_t  base;
    uint64_t  span;
};

struct virtual_t
{
    uint8_t  header[XPAK_HEADER_SIZE];
    uint8_t* hashes;
    uint64_t count;
    uint64_t hash_at;
    uint64_t end;
    int      sources;
    uint32_t rejected;
    bool     built;
};

struct fios_source_wrap_t
{
    fios_callback_t callback;
    void*           context;
    source_t*       source;
    uint8_t         attr[FIOS_ATTR_SIZE];
};

static constexpr int SOURCE_FIOS_MAX = 8;

struct fios_wrap_t
{
    fios_callback_t callback;
    void*           context;
    uint8_t*        buffer;
    uint64_t        offset;
    uint64_t        size;
    uint8_t*        staged;
    bool            completed;
    uint8_t         attr[FIOS_ATTR_SIZE];
};

static source_t g_sources[SOURCES_MAX] = {};
static int g_source_fios_open = 0;
static uint64_t g_source_fios_tick = 0;
volatile int t7_stream::g_source_count = 0;
static volatile int g_source_lock = 0;
static uint32_t g_rejected_printed = 0;
static virtual_t g_virtual = {};
static volatile uint32_t g_rejected_total = 0;
static void* sceFiosFHPread_s = nullptr;
volatile bool t7_stream::g_level_loading = false;
static void* sceFiosOpGetActualCount_s = nullptr;
static volatile uint64_t g_actual_op[ACTUAL_OVERRIDES] = {};
static volatile uint64_t g_actual_size[ACTUAL_OVERRIDES] = {};

struct file_read_wrap_t
{
    fios_callback_t callback;
    void*           context;
    uint8_t*        buffer;
    uint8_t*        kept;
    uint64_t        id;
    uint64_t        pos;
    uint64_t        size;
    bool            hit;
    bool            completed;
    uint8_t         scratch[16];
    uint8_t         attr[FIOS_ATTR_SIZE];
};

static const char* game_file_path(int32_t fios)
{
    const uintptr_t table = base_address() + t7_addr::stream::fileTable;

    for (int i = 0; i < FILE_HANDLES; ++i)
    {
        const uintptr_t entry = table + FILE_ENTRY_SIZE * (uintptr_t)i;

        if (*(const uint8_t*)(entry + FILE_ENTRY_USED) && *(const int32_t*)(entry + FILE_ENTRY_FIOS) == fios && *(const char*)entry &&
            strnlen((const char*)entry, FILE_ENTRY_FIOS) < FILE_ENTRY_FIOS)
            return (const char*)entry;
    }

    return nullptr;
}

static int actual_override(uint64_t op, uint64_t size)
{
    for (int i = 0; i < ACTUAL_OVERRIDES; ++i)
        if (__sync_bool_compare_and_swap(&g_actual_op[i], 0, (op & 0xffffffffull) + 1))
        {
            g_actual_size[i] = size;
            return i;
        }

    return -1;
}

static uint64_t sceFiosOpGetActualCount_d(HOOK_ARGS)
{
    const uint64_t key = (a1 & 0xffffffffull) + 1;

    for (int i = 0; i < ACTUAL_OVERRIDES; ++i)
        if (g_actual_op[i] == key)
            return g_actual_size[i];

    return ((hook_passthrough_t)sceFiosOpGetActualCount_s)(HOOK_FORWARD);
}

static int32_t file_read_done(void* context, uint64_t op, uint64_t event, uint64_t error)
{
    file_read_wrap_t* const wrap = (file_read_wrap_t*)context;
    int overridden = -1;

    if (event == FIOS_EVENT_COMPLETE && !wrap->completed)
    {
        wrap->completed = true;

        if (wrap->hit)
        {
            error = 0;
            overridden = actual_override(op, wrap->size);
        }
        else if (wrap->kept)
        {
            uint64_t actual = 0;

            if (!error || error == FIOS_ERROR_EOF)
            {
                actual = (uint64_t)((int64_t (*)(int32_t))sceFiosOpGetActualCount_s)((int32_t)op);

                memcpy(wrap->buffer, wrap->kept, (size_t)(actual < wrap->size ? actual : wrap->size));
            }

            t7_filecache_end(wrap->id, wrap->pos, wrap->size, !error && actual == wrap->size);
            wrap->kept = nullptr;
        }
    }

    const int32_t result = wrap->callback(wrap->context, op, event, error);

    if (overridden >= 0)
        g_actual_op[overridden] = 0;

    if (event == FIOS_EVENT_DELETE)
    {
        if (wrap->kept)
            t7_filecache_end(wrap->id, wrap->pos, wrap->size, false);

        codx_free(wrap);
    }

    return result;
}

static void source_lock()
{
    while (__sync_lock_test_and_set(&g_source_lock, 1))
        sceKernelUsleep(100);
}

static void source_unlock()
{
    __sync_lock_release(&g_source_lock);
}

void t7_stream::load_sources()
{
    const int listed = t7_usermaps_pc_sources();

    if (g_source_count >= listed || g_source_count >= SOURCES_MAX)
        return;

    source_lock();

    for (int i = g_source_count; i < listed && i < SOURCES_MAX; ++i)
    {
        const char* path = nullptr;
        const char* const name = t7_usermaps_pc_source(i, &path);
        source_t& s = g_sources[i];
        char error[XPAK_ERROR_SIZE] = "";
        const int fd = name && path ? sceKernelOpen(path, SCE_KERNEL_O_RDONLY, 0) : -1;

        str_copy(s.name, sizeof(s.name), name ? name : "");
        str_copy(s.path, sizeof(s.path), path ? path : "");
        s.fios = -1;
        s.fios_state = FIOS_UNTRIED;
        s.fd = -1;
        s.ready = fd >= 0 && read_fd((void*)(intptr_t)fd, 0, s.header, sizeof(s.header)) &&
                  t7_xpak_open(&s.xpak, read_fd, (void*)(intptr_t)fd, error, sizeof(error));
        s.xpak.read = nullptr;
        s.xpak.context = nullptr;

        if (fd >= 0)
            sceKernelClose(fd);

        if (!s.ready)
            log_warning("maps", "Couldn't read %s: %s", s.path, fd < 0 ? "open failed" : error);

        __sync_synchronize();
        g_source_count = i + 1;
    }

    source_unlock();
}

int t7_stream::source_named(const char* leaf)
{
    return strcasecmp(leaf, SOURCE_SLOT) ? -1 : 0;
}

void t7_stream::open_sources(bool* open)
{
    const bool slot_open = xpak_is_open(SOURCE_SLOT);

    for (int i = 0; i < SOURCES_MAX; ++i)
        open[i] = slot_open && i < g_source_count && g_sources[i].ready;
}

static bool is_rejected(const source_t& s, uint64_t key)
{
    uint32_t low = 0;
    uint32_t high = s.rejected_count;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (s.rejected[middle] == key)
            return true;

        if (s.rejected[middle] < key)
            low = middle + 1;
        else
            high = middle;
    }

    return false;
}

static void reject(source_t& s, uint64_t key)
{
    source_lock();

    uint64_t* const grown = (uint64_t*)codx_heap_realloc(s.rejected, sizeof(uint64_t) * (s.rejected_count + 1));

    if (grown)
    {
        uint32_t at = s.rejected_count;

        while (at && grown[at - 1] > key)
        {
            grown[at] = grown[at - 1];
            --at;
        }

        grown[at] = key;
        s.rejected = grown;
        __sync_synchronize();
        ++s.rejected_count;
        __sync_fetch_and_add(&g_rejected_total, 1);
    }

    source_unlock();
}

int t7_stream::source_of(uint64_t key, const bool* open)
{
    xpak_entry_t entry;

    for (int i = 0; i < g_source_count; ++i)
        if (g_sources[i].ready && (!open || open[i]) && t7_xpak_find(&g_sources[i].xpak, key, &entry) && !is_rejected(g_sources[i], key))
            return i;

    return -1;
}

static bool block_header_at(int fd, uint64_t at, uint64_t end)
{
    uint8_t header[XPAK_BLOCK_HEADER_SIZE];

    if (!read_fd((void*)(intptr_t)fd, at, header, sizeof(header)))
        return false;

    const uint32_t count = *(const uint32_t*)header;

    if (!count || count > XPAK_MAX_COMMANDS)
        return false;

    uint64_t total = XPAK_BLOCK_HEADER_SIZE;

    for (uint32_t c = 0; c < count; ++c)
    {
        const uint32_t command = *(const uint32_t*)(header + BLOCK_COMMANDS + sizeof(uint32_t) * c);
        const uint8_t type = (uint8_t)(command >> COMMAND_TYPE_SHIFT);

        if (type > COMMAND_TYPE_MAX && type != XPAK_COMMAND_SKIP)
            return false;

        total += command & COMMAND_LENGTH_MASK;
    }

    return at + total <= end;
}

static bool engine_readable(const source_t& s, int* fd, const xpak_entry_t& entry)
{
    const uint64_t at = s.xpak.data.offset + entry.offset;
    const uint64_t start = at & ~(READ_WINDOW - 1);
    const uint64_t end = at + entry.size;

    if (end - start <= READ_CHUNK)
        return true;

    if (*fd < 0)
        *fd = sceKernelOpen(s.path, SCE_KERNEL_O_RDONLY, 0);

    if (*fd < 0)
        return false;

    for (uint64_t boundary = start + READ_CHUNK; boundary < end; boundary += READ_CHUNK)
        if (!block_header_at(*fd, boundary, end))
            return false;

    return true;
}

int t7_stream::usable_source(uint64_t key, int* fds)
{
    for (;;)
    {
        const int source = source_of(key, nullptr);

        if (source < 0)
            return -1;

        source_t& s = g_sources[source];
        xpak_entry_t entry;

        t7_xpak_find(&s.xpak, key, &entry);

        if (engine_readable(s, &fds[source], entry))
            return source;

        reject(s, key);

        if (g_rejected_printed++ < PRINT_REJECTED)
            log_strict("maps", "%s: item %016llx can't be read in 1 MB pieces, not used", s.name, (unsigned long long)key);
    }
}

int t7_stream::free_slots()
{
    int free = 0;

    for (int slot = 0; slot < SLOT_COUNT; ++slot)
        if ((int32_t)d(base_address() + t7_addr::stream::xpakSlots + SLOT_SIZE * (uintptr_t)slot + SLOT_REFS) <= 0)
            ++free;

    return free;
}

static void put64(uint8_t* at, uint64_t value)
{
    memcpy(at, &value, sizeof(value));
}

static void build_virtual()
{
    source_lock();

    if (g_virtual.built && g_virtual.sources == g_source_count && g_virtual.rejected == g_rejected_total)
    {
        source_unlock();
        return;
    }

    uint64_t total = 0;
    int first = -1;

    for (int i = 0; i < g_source_count; ++i)
        if (g_sources[i].ready)
        {
            total += g_sources[i].xpak.entry_count;

            if (first < 0)
                first = i;
        }

    uint8_t* const hashes = (uint8_t*)codx_heap_alloc(total ? total * HASH_ENTRY_BYTES : 1);

    if (!hashes || first < 0)
    {
        codx_free(hashes);
        source_unlock();
        return;
    }

    uint64_t cursor = VIRTUAL_DATA;
    uint64_t count = 0;

    for (int i = 0; i < g_source_count; ++i)
    {
        source_t& s = g_sources[i];

        if (!s.ready)
            continue;

        s.base = cursor;
        s.span = (((s.xpak.file_size + READ_CHUNK - 1) & ~(READ_CHUNK - 1)) + READ_GAP);
        cursor += s.span;

        for (size_t e = 0; e < s.xpak.entry_count; ++e)
        {
            const xpak_entry_t& entry = s.xpak.entries[e];

            if (is_rejected(s, entry.key) || source_of(entry.key, nullptr) != i)
                continue;

            uint8_t* const row = hashes + count * HASH_ENTRY_BYTES;

            put64(row, entry.key);
            put64(row + sizeof(uint64_t), s.base + s.xpak.data.offset + entry.offset - VIRTUAL_DATA);
            put64(row + 2 * sizeof(uint64_t), entry.size);
            ++count;
        }
    }

    qsort(hashes, count, HASH_ENTRY_BYTES, compare_u64);

    const uint64_t hash_at = cursor;
    const uint64_t hash_bytes = count * HASH_ENTRY_BYTES;
    const uint64_t index_at = (hash_at + hash_bytes + VIRTUAL_ALIGN - 1) & ~(VIRTUAL_ALIGN - 1);
    const uint64_t end = index_at + VIRTUAL_ALIGN;
    uint64_t sections[XPAK_SECTION_INDEX + 1][XPAK_SECTION_FIELDS] = {};

    sections[XPAK_SECTION_DATA][0] = count;
    sections[XPAK_SECTION_DATA][1] = VIRTUAL_DATA;
    sections[XPAK_SECTION_DATA][2] = hash_at - VIRTUAL_DATA;
    sections[XPAK_SECTION_HASHES][0] = count;
    sections[XPAK_SECTION_HASHES][1] = hash_at;
    sections[XPAK_SECTION_HASHES][2] = hash_bytes;
    sections[XPAK_SECTION_KEYS][1] = index_at;
    sections[XPAK_SECTION_INDEX][1] = index_at;

    memcpy(g_virtual.header, g_sources[first].header, sizeof(g_virtual.header));
    put64(g_virtual.header + XPAK_FILE_SIZE_AT, end);

    for (int section = XPAK_SECTION_DATA; section <= XPAK_SECTION_INDEX; ++section)
        for (int field = 0; field < XPAK_SECTION_FIELDS; ++field)
            put64(g_virtual.header + XPAK_SECTIONS_AT + XPAK_SECTION_BYTES * (uintptr_t)section + sizeof(uint64_t) * (uintptr_t)field, sections[section][field]);

    g_virtual.hashes = hashes;
    g_virtual.count = count;
    g_virtual.hash_at = hash_at;
    g_virtual.end = end;
    g_virtual.sources = g_source_count;
    g_virtual.rejected = g_rejected_total;
    __sync_synchronize();
    g_virtual.built = true;

    source_unlock();
}

static void virtual_fill(uint8_t* buffer, uint64_t offset, uint64_t size)
{
    memset(buffer, 0, (size_t)size);

    if (offset < XPAK_HEADER_SIZE)
    {
        const uint64_t take = XPAK_HEADER_SIZE - offset < size ? XPAK_HEADER_SIZE - offset : size;

        memcpy(buffer, g_virtual.header + offset, (size_t)take);
    }

    const uint64_t hash_end = g_virtual.hash_at + g_virtual.count * HASH_ENTRY_BYTES;
    const uint64_t from = offset > g_virtual.hash_at ? offset : g_virtual.hash_at;
    const uint64_t to = offset + size < hash_end ? offset + size : hash_end;

    if (g_virtual.hashes && from < to)
        memcpy(buffer + (from - offset), g_virtual.hashes + (from - g_virtual.hash_at), (size_t)(to - from));
}

static int32_t virtual_done(void* context, uint64_t op, uint64_t event, uint64_t error)
{
    fios_wrap_t* const wrap = (fios_wrap_t*)context;

    if (event == FIOS_EVENT_COMPLETE && !wrap->completed)
    {
        wrap->completed = true;

        if (!error)
        {
            if (wrap->staged)
                memcpy(wrap->buffer, wrap->staged, (size_t)wrap->size);
            else
                virtual_fill(wrap->buffer, wrap->offset, wrap->size);
        }

        codx_free(wrap->staged);
        wrap->staged = nullptr;
    }

    const int32_t result = wrap->callback(wrap->context, op, event, error);

    if (event == FIOS_EVENT_DELETE)
    {
        codx_free(wrap->staged);
        codx_free(wrap);
    }

    return result;
}

static bool source_fios_take(source_t& s)
{
    source_t* victim = nullptr;
    int32_t victim_fios = -1;

    source_lock();

    if (s.fios_state == FIOS_OPEN)
    {
        __sync_fetch_and_add(&s.fios_reads, 1);
        s.fios_used = ++g_source_fios_tick;
        source_unlock();
        return true;
    }

    if (s.fios_state != FIOS_UNTRIED)
    {
        source_unlock();
        return false;
    }

    if (g_source_fios_open >= SOURCE_FIOS_MAX)
    {
        for (int i = 0; i < g_source_count; ++i)
        {
            source_t& other = g_sources[i];

            if (other.fios_state == FIOS_OPEN && !__sync_fetch_and_add(&other.fios_reads, 0) && (!victim || other.fios_used < victim->fios_used))
                victim = &other;
        }

        if (!victim)
        {
            source_unlock();
            return false;
        }

        victim->fios_state = FIOS_BUSY;
        victim_fios = victim->fios;
        --g_source_fios_open;
    }

    s.fios_state = FIOS_BUSY;
    ++g_source_fios_open;
    source_unlock();

    if (victim)
    {
        const fios_close_t fios_close = (fios_close_t)(base_address() + t7_addr::stream::sceFiosFHCloseSyncStub);

        fios_close(nullptr, victim_fios);
        source_lock();
        victim->fios = -1;
        victim->fios_state = FIOS_UNTRIED;
        source_unlock();
    }

    const fios_open_t fios_open = (fios_open_t)(base_address() + t7_addr::stream::sceFiosFHOpenSyncStub);
    int32_t opened = -1;
    const bool ok = fios_open(nullptr, &opened, s.path, nullptr) == 0;

    source_lock();

    if (ok)
    {
        s.fios = opened;
        __sync_fetch_and_add(&s.fios_reads, 1);
        s.fios_used = ++g_source_fios_tick;
        s.fios_state = FIOS_OPEN;
    }
    else
    {
        s.fios_state = FIOS_FAILED;
        --g_source_fios_open;
    }

    source_unlock();

    if (!ok)
        log_strict("maps", "The game couldn't open %s, CoD-x reads it instead", s.path);

    return ok;
}

static int32_t source_read_done(void* context, uint64_t op, uint64_t event, uint64_t error)
{
    fios_source_wrap_t* const wrap = (fios_source_wrap_t*)context;

    const int32_t result = wrap->callback(wrap->context, op, event, error);

    if (event == FIOS_EVENT_DELETE)
    {
        __sync_fetch_and_sub(&wrap->source->fios_reads, 1);
        codx_free(wrap);
    }

    return result;
}

static uint8_t* source_staged(source_t& s, uint64_t offset, uint64_t size)
{
    if (s.fd < 0)
    {
        source_lock();

        if (s.fd < 0)
            s.fd = sceKernelOpen(s.path, SCE_KERNEL_O_RDONLY, 0);

        source_unlock();
    }

    uint8_t* const staged = (uint8_t*)codx_heap_calloc(1, (size_t)size);

    if (!staged || s.fd < 0)
    {
        codx_free(staged);
        return nullptr;
    }

    size_t done = 0;

    while (done < size)
    {
        const ssize_t got = sceKernelPread(s.fd, staged + done, (size_t)size - done, (off_t)(offset + done));

        if (got <= 0)
            break;

        done += (size_t)got;
    }

    return staged;
}

static const char* path_tail(const char* path, int components)
{
    const char* tail = path + strlen(path);

    while (tail > path && components)
    {
        --tail;

        if (*tail == '/' || *tail == '\\')
            --components;
    }

    return components ? path : tail + 1;
}

static bool virtual_handle(int32_t* fios)
{
    static const char* backing = nullptr;
    const int handle = t7_usermaps_pc_sources_handle();

    if (handle < 0 || handle >= FILE_HANDLES)
        return false;

    if (!backing)
    {
        char file[NAME_SIZE];

        snprintf(file, sizeof(file), "%s.xpak", SOURCE_SLOT);
        backing = t7_usermaps_file_path(file);
    }

    const uintptr_t entry = base_address() + t7_addr::stream::fileTable + FILE_ENTRY_SIZE * (uintptr_t)handle;

    if (!backing || strnlen((const char*)entry, FILE_ENTRY_FIOS) >= FILE_ENTRY_FIOS ||
        strcasecmp(path_tail((const char*)entry, PATH_TAIL_COMPONENTS), path_tail(backing, PATH_TAIL_COMPONENTS)))
        return false;

    *fios = *(const int32_t*)(entry + FILE_ENTRY_FIOS);
    return true;
}

static bool file_never_changes(const char* path)
{
    static const char* const written[] = { "/data", "/savedata", "/download", "/temp", "/user", "/system_data", "/hostapp" };

    for (const char* prefix : written)
        if (!strncasecmp(path, prefix, strlen(prefix)))
            return false;

    return true;
}

static uint64_t sceFiosFHPread_d(HOOK_ARGS)
{
    const uint8_t* const attr = (const uint8_t*)a1;
    const int32_t handle = (int32_t)a2;
    const uint64_t size = a4;
    const uint64_t offset = a5;
    int32_t fios = 0;

    if (!g_source_count || !attr || !virtual_handle(&fios) || handle != fios)
    {
        const fios_callback_t game_callback = attr ? *(const fios_callback_t*)(attr + FIOS_ATTR_CALLBACK) : nullptr;
        const char* path = game_callback && size && a3 && t7_filecache_ready() ? game_file_path(handle) : nullptr;

        if (path && !file_never_changes(path))
            path = nullptr;

        file_read_wrap_t* const wrap = path ? (file_read_wrap_t*)codx_heap_alloc(sizeof(file_read_wrap_t)) : nullptr;

        if (!wrap)
            return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);

        memset(wrap, 0, sizeof(*wrap));
        memcpy(wrap->attr, attr, sizeof(wrap->attr));
        wrap->callback = game_callback;
        wrap->context = *(void* const*)(attr + FIOS_ATTR_CONTEXT);
        wrap->buffer = (uint8_t*)a3;
        wrap->size = size;
        wrap->id = t7_filecache_id(path, offset, size);
        wrap->hit = t7_filecache_copy(wrap->id, wrap->buffer, size);

        if (wrap->hit)
        {
            a3 = (uint64_t)wrap->scratch;
            a4 = FILE_HIT_READ;
        }
        else
        {
            wrap->kept = g_level_loading ? t7_filecache_begin(size, &wrap->pos) : nullptr;

            if (wrap->kept)
                a3 = (uint64_t)wrap->kept;
        }

        if (!wrap->hit && !wrap->kept)
        {
            codx_free(wrap);
            return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);
        }

        *(fios_callback_t*)(wrap->attr + FIOS_ATTR_CALLBACK) = file_read_done;
        *(void**)(wrap->attr + FIOS_ATTR_CONTEXT) = wrap;
        a1 = (uint64_t)wrap->attr;

        return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);
    }

    if (offset == 0 || !g_virtual.built)
        build_virtual();

    source_t* region = nullptr;

    if (offset >= VIRTUAL_DATA && offset < g_virtual.hash_at)
        for (int i = 0; i < g_source_count && !region; ++i)
            if (g_sources[i].ready && g_sources[i].span && offset >= g_sources[i].base && offset < g_sources[i].base + g_sources[i].span)
                region = &g_sources[i];

    const fios_callback_t callback = *(const fios_callback_t*)(attr + FIOS_ATTR_CALLBACK);

    if (region && callback)
    {
        fios_source_wrap_t* const read = (fios_source_wrap_t*)codx_heap_alloc(sizeof(fios_source_wrap_t));

        if (read && source_fios_take(*region))
        {
            memcpy(read->attr, attr, sizeof(read->attr));
            read->callback = callback;
            read->context = *(void* const*)(attr + FIOS_ATTR_CONTEXT);
            read->source = region;
            *(fios_callback_t*)(read->attr + FIOS_ATTR_CALLBACK) = source_read_done;
            *(void**)(read->attr + FIOS_ATTR_CONTEXT) = read;
            a1 = (uint64_t)read->attr;
            a2 = (uint64_t)(int64_t)region->fios;
            a5 = offset - region->base;
            return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);
        }

        codx_free(read);
    }

    fios_wrap_t* const wrap = (fios_wrap_t*)codx_heap_alloc(sizeof(fios_wrap_t));

    if (!wrap)
        return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);

    memcpy(wrap->attr, attr, sizeof(wrap->attr));
    wrap->callback = *(const fios_callback_t*)(attr + FIOS_ATTR_CALLBACK);
    wrap->context = *(void* const*)(attr + FIOS_ATTR_CONTEXT);
    wrap->buffer = (uint8_t*)a3;
    wrap->offset = offset;
    wrap->size = size;
    wrap->staged = region ? source_staged(*region, offset - region->base, size) : nullptr;
    wrap->completed = false;

    if (!wrap->callback)
    {
        if (wrap->staged)
            memcpy(wrap->buffer, wrap->staged, (size_t)size);
        else
            virtual_fill(wrap->buffer, offset, size);

        codx_free(wrap->staged);
        codx_free(wrap);
        a4 = 0;
        a5 = 0;
        return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);
    }

    *(fios_callback_t*)(wrap->attr + FIOS_ATTR_CALLBACK) = virtual_done;
    *(void**)(wrap->attr + FIOS_ATTR_CONTEXT) = wrap;
    a1 = (uint64_t)wrap->attr;
    a5 = 0;

    return ((hook_passthrough_t)sceFiosFHPread_s)(HOOK_FORWARD);
}

bool t7_stream::install_virtual_reads()
{
    const uintptr_t slot = base_address() + t7_addr::stream::importFiosFHPread;

    if (!readable(slot, sizeof(uintptr_t)) || !*(const uintptr_t*)slot)
        return false;

    sceFiosFHPread_s = *(void* const*)slot;

    const uintptr_t actual = base_address() + t7_addr::stream::importFiosOpGetActualCount;

    if (readable(actual, sizeof(uintptr_t)) && *(const uintptr_t*)actual)
    {
        sceFiosOpGetActualCount_s = *(void* const*)actual;
        patch_value<uintptr_t>(actual, (uintptr_t)&sceFiosOpGetActualCount_d);
    }

    return patch_value<uintptr_t>(slot, (uintptr_t)&sceFiosFHPread_d);
}
