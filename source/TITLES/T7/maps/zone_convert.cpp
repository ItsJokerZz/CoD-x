#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/zonepage.hpp"
#include "TITLES/T7/maps/pcpatch.hpp"
#include "TITLES/T7/maps/zone_internal.hpp"
#include "TITLES/T7/maps/asset_pools.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_zones;

static constexpr uint64_t CONVERT_PEAK_NUMERATOR = 4;
static constexpr uint64_t CONVERT_PEAK_DENOMINATOR = 3;
static constexpr uint64_t PAGED_PEAK_NUMERATOR = 2;
static constexpr uint64_t PAGED_PEAK_DENOMINATOR = 5;
static constexpr size_t PAGE_POOL_BYTES = 192ull * 1024 * 1024;
static constexpr uint64_t PAGE_POOL_SPARE = 96ull * 1024 * 1024;
static constexpr int CONVERT_ATTEMPTS = 2;
static constexpr uint64_t WHOLE_MINIMUM_DIVISOR = 8;
static constexpr double BYTES_PER_MB = 1048576.0;
static constexpr uint32_t PRINTED_LINES_MAX = 8;
static constexpr char PC_CORE_ZONE[] = "core_common-pc";

uint64_t t7_zones::elapsed_us(uint64_t since)
{
    return sceKernelGetProcessTime() - since;
}

static void job_line(void* context, const char* line)
{
    zoneload_job_t* const job = (zoneload_job_t*)context;

    if (job->lines < PRINTED_LINES_MAX)
    {
        ++job->lines;
        log_strict("maps", "%s: %s", job->zone, line);
    }
}

static bool fail_job(zoneload_job_t* job, const char* format, ...) __attribute__((format(printf, 2, 3)));

static bool fail_job(zoneload_job_t* job, const char* format, ...)
{
    va_list args;

    va_start(args, format);
    vsnprintf(job->error, sizeof(job->error), format, args);
    va_end(args);
    job->result = JOB_FAILED;

    return false;
}

static constexpr size_t EMPTY_LIST_SIZE = 48;
static constexpr size_t HEADER_SIZE_FIELD = 0x90;
static constexpr size_t HEADER_EXTERNAL_FIELD = 0x98;
static constexpr size_t HEADER_MEMMAPPED_FIELD = 0xA0;
static constexpr size_t HEADER_BLOCKS_FIELD = 0xA8;

static bool empty_pc_zone(zoneload_job_t* job, uint8_t* pc_header, pcwalk_header_t* header, uint8_t** zone)
{
    zone_stream_t stream;
    char error[PCWALK_ERROR_SIZE];

    if (!t7_zone_stream_open(&stream, job->path))
    {
        fail_job(job, "the PC zone could not be opened for its header: %s", stream.error);
        t7_zone_stream_close(&stream);
        return false;
    }

    memcpy(pc_header, stream.header, PCWALK_HEADER_SIZE);
    t7_zone_stream_close(&stream);

    const uint64_t blocks[PCWALK_BLOCKS] = { EMPTY_LIST_SIZE };
    const uint64_t size = EMPTY_LIST_SIZE;
    const uint64_t zero = 0;

    memcpy(pc_header + HEADER_SIZE_FIELD, &size, sizeof(size));
    memcpy(pc_header + HEADER_EXTERNAL_FIELD, &zero, sizeof(zero));
    memcpy(pc_header + HEADER_MEMMAPPED_FIELD, &zero, sizeof(zero));
    memcpy(pc_header + HEADER_BLOCKS_FIELD, blocks, sizeof(blocks));

    if (!t7_pcwalk_header(pc_header, PCWALK_HEADER_SIZE, header, error, sizeof(error)))
        return fail_job(job, "the empty zone header does not parse: %s", error);

    if (header->platform != ZONE_PLATFORM_PC)
    {
        job->result = JOB_NOT_PC;
        return false;
    }

    *zone = (uint8_t*)codx_calloc(1, EMPTY_LIST_SIZE);

    return *zone != nullptr || fail_job(job, "out of memory for an empty zone");
}

uint64_t t7_zones::whole_needed(uint64_t zone_size)
{
    return zone_size / CONVERT_PEAK_DENOMINATOR * CONVERT_PEAK_NUMERATOR + zone_size % CONVERT_PEAK_DENOMINATOR * CONVERT_PEAK_NUMERATOR / CONVERT_PEAK_DENOMINATOR;
}

static uint64_t whole_minimum(uint64_t zone_size)
{
    return zone_size + zone_size / WHOLE_MINIMUM_DIVISOR;
}

uint64_t t7_zones::paged_needed(uint64_t zone_size)
{
    return zone_size / PAGED_PEAK_DENOMINATOR * PAGED_PEAK_NUMERATOR + PAGE_POOL_BYTES;
}

static size_t page_pool_bytes(uint64_t zone_size, size_t capacity)
{
    const uint64_t working = zone_size / PAGED_PEAK_DENOMINATOR * PAGED_PEAK_NUMERATOR + PAGE_POOL_SPARE;
    uint64_t pool = capacity > working ? capacity - working : 0;

    if (pool > zone_size)
        pool = zone_size;

    return pool > PAGE_POOL_BYTES ? (size_t)pool : PAGE_POOL_BYTES;
}

static bool read_patched_zone(zoneload_job_t* job, uint8_t* pc_header, pcwalk_header_t* header, uint8_t** zone)
{
    char error[PCWALK_ERROR_SIZE] = {};
    uint64_t size = 0;

    if (t7_pcpatch_read(job->path, pc_header, zone, &size, error, sizeof(error)) != PCPATCH_APPLIED)
        return fail_job(job, "its PC .fd patch could not be applied: %s", error);

    if (!t7_pcwalk_header(pc_header, PCWALK_HEADER_SIZE, header, error, sizeof(error)))
        return fail_job(job, "the patched zone header does not parse: %s", error);

    return true;
}

static bool read_pc_zone(zoneload_job_t* job, uint8_t* pc_header, pcwalk_header_t* header, uint8_t** zone)
{
    job->paged = false;

    if (job->empty)
        return empty_pc_zone(job, pc_header, header, zone);

    zone_stream_t stream;
    char error[PCWALK_ERROR_SIZE];

    if (!t7_zone_stream_open(&stream, job->path))
    {
        fail_job(job, "the PC zone could not be opened: %s", stream.error);
        t7_zone_stream_close(&stream);
        return false;
    }

    memcpy(pc_header, stream.header, PCWALK_HEADER_SIZE);

    if (!t7_pcwalk_header(stream.header, sizeof(stream.header), header, error, sizeof(error)))
    {
        t7_zone_stream_close(&stream);
        return fail_job(job, "the zone header does not parse: %s", error);
    }

    if (header->platform != ZONE_PLATFORM_PC)
    {
        t7_zone_stream_close(&stream);
        job->result = JOB_NOT_PC;
        return false;
    }

    const size_t capacity = arena_active() ? arena_capacity() : 0;
    const uint64_t needed = t7_zoneload_needed(header->size);
    char patch_error[PCWALK_ERROR_SIZE] = {};
    uint64_t patched_size = 0;
    const pcpatch_result_t patch = t7_pcpatch_size(job->path, pc_header, &patched_size, patch_error, sizeof(patch_error));

    if (patch == PCPATCH_FAILED)
    {
        t7_zone_stream_close(&stream);
        return fail_job(job, "its PC .fd patch could not be read: %s", patch_error);
    }

    if (patch == PCPATCH_OTHER_BASE)
        log_warning("maps", "The .fd patch of %s is for another version of it, loading it without the patch", job->zone);

    const bool patched = patch == PCPATCH_APPLIED;
    const uint64_t held = patched ? patched_size : header->size;

    if (capacity && (job->force_paged || whole_minimum(held) > capacity))
    {
        t7_zone_stream_close(&stream);

        if (needed > capacity)
            return fail_job(job, "the %.0f MB PC zone needs about %.0f MB to convert and the converter has %.0f MB", (double)header->size / BYTES_PER_MB,
                (double)needed / BYTES_PER_MB, (double)capacity / BYTES_PER_MB);

        char paging[PCWALK_ERROR_SIZE];
        const size_t pool = page_pool_bytes(header->size, capacity);
        const bool paged = t7_zonepage_open(job->path, header->size, pool, zone, paging, sizeof(paging)) ||
            (pool > PAGE_POOL_BYTES && t7_zonepage_open(job->path, header->size, PAGE_POOL_BYTES, zone, paging, sizeof(paging)));

        if (!paged)
            return fail_job(job, "the %.0f MB PC zone is too big to hold whole and could not be paged: %s", (double)header->size / BYTES_PER_MB, paging);

        job->paged = true;

        if (patched)
            log_warning("maps", "%s is too big to patch, loading it without its .fd patch", job->zone);

        return true;
    }

    if (patched)
    {
        t7_zone_stream_close(&stream);
        return read_patched_zone(job, pc_header, header, zone);
    }

    *zone = (uint8_t*)codx_malloc(header->size ? (size_t)header->size : 1);

    if (!*zone)
    {
        t7_zone_stream_close(&stream);
        return fail_job(job, "out of memory for the %.1f MB PC zone", (double)header->size / BYTES_PER_MB);
    }

    const bool read = t7_zone_stream_read_all(&stream, *zone, (size_t)header->size);

    if (!read)
        fail_job(job, "reading the PC zone failed: %s", stream.error[0] ? stream.error : "short read");

    t7_zone_stream_close(&stream);

    return read;
}

static bool keep_streams(zoneload_job_t* job, const port_t* p)
{
    job->stream_count = p->streams.count;

    if (!p->streams.count)
        return true;

    job->streams = records_alloc(p->streams.count);

    if (!job->streams)
        return fail_job(job, "out of memory for %u streamed item records", p->streams.count);

    memcpy(job->streams, p->streams.items, sizeof(port_stream_t) * p->streams.count);

    return true;
}

struct pool_need_t
{
    int32_t     type;
    int32_t     pool;
    const char* name;
};

static constexpr pool_need_t POOL_NEEDS[] = {
    { PORT_XMODEL, T7_POOL_MODEL, "models" },
    { PORT_XMODEL_MESH, T7_POOL_MESH, "meshes" },
    { PORT_MATERIAL, T7_POOL_MATERIAL, "materials" },
    { PORT_IMAGE, T7_POOL_IMAGE, "images" },
};

static constexpr int POOL_NEED_COUNT = (int)(sizeof(POOL_NEEDS) / sizeof(POOL_NEEDS[0]));
static constexpr int KEPT_NEEDS_MAX = 64;

struct kept_needs_t
{
    char     zone[64];
    uint32_t wanted[POOL_NEED_COUNT];
};

static kept_needs_t g_kept_needs[KEPT_NEEDS_MAX];
static int g_kept_needs_next = 0;

static kept_needs_t* needs_of(const char* zone)
{
    for (kept_needs_t& kept : g_kept_needs)
        if (!strcasecmp(kept.zone, zone))
            return &kept;

    return nullptr;
}

bool t7_zones::kept_mod_fits(const char* zone)
{
    const kept_needs_t* const kept = needs_of(zone);

    for (int i = 0; kept && i < POOL_NEED_COUNT; ++i)
        if (kept->wanted[i] > t7_pool_left(POOL_NEEDS[i].pool))
            return false;

    return true;
}

static bool mod_fits(zoneload_job_t* job, const pcwalk_t* walk)
{
    if (!t7_usermap::mod_zone_name(job->zone))
        return true;

    kept_needs_t* kept = needs_of(job->zone);

    if (!kept)
    {
        kept = &g_kept_needs[g_kept_needs_next++ % KEPT_NEEDS_MAX];
        str_copy(kept->zone, sizeof(kept->zone), job->zone);
    }

    for (int k = 0; k < POOL_NEED_COUNT; ++k)
    {
        const pool_need_t& need = POOL_NEEDS[k];
        uint32_t wanted = 0;

        for (uint32_t i = 0; i < walk->registration_count; ++i)
        {
            if (walk->registrations[i].type != need.type)
                continue;

            const char* const name = t7_pcwalk_name(walk, &walk->registrations[i]);

            if (!name || name[0] != ',')
                ++wanted;
        }

        kept->wanted[k] = wanted;
    }

    for (int k = 0; k < POOL_NEED_COUNT; ++k)
    {
        const pool_need_t& need = POOL_NEEDS[k];
        const uint32_t wanted = kept->wanted[k];
        const uint32_t left = t7_pool_left(need.pool);

        if (wanted > left)
            return fail_job(job, "it needs room for %u %s and the game has %u left", wanted, need.name, left);
    }

    return true;
}

static bool convert(zoneload_job_t* job, const uint8_t* pc_header, const pcwalk_header_t* header, uint8_t* zone)
{
    pcwalk_t* const walk = (pcwalk_t*)codx_heap_calloc(1, sizeof(pcwalk_t));
    zb_builder_t* const b = (zb_builder_t*)codx_heap_calloc(1, sizeof(zb_builder_t));
    port_t* const p = (port_t*)codx_heap_calloc(1, sizeof(port_t));
    pcwalk_index_t index;
    bool indexed = false;
    bool built = false;
    bool ported = false;
    bool ok = false;

    memset(&index, 0, sizeof(index));

    if (!walk || !b || !p)
    {
        codx_free(walk);
        codx_free(b);
        codx_free(p);
        return fail_job(job, "out of memory for the converter state");
    }

    pcwalk_reader_t reader;
    pcwalk_memory_t memory;

    t7_pcwalk_memory_reader(&reader, &memory, zone, (size_t)header->size);

    if (!t7_pcwalk_run(&t7_pcwalk_pc, header, &reader, true, walk))
    {
        t7_pcwalk_failure(walk, &t7_pcwalk_pc, job_line, job);
        fail_job(job, "the PC walk failed: %s", walk->error);
    }
    else if (!mod_fits(job, walk))
    {
        job->result = JOB_FAILED;
    }
    else if (!(indexed = t7_pcwalk_index(walk, &index)))
    {
        fail_job(job, "out of memory for the PC walk index");
    }
    else
    {
        port_options_t options = {};

        options.shaders = true;
        options.warn = job_line;
        options.warn_context = job;
        options.bank_id_count = t7_usermaps_bank_ids(&options.bank_ids);

        if (!(built = zb_init(b, zone, header->size, walk, &index)) || !(ported = port_init(p, b, &options)))
        {
            fail_job(job, "out of memory starting the converter");
        }
        else
        {
            b->line = job_line;
            b->line_context = job;

            if (!port_zone(p))
            {
                fail_job(job, "the conversion failed (%u failures): %s", p->failures, p->error[0] ? p->error : "no reason given");
            }
            else
            {
                zb_build_options_t build;

                memset(&build, 0, sizeof(build));
                build.template_header = pc_header;
                build.checksum = (const uint8_t*)((uintptr_t)get_base_address() + t7_addr::assets::archiveChecksum);
                build.check = true;
                build.release_zone = !job->paged;

                if (!zb_build(b, &build, &job->build))
                {
                    fail_job(job, "building the PS4 zone failed: %s", job->build.error);
                }
                else if (!zb_output_take(b, &job->output))
                {
                    fail_job(job, "out of memory for the PS4 zone's piece list");
                }
                else if (keep_streams(job, p))
                {
                    memcpy(job->header, job->build.header, PCWALK_HEADER_SIZE);
                    job->result = JOB_CONVERTED;
                    port_console_commit(p);
                    ok = true;
                }
                else
                {
                    zb_output_free(&job->output);
                }
            }
        }
    }

    if (ported)
        port_free(p);

    if (built)
        zb_free(b);

    if (indexed)
        t7_pcwalk_index_free(&index);

    t7_pcwalk_free(walk);
    codx_free(walk);
    codx_free(b);
    codx_free(p);

    return ok;
}

void* t7_zones::convert_thread(void* argument)
{
    zoneload_job_t* const job = &g_job;
    uint8_t pc_header[PCWALK_HEADER_SIZE];
    pcwalk_header_t header;
    uint8_t* zone = nullptr;
    char info[ARENA_INFO_SIZE];

    if (!borrow_memory() && !arena_open(ARENA_WANTED, ARENA_MINIMUM, info, sizeof(info)))
    {
        fail_job(job, "out of memory");
        __sync_synchronize();
        job->done = true;
        return nullptr;
    }

    for (int attempt = 0; attempt < CONVERT_ATTEMPTS; ++attempt)
    {
        if (read_pc_zone(job, pc_header, &header, &zone))
        {
            const bool provider = !strcasecmp(job->zone, PC_CORE_ZONE);

            if (provider)
                zb_pc_names_reset();

            zb_pc_names_provider(provider);
            zb_game_mode_for(job->zone);
            convert(job, pc_header, &header, zone);
            zb_pc_names_provider(false);
        }

        if (job->result == JOB_CONVERTED || job->paged || job->empty || !strstr(job->error, "out of memory") || attempt + 1 >= CONVERT_ATTEMPTS)
            break;

        if (t7_zonepage_owns(zone))
            t7_zonepage_close();
        else
            codx_free(zone);

        zone = nullptr;
        zb_output_free(&job->output);

        if (job->streams)
        {
            records_free(job->streams);
            job->streams = nullptr;
            job->stream_count = 0;
        }

        release_memory();

        if (!borrow_memory())
            break;

        job->force_paged = true;
        job->result = JOB_FAILED;
        job->error[0] = 0;
    }

    if (job->result == JOB_CONVERTED)
        job->zone_data = zone;
    else if (t7_zonepage_owns(zone))
        t7_zonepage_close();
    else
        codx_free(zone);

    if (job->result == JOB_CONVERTED)
        arena_stop();
    else
    {
        release_memory();
        return_block();
    }

    __sync_synchronize();
    job->done = true;

    return nullptr;
}

bool t7_zoneload_trial(const char* zone, const char* path, char* reason, size_t size)
{
    reason[0] = 0;
    trial_lock();
    block_lock();

    if (g_owned && g_session.state == SESSION_IDLE)
        take_back_pages();

    if (!g_owned || g_session.state != SESSION_IDLE || !arena_open_at((void*)g_block, usable_block_size()))
    {
        block_unlock();
        trial_unlock();
        snprintf(reason, size, "no converter memory was free for a trial conversion");
        return true;
    }

    zoneload_job_t* const job = (zoneload_job_t*)codx_heap_calloc(1, sizeof(zoneload_job_t));
    bool ok = false;

    if (!job)
    {
        snprintf(reason, size, "out of memory for a trial conversion");
    }
    else
    {
        uint8_t pc_header[PCWALK_HEADER_SIZE];
        pcwalk_header_t header;
        uint8_t* data = nullptr;

        str_copy(job->zone, sizeof(job->zone), zone);
        str_copy(job->path, sizeof(job->path), path);
        job->result = JOB_FAILED;
        job->lines = PRINTED_LINES_MAX;

        if (read_pc_zone(job, pc_header, &header, &data))
            convert(job, pc_header, &header, data);

        ok = job->result == JOB_CONVERTED || job->result == JOB_NOT_PC;

        if (!ok)
            snprintf(reason, size, "%s", job->error[0] ? job->error : "the conversion failed");

        zb_output_free(&job->output);

        if (t7_zonepage_owns(data))
            t7_zonepage_close();
        else
            codx_free(data);

        records_free(job->streams);
        codx_free(job);
    }

    arena_close();
    block_unlock();
    trial_unlock();

    return ok;
}
