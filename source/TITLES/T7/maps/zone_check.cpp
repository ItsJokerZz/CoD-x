#include "TITLES/T7/includes.hpp"
#include "SHARED/memory/arena.hpp"

static bool stream_chunk(void* context, const uint8_t** data, size_t* size)
{
    return t7_zone_stream_chunk((zone_stream_t*)context, data, size);
}

static void stream_consume(void* context, size_t size)
{
    t7_zone_stream_consume((zone_stream_t*)context, size);
}

static const char* stream_error(void* context)
{
    const zone_stream_t* const stream = (const zone_stream_t*)context;

    return stream->failed ? stream->error : nullptr;
}

static void log_line(void* context, const char* line)
{
    log_strict("maps", "%s: %s", (const char*)context, line);
}

static bool describe(const pcwalk_t* walk, char* out, size_t out_size)
{
    if (!walk->ok)
        snprintf(out, out_size, "the PC walk stopped at asset %d (%s): %s", walk->failed_asset, t7_zone_type_name(walk->failed_type), walk->error);
    else if (walk->left)
        snprintf(out, out_size, "the PC walk left %llu bytes after the delayed data", (unsigned long long)walk->left);
    else if (!walk->blocks_ok)
        snprintf(out, out_size, "the PC walk's block sizes differ from the zone header");
    else if (walk->misses)
        snprintf(out, out_size, "%u packed offsets of the PC walk do not resolve", walk->misses);

    return walk->ok && !walk->left && walk->blocks_ok && !walk->misses;
}

bool t7_zone_check(const char* path, char* error, size_t error_size)
{
    zone_stream_t stream;

    error[0] = 0;

    if (!t7_zone_stream_open(&stream, path))
    {
        str_copy(error, error_size, stream.error);
        t7_zone_stream_close(&stream);
        return false;
    }

    pcwalk_header_t header;
    bool ready = false;
    pcwalk_t* const walk = (pcwalk_t*)codx_heap_calloc(1, sizeof(pcwalk_t));

    if (!t7_pcwalk_header(stream.header, sizeof(stream.header), &header, error, error_size))
    {
        ready = false;
    }
    else if (header.platform != ZONE_PLATFORM_PC)
    {
        str_copy(error, error_size, "it is not a PC fastfile, and only PC fastfiles are walked");
    }
    else if (!walk)
    {
        str_copy(error, error_size, "out of memory for the PC walk");
    }
    else
    {
        pcwalk_reader_t reader = { &stream, stream_chunk, stream_consume, stream_error, header.size, false };

        const bool walked = t7_pcwalk_run(&t7_pcwalk_pc, &header, &reader, false, walk);

        ready = describe(walk, error, error_size) && walked;

        if (!walked)
            t7_pcwalk_failure(walk, &t7_pcwalk_pc, log_line, header.name);

        t7_pcwalk_free(walk);
    }

    codx_free(walk);
    t7_zone_stream_close(&stream);

    return ready;
}
