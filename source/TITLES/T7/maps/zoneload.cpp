#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonepage.hpp"
#include "TITLES/T7/maps/zonecache.hpp"
#include "TITLES/T7/maps/zone_internal.hpp"

using namespace t7_zones;

EMBED_FILE(t7_pc_shader_globals, "source/data/T7/pc_shader_globals.bin");
EMBED_FILE(t7_stock_image_sizes, "source/data/T7/stock_image_sizes.bin");
EMBED_RODATA(t7_pssl_passes, "source/data/T7/pssl_passes.lzma");

static constexpr size_t CONVERT_STACK = 1024 * 1024;
static constexpr size_t STACK_ALIGN = 16 * 1024;
static constexpr int32_t ZONE_PROGRESS_SLOTS = 4;
static constexpr uint32_t WAIT_US = 2000;
static constexpr uint64_t MICROSECONDS_PER_MS = 1000;
static constexpr int32_t NO_ADVANCE_BLOCK = 8;
static constexpr size_t HEADER_COMPRESSION = 13;
static constexpr size_t HEADER_ENCRYPTED = 15;

static void* DB_LoadXFileData_s = nullptr;
static void* DB_LoadXFileString_s = nullptr;
zoneload_session_t t7_zones::g_session = {};
zoneload_job_t t7_zones::g_job;

static void end_session()
{
    if (g_session.state == SESSION_IDLE)
        return;

    g_session.state = SESSION_IDLE;
    __sync_synchronize();
    memset(&g_session.output, 0, sizeof(g_session.output));
    g_session.flat = nullptr;
    t7_zonecache_release();
    release_memory();
    g_session.size = 0;
    g_session.pos = 0;
    lend_after_load(g_session.zone);
}

static bool prepare(const char* zone, const char* path, bool empty);

static uint8_t g_convert_stack[CONVERT_STACK] __attribute__((aligned(STACK_ALIGN)));

static constexpr char SUPPLEMENT_SUFFIX[] = "-pc";

static bool supplement(const char* zone)
{
    const size_t length = strlen(zone);
    const size_t suffix = sizeof(SUPPLEMENT_SUFFIX) - 1;

    return length > suffix && !strcasecmp(zone + length - suffix, SUPPLEMENT_SUFFIX);
}

bool t7_zoneload_prepare(const char* zone, const char* path)
{
    return prepare(zone, path, false);
}

bool t7_zoneload_prepare_empty(const char* zone, const char* path)
{
    return prepare(zone, path, true);
}

static constexpr uint64_t CONTEXT_OFFSET = 0xcbf29ce484222325ull;
static constexpr uint64_t CONTEXT_PRIME = 0x100000001b3ull;

static uint64_t context_mix(uint64_t hash, const void* data, size_t size)
{
    const uint8_t* const bytes = (const uint8_t*)data;

    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ bytes[i]) * CONTEXT_PRIME;

    return hash;
}

static uint8_t* capture_state(size_t* size)
{
    const size_t names = zb_pc_state_size();
    const size_t layouts = port_globals_state_size();
    const uint64_t sizes[2] = { names, layouts };

    *size = sizeof(sizes) + names + layouts;

    uint8_t* const state = (uint8_t*)arena_spare_alloc(*size);

    if (!state)
        return nullptr;

    memcpy(state, sizes, sizeof(sizes));
    zb_pc_state_save(state + sizeof(sizes));
    port_globals_state_save(state + sizeof(sizes) + names);

    return state;
}

static bool restore_state(const uint8_t* state, size_t size)
{
    uint64_t sizes[2];

    if (!state || size < sizeof(sizes))
        return false;

    memcpy(sizes, state, sizeof(sizes));

    if (sizes[0] > size - sizeof(sizes) || sizes[1] != size - sizeof(sizes) - sizes[0])
        return false;

    return zb_pc_state_load(state + sizeof(sizes), (size_t)sizes[0]) && port_globals_state_load(state + sizeof(sizes) + sizes[0], (size_t)sizes[1]);
}

static bool cache_context(bool empty, uint64_t* context)
{
    const uint32_t* ids = nullptr;
    const uint32_t count = t7_usermaps_bank_ids(&ids);
    size_t state_size = 0;
    uint8_t* const state = capture_state(&state_size);
    uint64_t hash = CONTEXT_OFFSET;

    if (!state)
        return false;

    hash = context_mix(hash, &count, sizeof(count));

    if (ids && count)
        hash = context_mix(hash, ids, sizeof(uint32_t) * (size_t)count);

    hash = context_mix(hash, &empty, sizeof(empty));
    hash = context_mix(hash, state, state_size);
    arena_spare_free(state);
    *context = hash;

    return true;
}

static void serve_from(const char* zone, int thread, const zonecache_view_t& view)
{
    g_session.thread = thread;
    str_copy(g_session.zone, sizeof(g_session.zone), zone);
    memcpy(g_session.header, view.header, PCWALK_HEADER_SIZE);
    memset(&g_session.output, 0, sizeof(g_session.output));
    g_session.flat = view.data;
    g_session.size = view.size;
    g_session.pos = 0;
    g_session.overrun = false;
    __sync_synchronize();
    g_session.state = SESSION_PREPARED;
}

static bool prepare_kept(const char* zone, const char* path, bool empty, int thread, uint64_t context)
{
    zonecache_view_t view;

    if (!t7_zonecache_find(zone, path, empty, context, &view))
        return false;

    if (!restore_state(view.state, view.state_size))
    {
        t7_zonecache_release();
        return false;
    }

    port_stream_t* streams = nullptr;

    if (view.stream_count)
    {
        streams = records_alloc(view.stream_count);

        if (!streams)
        {
            t7_zonecache_release();
            return false;
        }

        memcpy(streams, view.streams, sizeof(port_stream_t) * view.stream_count);
    }

    for (uint32_t i = 0; i < view.console_count; ++i)
        zb_console_set_add(view.console_sets[i]);

    store_streams(zone, streams, view.stream_count);
    serve_from(zone, thread, view);

    log_info("maps", "%s is already converted, loading it from memory", zone);

    return true;
}

static bool prepare(const char* zone, const char* path, bool empty)
{
    const int thread = scePthreadGetthreadid();

    if (g_session.state == SESSION_PREPARED && g_session.thread == thread && !strcasecmp(g_session.zone, zone))
        return true;

    end_session();

    if (!empty && t7_zone_file_ported(path))
    {
        lend_after_load(zone);
        return true;
    }

    trial_lock();

    if (g_level_new)
    {
        g_level_new = false;
        port_globals_reset();
        zb_pc_state_reset();
    }

    uint64_t context = 0;
    const bool cacheable = t7_zonecache_ready() && cache_context(empty, &context);

    if (cacheable && kept_mod_fits(zone) && prepare_kept(zone, path, empty, thread, context))
    {
        trial_unlock();
        return true;
    }

    const uint32_t sets_before = zb_console_set_count();

    g_lend_soon = false;
    memset(&g_job, 0, sizeof(g_job));
    str_copy(g_job.zone, sizeof(g_job.zone), zone);
    str_copy(g_job.path, sizeof(g_job.path), path);
    g_job.empty = empty;
    g_job.result = JOB_FAILED;

    const uint64_t started = sceKernelGetProcessTime();
    ScePthread worker;

    if (!thread_start_background(&worker, convert_thread, "codx_zoneload", g_convert_stack, sizeof(g_convert_stack)))
    {
        trial_unlock();
        log_error("maps", "%s can't load: the converter could not start", zone);
        log_flush();
        return false;
    }

    while (!g_job.done)
        sceKernelUsleep(WAIT_US);

    scePthreadJoin(worker, nullptr);
    trial_unlock();

    __sync_synchronize();

    const uint64_t total_ms = elapsed_us(started) / MICROSECONDS_PER_MS;

    if (g_job.result == JOB_NOT_PC)
        return true;

    if (g_job.result != JOB_CONVERTED && !empty && supplement(zone))
    {
        zb_pc_names_reset();
        log_warning("maps", "%s can't be converted, PC maps use the console's shaders: %s", zone, g_job.error);
        return prepare(zone, path, true);
    }

    if (g_job.result != JOB_CONVERTED && !empty && t7_usermaps_mod_failed(zone))
    {
        zb_pc_names_reset();
        log_error("maps", "%s can't load, its mod is turned off: %s", zone, g_job.error);
        log_flush();
        return prepare(zone, path, true);
    }

    if (g_job.result != JOB_CONVERTED)
    {
        log_error("maps", "%s can't load: %s", zone, g_job.error);
        log_flush();
        return false;
    }

    log_info("maps", "%s converted in %llu ms", zone, (unsigned long long)total_ms);

    if (const char* const paging = g_job.paged ? t7_zonepage_error() : nullptr)
        log_error("maps", "%s could not be read completely: %s", zone, paging);

    const uint32_t sets_after = zb_console_set_count();
    uint64_t* sets = nullptr;
    uint32_t set_count = 0;
    zonecache_view_t kept;
    bool keep = false;

    if (cacheable)
    {
        size_t state_size = 0;
        uint8_t* const state = capture_state(&state_size);

        if (sets_after > sets_before)
            sets = (uint64_t*)arena_spare_alloc(sizeof(uint64_t) * (sets_after - sets_before));

        if (state && (sets || sets_after == sets_before))
        {
            for (uint32_t i = sets_before; i < sets_after; ++i)
                sets[set_count++] = zb_console_set_at(i);

            keep = t7_zonecache_store(zone, path, empty, context, &g_job.output, g_job.header, g_job.streams, g_job.stream_count, sets, set_count, state,
                state_size, &kept);
        }

        arena_spare_free(sets);
        arena_spare_free(state);
    }

    store_streams(zone, g_job.streams, g_job.stream_count);
    g_job.streams = nullptr;

    g_session.thread = thread;
    str_copy(g_session.zone, sizeof(g_session.zone), zone);
    memcpy(g_session.header, g_job.header, PCWALK_HEADER_SIZE);
    g_session.output = g_job.output;
    g_session.flat = keep ? kept.data : nullptr;
    g_session.size = g_job.output.size;
    g_session.pos = 0;
    g_session.overrun = false;
    memset(&g_job.output, 0, sizeof(g_job.output));
    g_job.zone_data = nullptr;
    __sync_synchronize();
    g_session.state = SESSION_PREPARED;

    return true;
}

static bool named_as_file(const uint8_t* header)
{
    const char* const slash = strrchr(g_job.path, '/');
    const char* const leaf = slash ? slash + 1 : g_job.path;
    const char* const dot = strrchr(leaf, '.');
    const size_t length = dot ? (size_t)(dot - leaf) : strlen(leaf);

    return length && length < ZONE_HEADER_NAME_SIZE && !strncasecmp((const char*)header + ZONE_HEADER_NAME, leaf, length) &&
           header[ZONE_HEADER_NAME + length] == 0;
}

bool t7_zoneload_header(uint8_t* header)
{
    const int thread = scePthreadGetthreadid();

    if (g_session.state == SESSION_ACTIVE && g_session.thread == thread)
        end_session();

    if (g_session.state != SESSION_PREPARED || g_session.thread != thread)
        return false;

    if (memcmp(header + ZONE_HEADER_NAME, g_session.header + ZONE_HEADER_NAME, ZONE_HEADER_NAME_SIZE) != 0 && !named_as_file(header))
    {
        log_strict("maps", "%s: the game opened another zone (%.*s)", g_session.zone, (int)ZONE_HEADER_NAME_SIZE, (const char*)header + ZONE_HEADER_NAME);
        return false;
    }

    const uint8_t compression = header[HEADER_COMPRESSION];
    const uint8_t encrypted = header[HEADER_ENCRYPTED];

    memcpy(header, g_session.header, PCWALK_HEADER_SIZE);
    header[HEADER_COMPRESSION] = compression;
    header[HEADER_ENCRYPTED] = encrypted;
    g_session.state = SESSION_ACTIVE;

    return true;
}

static bool session_read(uint64_t pos, void* out, size_t size)
{
    if (g_session.flat)
    {
        memcpy(out, g_session.flat + pos, size);
        return true;
    }

    return zb_output_read(&g_session.output, pos, out, size);
}

static bool serving()
{
    return g_session.state == SESSION_ACTIVE && g_session.thread == scePthreadGetthreadid();
}

static void mark_reads_done()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int32_t index = *(const int32_t*)(base + t7_addr::memory::zoneReadIndex);
    int32_t* const chunks = (int32_t*)(base + t7_addr::memory::zoneReadChunks);
    int32_t* const done = (int32_t*)(base + t7_addr::memory::zoneReadDone);

    if (index < 0 || index >= ZONE_PROGRESS_SLOTS)
        return;

    const int32_t before = done[index];

    if (before < chunks[index])
        __sync_lock_test_and_set(&done[index], chunks[index]);
}

static void finish_if_done()
{
    if (g_session.pos >= g_session.size)
    {
        mark_reads_done();
        end_session();
    }
}

static uint64_t DB_LoadXFileData_d(HOOK_ARGS)
{
    if (!serving())
        return ((hook_passthrough_t)DB_LoadXFileData_s)(HOOK_FORWARD);

    uint8_t* const out = (uint8_t*)a1;
    const int32_t wanted = (int32_t)(uint32_t)a2;

    if (wanted <= 0)
        return 0;

    const uint64_t size = (uint64_t)wanted;
    const uint64_t left = g_session.size - g_session.pos;
    const uint64_t take = size < left ? size : left;

    if (take && !session_read(g_session.pos, out, (size_t)take))
    {
        memset(out, 0, (size_t)take);

        if (!g_session.overrun)
            log_error("maps", "%s could not be read completely", g_session.zone);

        g_session.overrun = true;
    }

    if (take < size)
    {
        memset(out + take, 0, (size_t)(size - take));

        if (!g_session.overrun)
            log_error("maps", "%s ends too early", g_session.zone);

        g_session.overrun = true;
    }

    g_session.pos += take;
    finish_if_done();

    return 0;
}

static uint64_t DB_LoadXFileString_d(HOOK_ARGS)
{
    if (!serving())
        return ((hook_passthrough_t)DB_LoadXFileString_s)(HOOK_FORWARD);

    uint8_t* const out = (uint8_t*)a1;
    uint64_t count = 0;

    while (g_session.pos < g_session.size)
    {
        uint8_t c = 0;

        session_read(g_session.pos++, &c, 1);

        out[count++] = c;

        if (!c)
            break;
    }

    if (!count || out[count - 1])
    {
        out[count++] = 0;

        if (!g_session.overrun)
            log_error("maps", "%s ends too early", g_session.zone);

        g_session.overrun = true;
    }

    const uintptr_t base = (uintptr_t)get_base_address();

    if (*(const int32_t*)(base + t7_addr::assets::g_streamPosIndex) != NO_ADVANCE_BLOCK)
        *(uint64_t*)(base + t7_addr::assets::g_streamPos) += count;

    finish_if_done();

    return count;
}

static constexpr char PSSL_PACK_MAGIC[4] = { 'C', 'X', 'P', 'Z' };
static constexpr size_t PSSL_PACK_HEADER = 8;

static bool load_compiled_shaders()
{
    const size_t packed = (size_t)(t7_pssl_passes_end - t7_pssl_passes);
    uint32_t size = 0;

    if (packed < PSSL_PACK_HEADER || memcmp(t7_pssl_passes, PSSL_PACK_MAGIC, sizeof(PSSL_PACK_MAGIC)))
        return false;

    memcpy(&size, t7_pssl_passes + sizeof(PSSL_PACK_MAGIC), sizeof(size));

    uint8_t* const table = (uint8_t*)codx_heap_alloc(size ? size : 1);

    if (!table)
        return false;

    if (!embed_decode(t7_pssl_passes + PSSL_PACK_HEADER, packed - PSSL_PACK_HEADER, table, size) || !port_pssl_load(table, size))
    {
        codx_free(table);
        return false;
    }

    return true;
}

bool t7_zoneload_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool data = HOOK(DB_LoadXFileData, base + t7_addr::assets::DB_LoadXFileData);
    const bool strings = HOOK(DB_LoadXFileString, base + t7_addr::assets::DB_LoadXFileString);

    const bool table = port_globals_load_table((uint8_t*)t7_pc_shader_globals, (size_t)(t7_pc_shader_globals_end - t7_pc_shader_globals));
    const bool stock = port_stock_images_load((const uint8_t*)t7_stock_image_sizes, (size_t)(t7_stock_image_sizes_end - t7_stock_image_sizes));
    const bool compiled = load_compiled_shaders();

    if (!table || !stock || !compiled)
        log_error("maps", "Couldn't load the converter's tables, PC maps may look wrong");

    if (!data || !strings)
        log_error("maps", "Couldn't hook the game's zone reads, PC maps can't load");

    return data && strings;
}
