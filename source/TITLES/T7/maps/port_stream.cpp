#include "TITLES/T7/maps/port.hpp"
#include "SHARED/memory/arena.hpp"
#include "TITLES/T7/maps/gnm.hpp"
#include "TITLES/T7/maps/parallel.hpp"

#include <stdio.h>

static constexpr int KIND_REFLECTION_PROBES = 0;
static constexpr int KIND_PROBE_VOLUME = 1;
static constexpr int KIND_SST = 2;

static bool image_kind(int kind, int count)
{
    return kind != KIND_REFLECTION_PROBES && kind != KIND_PROBE_VOLUME && kind != KIND_SST && count == 1;
}

static void gnm_of(const port_wrapped_image_t& image, gnm_image_t* out)
{
    memset(out, 0, sizeof(*out));
    out->map_type = image.map_type;
    out->width = image.width;
    out->height = image.height;
    out->texture_width = image.width;
    out->texture_height = image.height;
    out->depth = image.depth;
    out->levels = image.levels;
    out->dxgi = image.dxgi;
}

static int64_t image_ps4_size(const port_wrapped_image_t& image)
{
    gnm_image_t info;
    gnm_texture_t texture;
    int64_t size = 0;

    gnm_of(image, &info);

    if (!t7_gnm_image_texture(&info, &texture, nullptr, 0) || !t7_gnm_convert_size(&texture, 0, info.levels, &size, nullptr, 0))
        return -1;

    return size;
}
static constexpr int MAX_PASSES = 8;
static constexpr uint32_t MESH_RECORD = 16;

struct unit_t
{
    uint32_t dxgi;
    bool     block;
    int      unit;
};

static const unit_t UNITS[] = { { 95, true, 16 }, { 96, true, 16 }, { 98, true, 16 }, { 99, true, 16 }, { 71, true, 8 }, { 72, true, 8 }, { 74, true, 16 },
    { 75, true, 16 }, { 77, true, 16 }, { 78, true, 16 }, { 80, true, 8 }, { 83, true, 16 }, { 2, false, 16 }, { 10, false, 8 }, { 26, false, 4 }, { 28, false, 4 },
    { 29, false, 4 }, { 87, false, 4 }, { 61, false, 1 }, { 56, false, 2 }, { 54, false, 2 }, { 16, false, 8 }, { 24, false, 4 } };

void port_wrapped_image(const uint8_t* pc, port_wrapped_image_t* out)
{
    out->map_type = pc[162];
    out->width = zb_read16(pc + 196);
    out->height = zb_read16(pc + 198);
    out->depth = zb_read16(pc + 200);
    out->levels = pc[208];
    out->dxgi = zb_read32(pc + 240);
}

struct level_t
{
    int surfaces;
    int width;
    int height;
    int unit;
};

static int levels_of(const port_wrapped_image_t* image, level_t* out, int capacity)
{
    const unit_t* unit = nullptr;

    for (const unit_t& u : UNITS)
        if (u.dxgi == image->dxgi)
            unit = &u;

    if (!unit)
        return -1;

    int count = 0;

    for (int m = 0; m < image->levels && count < capacity; ++m)
    {
        int w = image->width >> m > 1 ? image->width >> m : 1;
        int h = image->height >> m > 1 ? image->height >> m : 1;

        if (unit->block)
        {
            w = (w + 3) / 4;
            h = (h + 3) / 4;
        }

        int surfaces = 1;

        switch (image->map_type)
        {
        case 3:
            surfaces = image->depth >> m > 1 ? image->depth >> m : 1;
            break;
        case 4:
            surfaces = 6;
            break;
        case 5:
            surfaces = 6 * image->depth;
            break;
        case 2:
            surfaces = image->depth;
            break;
        default:
            break;
        }

        out[count++] = { surfaces, w, h, unit->unit };
    }

    return count;
}

static int64_t align8(int64_t x)
{
    return (x + 7) & ~7ll;
}

static int64_t next_pow2(int64_t x)
{
    int64_t p = 1;

    while (p < x)
        p <<= 1;

    return p;
}

int64_t port_wrapped_ps4_size(int kind, const port_wrapped_image_t* images, int count, int64_t pc_size)
{
    if (kind == KIND_SST)
        return pc_size;

    if (image_kind(kind, count))
        return image_ps4_size(images[0]);

    level_t levels[32];

    if (kind == KIND_REFLECTION_PROBES)
    {
        if (count < 1)
            return -1;

        const int n = levels_of(&images[0], levels, 32);

        if (n < 0)
            return -1;

        int64_t offset = 0;
        int64_t last = 0;

        for (int m = 0; m < n; ++m)
        {
            const int64_t size = (int64_t)levels[m].surfaces * align8(levels[m].width) * align8(levels[m].height) * levels[m].unit;

            last = offset + size;
            offset += next_pow2(size);
        }

        return last;
    }

    int64_t total = 0;

    for (int i = 0; i < count; ++i)
    {
        const int n = levels_of(&images[i], levels, 32);

        if (n < 0)
            return -1;

        for (int m = 0; m < n; ++m)
            total += (int64_t)levels[m].surfaces * align8(levels[m].width) * align8(levels[m].height) * levels[m].unit;
    }

    return total;
}

int64_t port_wrapped_stored_size(int kind, const port_wrapped_image_t* images, int count)
{
    if (kind != KIND_REFLECTION_PROBES || count < 1)
        return 0;

    level_t levels[32];
    const int n = levels_of(&images[0], levels, 32);
    int64_t total = 0;

    if (n < 0)
        return 0;

    for (int m = 0; m < n; ++m)
        total += (int64_t)levels[m].surfaces * align8(levels[m].width) * align8(levels[m].height) * levels[m].unit;

    return total;
}

struct tile_job_t
{
    const uint8_t* data;
    const level_t* level;
    uint8_t*       out;
    volatile bool  failed;
};

static void tile_surfaces(void* context, size_t begin, size_t end)
{
    tile_job_t* const job = (tile_job_t*)context;
    const level_t& l = *job->level;
    const int pitch = (int)align8(l.width);
    const int rows = (int)align8(l.height);
    const size_t slice_in = (size_t)l.width * l.height * l.unit;
    const size_t slice_out = (size_t)pitch * rows * l.unit;

    if (!t7_gnm_tile_thin(job->data + begin * slice_in, (end - begin) * slice_in, l.width, l.height, (int)(end - begin), pitch, rows, l.unit, job->out + begin * slice_out,
            (end - begin) * slice_out))
        job->failed = true;
}

static uint8_t* zeroed(size_t size)
{
    uint8_t* const buffer = (uint8_t*)codx_malloc(size);

    if (buffer)
        parallel_zero(buffer, size);

    return buffer;
}

static bool tile(const uint8_t* data, const level_t& l, uint8_t* out, size_t out_size)
{
    const size_t slice_out = (size_t)align8(l.width) * (size_t)align8(l.height) * l.unit;

    if (l.surfaces < 1)
        return true;

    if (slice_out * l.surfaces > out_size)
        return false;

    tile_job_t job = { data, &l, out, false };

    parallel_parts((size_t)l.surfaces, slice_out * l.surfaces, tile_surfaces, &job);

    return !job.failed;
}

static bool nonzero(const uint8_t* data, size_t from, size_t size)
{
    for (size_t i = from; i < size; ++i)
        if (data[i])
            return true;

    return false;
}

bool port_wrapped_convert(int kind, const port_wrapped_image_t* images, int count, const uint8_t* in, size_t in_size, uint8_t** out, size_t* out_size, char* error,
    size_t error_size)
{
    *out = nullptr;
    *out_size = 0;

    if (kind == KIND_SST)
    {
        *out = (uint8_t*)codx_malloc(in_size ? in_size : 1);

        if (!*out)
            return false;

        memcpy(*out, in, in_size);
        *out_size = in_size;

        return true;
    }

    if (image_kind(kind, count))
    {
        gnm_image_t info;
        const int64_t total = image_ps4_size(images[0]);
        int64_t consumed = 0;

        if (total <= 0)
        {
            snprintf(error, error_size, "wrapped item image format %u has no console layout", images[0].dxgi);
            return false;
        }

        uint8_t* const buffer = (uint8_t*)codx_malloc((size_t)total);

        if (!buffer)
        {
            snprintf(error, error_size, "out of memory for %lld bytes", (long long)total);
            return false;
        }

        gnm_of(images[0], &info);

        if (!t7_gnm_convert_mips(&info, in, in_size, 0, info.levels, nullptr, true, buffer, (size_t)total, &consumed, error, error_size))
        {
            codx_free(buffer);
            return false;
        }

        if (nonzero(in, (size_t)consumed, in_size))
        {
            codx_free(buffer);
            snprintf(error, error_size, "wrapped payload has %zu unexpected trailing bytes", in_size - (size_t)consumed);
            return false;
        }

        *out = buffer;
        *out_size = (size_t)total;

        return true;
    }

    level_t levels[PORT_WRAPPED_IMAGES][32];
    int level_count[PORT_WRAPPED_IMAGES];

    for (int i = 0; i < count; ++i)
    {
        level_count[i] = levels_of(&images[i], levels[i], 32);

        if (level_count[i] < 0)
        {
            snprintf(error, error_size, "wrapped item image format %u is not supported", images[i].dxgi);
            return false;
        }
    }

    size_t offset = 0;

    if (kind == KIND_REFLECTION_PROBES)
    {
        const int64_t total = port_wrapped_ps4_size(kind, images, count, 0);
        uint8_t* const buffer = zeroed(total > 0 ? (size_t)total : 1);
        int64_t logical = 0;

        if (!buffer)
        {
            snprintf(error, error_size, "out of memory for %lld bytes", (long long)total);
            return false;
        }

        for (int m = 0; m < level_count[0]; ++m)
        {
            const level_t& l = levels[0][m];
            const size_t size = (size_t)l.surfaces * l.width * l.height * l.unit;
            const size_t tiled = (size_t)l.surfaces * (size_t)align8(l.width) * (size_t)align8(l.height) * l.unit;

            if (offset + size > in_size || logical + (int64_t)tiled > total || !tile(in + offset, l, buffer + logical, tiled))
            {
                codx_free(buffer);
                snprintf(error, error_size, "wrapped payload is %zu bytes, its images need more", in_size);
                return false;
            }

            offset += size;
            logical += next_pow2((int64_t)tiled);
        }

        if (nonzero(in, offset, in_size))
        {
            codx_free(buffer);
            snprintf(error, error_size, "wrapped payload has %zu unexpected trailing bytes", in_size - offset);
            return false;
        }

        *out = buffer;
        *out_size = (size_t)total;

        return true;
    }

    const int64_t single = port_wrapped_ps4_size(kind, images, count, 0);
    size_t single_payload = 0;

    for (int i = 0; i < count; ++i)
        for (int m = 0; m < level_count[i]; ++m)
            single_payload += (size_t)levels[i][m].surfaces * levels[i][m].width * levels[i][m].height * levels[i][m].unit;

    const bool pc_layout = single_payload && ((in_size % single_payload == 0 && in_size / single_payload <= (size_t)MAX_PASSES) ||
                                              (in_size > single_payload && !nonzero(in, single_payload, in_size)));

    if (single > 0 && !pc_layout && in_size % (size_t)single == 0 && in_size / (size_t)single <= (size_t)MAX_PASSES)
    {
        *out = (uint8_t*)codx_malloc(in_size);

        if (!*out)
        {
            snprintf(error, error_size, "out of memory for %zu bytes", in_size);
            return false;
        }

        memcpy(*out, in, in_size);
        *out_size = in_size;

        return true;
    }

    size_t passes = 1;

    if (kind == KIND_PROBE_VOLUME && single_payload)
    {
        passes = in_size / single_payload;
        passes = passes < 1 ? 1 : passes > (size_t)MAX_PASSES ? (size_t)MAX_PASSES : passes;
    }

    const size_t capacity = (size_t)(single > 0 ? single : 1) * passes;
    uint8_t* const buffer = zeroed(capacity);
    size_t used = 0;
    size_t single_in = 0;
    int pass = 0;

    if (!buffer)
    {
        snprintf(error, error_size, "out of memory for %zu bytes", capacity);
        return false;
    }

    bool short_payload = false;

    do
    {
        for (int i = 0; i < count && !short_payload; ++i)
            for (int m = 0; m < level_count[i]; ++m)
            {
                const level_t& l = levels[i][m];
                const size_t size = (size_t)l.surfaces * l.width * l.height * l.unit;
                const size_t tiled = (size_t)l.surfaces * (size_t)align8(l.width) * (size_t)align8(l.height) * l.unit;

                if (offset + size > in_size)
                {
                    short_payload = true;
                    break;
                }

                if (used + tiled > capacity || !tile(in + offset, l, buffer + used, tiled))
                {
                    codx_free(buffer);
                    snprintf(error, error_size, "wrapped item tiling failed");
                    return false;
                }

                used += tiled;
                offset += size;
            }

        if (!pass)
            single_in = offset;

        ++pass;
    } while (!short_payload && kind == KIND_PROBE_VOLUME && single_in > 0 && offset < in_size && in_size % single_in == 0 && pass < MAX_PASSES &&
             nonzero(in, offset, in_size));

    if (short_payload || nonzero(in, offset, in_size))
    {
        codx_free(buffer);
        snprintf(error, error_size, short_payload ? "wrapped payload is %zu bytes, its images need more" : "wrapped payload has unexpected trailing bytes (%zu)",
            in_size);
        return false;
    }

    *out = buffer;
    *out_size = used;

    return true;
}

int64_t port_stream_ps4_size(const port_stream_t* stream)
{
    switch (stream->kind)
    {
    case PORT_STREAM_IMAGE:
    {
        gnm_image_t info;
        gnm_texture_t texture;
        int64_t size = 0;

        t7_gnm_image(stream->data, &info);

        if (!t7_gnm_image_texture(&info, &texture, nullptr, 0) || !t7_gnm_convert_size(&texture, stream->first_mip, stream->end_mip, &size, nullptr, 0))
            return -1;

        return size;
    }
    case PORT_STREAM_MESH:
        return stream->pc_size;
    case PORT_STREAM_SANIM:
        return port_sanim_ps4_size(stream->data);
    default:
        return stream->ps4_size;
    }
}

bool port_stream_convert(const port_stream_t* stream, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, char* error, size_t error_size)
{
    switch (stream->kind)
    {
    case PORT_STREAM_IMAGE:
    {
        gnm_image_t info;
        int64_t consumed = 0;

        t7_gnm_image(stream->data, &info);

        return t7_gnm_convert_mips(&info, in, in_size, stream->first_mip, stream->end_mip, nullptr, true, out, out_size, &consumed, error, error_size);
    }
    case PORT_STREAM_MESH:
    {
        const uint32_t count = zb_read32(stream->data + 4);
        const uint32_t size = zb_read32(stream->data + 0x18);
        const uint32_t offset = zb_read32(stream->data + 0x20);

        if (in_size != size || out_size < in_size)
        {
            snprintf(error, error_size, "mesh payload is %zu bytes, its shared record says %u", in_size, size);
            return false;
        }

        if ((uint64_t)offset + (uint64_t)count * MESH_RECORD > in_size)
        {
            snprintf(error, error_size, "mesh vertex records run past the payload");
            return false;
        }

        static const int fields[2] = { 8, 12 };

        if (out != in)
            memcpy(out, in, in_size);

        port_repack_normals(out, offset, MESH_RECORD, count, fields, 2);

        return true;
    }
    case PORT_STREAM_SANIM:
        return port_sanim_relayout(stream->data, in, in_size, out, out_size, error, error_size);
    default:
    {
        uint8_t* converted;
        size_t converted_size;

        if (!port_wrapped_convert(stream->wrapped_kind, stream->images, stream->image_count, in, in_size, &converted, &converted_size, error, error_size))
            return false;

        if (converted_size > out_size)
        {
            codx_free(converted);
            snprintf(error, error_size, "wrapped item converted to %zu bytes, %zu available", converted_size, out_size);
            return false;
        }

        parallel_copy(out, converted, converted_size);
        codx_free(converted);

        return true;
    }
    }
}
