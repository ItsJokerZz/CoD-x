#include "TITLES/T7/maps/port.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdio.h>

static constexpr uint32_t WORLD_SIZE = 8256;
static constexpr int KIND_SST = 2;
static constexpr int MATERIAL_SIZE = 672;

struct world_t
{
    port_t*       p;
    zb_rewrite_t* rw;
    char          label[PORT_TEXT_SIZE];
};

static uint64_t q(world_t* w, uint64_t at)
{
    return port_q(w->p, at);
}

static uint32_t d(world_t* w, uint64_t at)
{
    return port_d(w->p, at);
}

static uint16_t h(world_t* w, uint64_t at)
{
    return port_w(w->p, at);
}

static bool peek(world_t* w, const char* role, uint64_t size, uint8_t kind, const pcwalk_span_t** out)
{
    const pcwalk_span_t* const read = zb_rw_peek(w->rw, 0);

    if (!read)
        return zb_rw_fail(w->rw, "%s: %s expected, no PC reads left", w->label, role);

    if (read->kind != kind || (size != ZB_NO_FILE && read->size != size))
        return zb_rw_fail(w->rw, "%s: %s expected (kind %u, %llu bytes); PC read %u is (kind %u, %llu bytes)", w->label, role, kind, (unsigned long long)size,
            w->rw->position, read->kind, (unsigned long long)read->size);

    *out = read;

    return true;
}

static bool copy(world_t* w, const char* role, uint64_t size, uint64_t* at)
{
    *at = ZB_NO_FILE;

    if (!size)
        return true;

    const pcwalk_span_t* read;

    if (!peek(w, role, size, PCWALK_SPAN_READ, &read))
        return false;

    *at = read->file;

    return zb_rw_copy(w->rw, 1);
}

static bool copy_only(world_t* w, const char* role, uint64_t size)
{
    uint64_t at;

    return copy(w, role, size, &at);
}

static bool rebuild(world_t* w, const char* role, uint64_t size, uint32_t output, zb_struct_t* s, uint64_t* file)
{
    const pcwalk_span_t* read;

    if (!peek(w, role, size, PCWALK_SPAN_READ, &read))
        return false;

    *file = read->file;
    zb_rw_take(w->rw);

    return zb_struct_rebuild(s, w->rw, read, output, false);
}

static bool xstring(world_t* w, uint64_t field, const char** text)
{
    *text = nullptr;

    const uint64_t v = q(w, field);

    if (v == PORT_INLINE)
    {
        const pcwalk_span_t* read;

        if (!peek(w, "string", ZB_NO_FILE, PCWALK_SPAN_STRING, &read))
            return false;

        *text = (const char*)(w->p->zone + read->file);

        return zb_rw_copy(w->rw, 1);
    }

    uint64_t at;

    if (v && port_follow(w->p, field, &at))
        *text = (const char*)(w->p->zone + at);

    return true;
}

static bool xstring_only(world_t* w, uint64_t field)
{
    const char* text;

    return xstring(w, field, &text);
}

static const uint8_t* image_struct(world_t* w, uint64_t field)
{
    const uint64_t v = q(w, field);

    if (!v)
        return nullptr;

    if (v == PORT_INLINE || v == PORT_INLINE_ALIAS)
    {
        const pcwalk_span_t* const read = zb_rw_peek(w->rw, 0);

        return read && read->size == PORT_IMAGE_STRUCT ? w->p->zone + read->file : nullptr;
    }

    int32_t type = -1;
    const char* const name = port_referenced(w->p, field, &type);

    if (!name || type != PORT_IMAGE)
        return nullptr;

    for (uint32_t a = 0; a < w->p->walk->asset_count; ++a)
    {
        uint32_t reg_count;
        uint32_t read_count;
        const pcwalk_registration_t* const regs = port_registrations(w->p, a, &reg_count);
        const pcwalk_span_t* const reads = port_reads(w->p, a, &read_count);

        for (uint32_t r = 0; r < reg_count; ++r)
        {
            if (regs[r].type != PORT_IMAGE || strcmp(port_registration_name(w->p, &regs[r]), name))
                continue;

            for (uint32_t i = read_count; i--;)
                if (reads[i].file < regs[r].file && port_same_at(&reads[i], &regs[r]) && reads[i].size == PORT_IMAGE_STRUCT)
                    return w->p->zone + reads[i].file;
        }
    }

    return nullptr;
}

static bool image_pointer(world_t* w, uint64_t field)
{
    const uint64_t v = q(w, field);

    return (v != PORT_INLINE && v != PORT_INLINE_ALIAS) || port_image(w->p, w->rw);
}

static bool material_pointer(world_t* w, uint64_t field)
{
    const uint64_t v = q(w, field);

    if (v != PORT_INLINE && v != PORT_INLINE_ALIAS)
        return true;

    const pcwalk_span_t* first;

    if (!peek(w, "material", MATERIAL_SIZE, PCWALK_SPAN_READ, &first))
        return false;

    uint32_t end;
    const pcwalk_registration_t* reg;

    if (!port_nested_end(w->p, w->rw, PORT_MATERIAL, &end, &reg))
        return false;

    if (!port_material(w->p, w->rw))
        return false;

    if (w->rw->position != end)
        return zb_rw_fail(w->rw, "%s: embedded material '%s' converted to read %u, it ends at %u", w->label, port_registration_name(w->p, reg), w->rw->position, end);

    return true;
}

static bool xmodel_pointer(world_t* w, uint64_t field)
{
    const uint64_t v = q(w, field);

    if (v != PORT_INLINE && v != PORT_INLINE_ALIAS)
        return true;

    uint32_t end;
    const pcwalk_registration_t* reg;

    if (!port_nested_end(w->p, w->rw, PORT_XMODEL, &end, &reg))
        return false;

    if (!port_nested(w->p, w->rw, PORT_XMODEL, end))
        return false;

    if (w->rw->position != end)
        return zb_rw_fail(w->rw, "%s: embedded model '%s' converted to read %u, it ends at %u", w->label, port_registration_name(w->p, reg), w->rw->position, end);

    return true;
}

static bool wrapped(world_t* w, zb_struct_t* s, uint32_t at, uint64_t record, const uint8_t* const* images, int image_count)
{
    port_t* const p = w->p;
    const uint64_t key = q(w, record + 8);
    const int kind = port_b(p, record + 48);
    const int location = port_b(p, record + 49);
    const uint32_t size = d(w, record + 52);
    const char* name;

    if (!xstring(w, record + 40, &name))
        return false;

    port_wrapped_image_t dims[PORT_WRAPPED_IMAGES];
    bool have = kind == KIND_SST;

    if (!have)
    {
        have = image_count > 0 && image_count <= PORT_WRAPPED_IMAGES;

        for (int i = 0; have && i < image_count; ++i)
        {
            if (!images[i])
                have = false;
            else
                port_wrapped_image(images[i], &dims[i]);
        }
    }

    int64_t ps4_size = size;

    if (have)
    {
        ps4_size = port_wrapped_ps4_size(kind, dims, kind == KIND_SST ? 0 : image_count, size);

        if (ps4_size < 0)
            return zb_rw_fail(w->rw, "%s: wrapped item '%s' has an unsupported image format", w->label, name ? name : "");

        if (location != 0 && ps4_size < (int64_t)size)
            ps4_size = size;
    }
    else
    {
        port_warn(p, "%s: wrapped item '%s' has no image dimensions; its logical size is kept", w->label, name ? name : "");
    }

    if (location == 0)
    {
        if (q(w, record + 56))
        {
            const pcwalk_span_t* data;

            if (!peek(w, "wrapped payload", size, PCWALK_SPAN_READ, &data))
                return false;

            zb_rw_take(w->rw);

            uint8_t* blob = nullptr;
            size_t blob_size = 0;

            if (have)
            {
                char error[ZB_LINE_SIZE];

                if (!port_wrapped_convert(kind, dims, kind == KIND_SST ? 0 : image_count, p->zone + data->file, (size_t)data->size, &blob, &blob_size, error,
                        sizeof(error)))
                    return zb_rw_fail(w->rw, "%s: wrapped item '%s': %s", w->label, name ? name : "", error);
            }
            else
            {
                blob = (uint8_t*)codx_malloc(data->size ? (size_t)data->size : 1);

                if (!blob)
                    return zb_rw_fail(w->rw, "out of memory");

                memcpy(blob, p->zone + data->file, (size_t)data->size);
                blob_size = (size_t)data->size;
            }

            zb_struct_t payload;

            if (!zb_struct_rebuild(&payload, w->rw, data, (uint32_t)blob_size, false))
            {
                codx_free(blob);
                return false;
            }

            zb_struct_write(&payload, 0, blob, (uint32_t)blob_size);
            codx_free(blob);
            zb_struct_map_source(&payload, 0, 0, kind == KIND_SST ? size : 1u);

            if (!zb_struct_commit(&payload))
                return false;

            ps4_size = (int64_t)blob_size;
        }
    }

    if (have && key)
    {
        port_stream_t stream;

        memset(&stream, 0, sizeof(stream));
        stream.key = key;
        stream.kind = PORT_STREAM_WRAPPED;
        stream.wrapped_kind = (uint8_t)kind;

        if (kind != KIND_SST)
        {
            stream.image_count = (uint8_t)image_count;
            memcpy(stream.images, dims, sizeof(dims));
        }

        stream.pc_size = size;
        stream.ps4_size = ps4_size;

        if (!port_add_stream(p, &stream))
            return zb_rw_fail(w->rw, "out of memory for streams");
    }

    if (s)
    {
        zb_struct_u64(s, at + 8, key);
        zb_struct_u32(s, at + 52, (uint32_t)ps4_size);
    }

    return true;
}

static bool sst(world_t* w)
{
    zb_struct_t s;
    uint64_t file;

    if (!rebuild(w, "shadow tree", 144, 136, &s, &file) || !zb_struct_move(&s, 0, 0, 128) || !zb_struct_move(&s, 136, 128, 8))
        return false;

    bool ok = true;

    if (q(w, file + 64))
        ok = copy_only(w, "shadow tree u32 a", 4ull * d(w, file + 84));

    if (ok && q(w, file + 72))
        ok = copy_only(w, "shadow tree u32 b", 4ull * d(w, file + 84));

    ok = ok && wrapped(w, &s, 0, file, nullptr, 0);

    if (!ok)
    {
        zb_struct_abandon(&s);
        return false;
    }

    if (!zb_struct_commit(&s))
        return false;

    if (q(w, file + 136) == PORT_INLINE)
    {
        zb_struct_t gpu;
        uint64_t buffer;

        if (!rebuild(w, "GPU buffer", 56, 48, &gpu, &buffer) || !zb_struct_move(&gpu, 0, 0, 48) || !zb_struct_commit(&gpu))
            return false;

        if (q(w, buffer) == PORT_INLINE && !copy_only(w, "GPU buffer data", (uint64_t)d(w, buffer + 8) * d(w, buffer + 12)))
            return false;
    }

    return true;
}

static bool volume(world_t* w, uint64_t v)
{
    for (int k = 0; k < 4; ++k)
        if (q(w, v + 1056 + 112ull * k + 104) == PORT_INLINE && !sst(w))
            return false;

    for (int k = 0; k < 4; ++k)
    {
        const uint64_t s = v + 1504 + 48ull * k;

        if (q(w, s + 24) == PORT_INLINE && !copy_only(w, "sst min/max", 2ull * d(w, s + 16)))
            return false;

        if (!image_pointer(w, s + 32))
            return false;
    }

    if (q(w, v + 1704) && !copy_only(w, "volume u16 +1704", 2ull * d(w, v + 1696)))
        return false;

    for (int k = 0; k < 4; ++k)
    {
        const uint64_t s = v + 1712 + 40ull * k;
        const uint8_t* const image = image_struct(w, s + 8);

        if (!image_pointer(w, s + 8))
            return false;

        if (q(w, s + 16) == PORT_INLINE)
        {
            const uint32_t n = d(w, s + 32) + 1;
            zb_struct_t b;
            uint64_t probes;

            if (!rebuild(w, "reflection probes", 328ull * n, 336 * n, &b, &probes))
                return false;

            const uint8_t* const source = w->p->zone + probes;

            for (uint32_t j = 0; j < n; ++j)
            {
                const uint32_t pc = 328 * j;
                const uint32_t ps4 = 336 * j;

                zb_struct_move(&b, pc, ps4, 320);
                zb_struct_write(&b, ps4 + 320, source + pc + 312, 8);
                zb_struct_write(&b, ps4 + 328, source + pc + 320, 2);
                zb_struct_write(&b, ps4 + 330, source + pc + 320, 2);
                zb_struct_move(&b, pc + 324, ps4 + 332, 4);
            }

            if (!zb_struct_commit(&b))
                return false;
        }

        if (q(w, s + 24) == PORT_INLINE && !copy_only(w, "reflection probe array", 604ull * d(w, s + 36)))
            return false;

        if (q(w, s) == PORT_INLINE)
        {
            zb_struct_t b;
            uint64_t record;
            const uint8_t* images[1] = { image };

            if (!rebuild(w, "wrapped record", 64, 64, &b, &record) || !zb_struct_move_all(&b))
                return false;

            if (!wrapped(w, &b, 0, record, images, 1))
            {
                zb_struct_abandon(&b);
                return false;
            }

            if (!zb_struct_commit(&b))
                return false;
        }
    }

    for (int k = 0; k < 4; ++k)
    {
        const uint64_t s = v + 1872 + 32ull * k;
        const uint8_t* images[3];

        for (int j = 0; j < 3; ++j)
        {
            images[j] = image_struct(w, s + 8ull * j);

            if (!image_pointer(w, s + 8ull * j))
                return false;
        }

        if (q(w, s + 24) == PORT_INLINE)
        {
            zb_struct_t b;
            uint64_t record;

            if (!rebuild(w, "wrapped record", 64, 64, &b, &record) || !zb_struct_move_all(&b))
                return false;

            if (!wrapped(w, &b, 0, record, images, 3))
            {
                zb_struct_abandon(&b);
                return false;
            }

            if (!zb_struct_commit(&b))
                return false;
        }
    }

    for (int k = 0; k < 4; ++k)
    {
        const uint64_t s = v + 2000 + 24ull * k;

        if (!xmodel_pointer(w, s))
            return false;

        if (q(w, s + 16) != PORT_INLINE)
            continue;

        zb_struct_t b;
        uint64_t record;

        if (!rebuild(w, "skybox record", 72, 72, &b, &record) || !zb_struct_move_all(&b))
            return false;

        const uint8_t* images[1] = { image_struct(w, record) };

        if (!image_pointer(w, record) || !wrapped(w, &b, 8, record + 8, images, 1))
        {
            zb_struct_abandon(&b);
            return false;
        }

        if (!zb_struct_commit(&b))
            return false;
    }

    for (int k = 0; k < 4; ++k)
    {
        const uint64_t s = v + 2096 + 16ull * k;

        if (q(w, s + 8) != PORT_INLINE)
            continue;

        const uint32_t n = d(w, s);
        uint64_t grids;

        if (!copy(w, "grids", 80ull * n, &grids))
            return false;

        for (uint32_t j = 0; j < n && grids != ZB_NO_FILE; ++j)
        {
            const uint64_t f = grids + 80ull * j;

            if (q(w, f + 48) && !copy_only(w, "grid cells", 12ull * h(w, f + 40) * h(w, f + 42) * h(w, f + 44)))
                return false;

            if (q(w, f + 64))
            {
                const uint16_t m = h(w, f + 56);
                uint64_t children;

                if (!copy(w, "grid children", 80ull * m, &children))
                    return false;

                for (uint32_t i = 0; i < m && children != ZB_NO_FILE; ++i)
                {
                    const uint64_t g = children + 80ull * i;

                    if (q(w, g + 64) && !copy_only(w, "grid child array", 16ull * d(w, g + 60)))
                        return false;
                }
            }
        }
    }

    return true;
}

static bool cell(world_t* w, uint64_t c)
{
    if (q(w, c + 32))
    {
        const uint32_t n = d(w, c + 24);
        uint64_t trees;

        if (!copy(w, "cell AABB trees", 48ull * n, &trees))
            return false;

        for (uint32_t k = 0; k < n && trees != ZB_NO_FILE; ++k)
        {
            const uint64_t f = trees + 48ull * k;

            if (q(w, f + 32) == PORT_INLINE && !copy_only(w, "cell smodel indexes", 2ull * h(w, f + 30)))
                return false;
        }
    }

    if (q(w, c + 48))
    {
        const uint32_t n = d(w, c + 40);
        uint64_t portals;

        if (!copy(w, "cell portals", 120ull * n, &portals))
            return false;

        for (uint32_t k = 0; k < n && portals != ZB_NO_FILE; ++k)
        {
            const uint64_t f = portals + 120ull * k;

            if (q(w, f + 48) == PORT_INLINE)
            {
                uint64_t inner;

                if (!copy(w, "portal cell", 56, &inner) || !cell(w, inner))
                    return false;
            }

            if (q(w, f + 56) && !copy_only(w, "portal vertices", 12ull * port_b(w->p, f + 64)))
                return false;
        }
    }

    return true;
}

static bool record192(world_t* w, uint64_t r)
{
    if (q(w, r + 32) && !copy_only(w, "record192 array40", 40ull * d(w, r + 28)))
        return false;

    if (q(w, r + 48))
    {
        const uint32_t n = d(w, r + 40);
        uint64_t array;

        if (!copy(w, "record192 array32", 32ull * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE; ++k)
            if (q(w, array + 32ull * k) && !copy_only(w, "record192 array8", 8ull * d(w, array + 32ull * k + 8)))
                return false;
    }

    if (q(w, r + 64))
    {
        const uint32_t n = d(w, r + 56);
        uint64_t array;

        if (!copy(w, "record192 array48", 48ull * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE; ++k)
        {
            const uint64_t f = array + 48ull * k;

            if (q(w, f + 8) && !copy_only(w, "record192 array48 array8", 8ull * d(w, f + 16)))
                return false;

            if (!xstring_only(w, f + 40))
                return false;
        }
    }

    if (!material_pointer(w, r + 72) || !xstring_only(w, r + 80))
        return false;

    if (q(w, r + 144))
    {
        const uint32_t n = d(w, r + 136);
        uint64_t array;

        if (!copy(w, "record192 array72", 72ull * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE; ++k)
            if (!xstring_only(w, array + 72ull * k + 64))
                return false;
    }

    return true;
}

static void scale_float(world_t* w, zb_struct_t* s, uint32_t at, uint64_t material_field)
{
    float value;

    memcpy(&value, s->data + at, 4);

    if (value == 0)
        return;

    bool ruled;

    value *= port_texel_scale(w->p, material_field, &ruled);
    memcpy(s->data + at, &value, 4);
}

static bool geometry(world_t* w, uint64_t root)
{
    const uint64_t draw = root + 600;

    if (q(w, draw + 24) && !copy_only(w, "world vertices", d(w, draw + 20)))
        return false;

    if (q(w, draw + 48))
    {
        const uint32_t size = d(w, draw + 40);
        zb_struct_t s;
        uint64_t file;

        if (!rebuild(w, "world vertex layers", size, size, &s, &file) || !zb_struct_move_all(&s))
            return false;

        static const int fields[2] = { 12, 16 };

        port_repack_normals(s.data, 0, 20, size / 20, fields, 2);

        if (!zb_struct_commit(&s))
            return false;
    }

    return !q(w, draw + 72) || copy_only(w, "world indices", 2ull * d(w, draw + 64));
}

static bool dpvs(world_t* w, uint64_t root)
{
    const uint64_t dp = root + 760;
    const uint32_t pairs[4][2] = { { 272, 8 }, { 280, 4 }, { 296, 288 }, { 304, 292 } };

    for (const auto& pr : pairs)
        if (q(w, dp + pr[0]) && !copy_only(w, "dpvs u16", 2ull * d(w, dp + pr[1])))
            return false;

    if (q(w, dp + 312))
    {
        const uint32_t n = d(w, root + 24);
        zb_struct_t s;
        uint64_t surfaces;

        if (!rebuild(w, "surfaces", 96ull * n, 96 * n, &s, &surfaces) || !zb_struct_move_all(&s))
            return false;

        for (uint32_t k = 0; k < n; ++k)
            scale_float(w, &s, 96 * k + 36, surfaces + 96ull * k + 72);

        if (!zb_struct_commit(&s))
            return false;

        for (uint32_t k = 0; k < n; ++k)
            if (!material_pointer(w, surfaces + 96ull * k + 72))
                return false;
    }

    if (q(w, dp + 320))
    {
        const uint32_t n = d(w, dp + 4);
        uint64_t instances;

        if (!copy(w, "static model instances", 152ull * n, &instances))
            return false;

        for (uint32_t k = 0; k < n && instances != ZB_NO_FILE; ++k)
        {
            const uint64_t e = instances + 152ull * k;

            if (!xmodel_pointer(w, e + 88))
                return false;

            if (q(w, e + 120) && !copy_only(w, "static model instance array", 64ull * d(w, e + 128)))
                return false;
        }
    }

    return true;
}

static bool world(world_t* w)
{
    zb_struct_t s;
    uint64_t root;

    if (!rebuild(w, "world", WORLD_SIZE, WORLD_SIZE, &s, &root) || !zb_struct_move_all(&s))
        return false;

    static const uint32_t flags[] = { 876, 892, 908, 924 };

    for (uint32_t flag : flags)
        zb_struct_u32(&s, flag, 1);

    if (!zb_struct_commit(&s))
        return false;

    if (!xstring_only(w, root) || !xstring_only(w, root + 8))
        return false;

    if (q(w, root + 40) && !copy_only(w, "stream tree nodes", 48ull * d(w, root + 32)))
        return false;

    if (q(w, root + 56) && !copy_only(w, "stream tree leaf refs", 4ull * d(w, root + 48)))
        return false;

    if (q(w, root + 224) && !copy_only(w, "array +224", 32ull * d(w, root + 220)))
        return false;

    if (q(w, root + 240))
    {
        const uint32_t volumes = d(w, root + 232);
        uint64_t array;

        if (!copy(w, "lighting volumes", 4536ull * volumes, &array))
            return false;

        for (uint32_t k = 0; k < volumes && array != ZB_NO_FILE; ++k)
            if (!volume(w, array + 4536ull * k))
                return false;
    }

    static const uint32_t arrays[][4] = { { 256, 248, 16, 0 }, { 272, 264, 424, 1 }, { 288, 280, 16, 0 }, { 304, 296, 108, 0 }, { 320, 312, 16, 0 },
        { 336, 328, 624, 0 }, { 352, 344, 16, 0 }, { 368, 360, 48, 0 }, { 384, 376, 16, 0 }, { 400, 392, 60, 0 }, { 416, 408, 16, 0 }, { 432, 424, 120, 2 },
        { 448, 440, 16, 0 }, { 464, 456, 12, 0 }, { 480, 472, 16, 0 }, { 496, 488, 48, 0 }, { 512, 504, 16, 0 }, { 528, 520, 144, 0 } };

    for (const auto& a : arrays)
    {
        if (!q(w, root + a[0]))
            continue;

        const uint32_t n = d(w, root + a[1]);
        uint64_t array;

        if (!copy(w, "world array", (uint64_t)a[2] * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE && a[3]; ++k)
        {
            const uint64_t element = array + (uint64_t)a[2] * k;

            if (a[3] == 1)
            {
                for (int j = 0; j < 4; ++j)
                    if (q(w, element + 8 + 104ull * j + 88) == PORT_INLINE && !sst(w))
                        return false;
            }
            else
            {
                for (int j = 0; j < 6; ++j)
                    if (!image_pointer(w, element + 72 + 8ull * j))
                        return false;
            }
        }
    }

    if (q(w, root + 560) == PORT_INLINE && !copy_only(w, "dpvs planes", 20ull * d(w, root + 16)))
        return false;

    if (q(w, root + 568) && !copy_only(w, "dpvs nodes", 4ull * d(w, root + 20)))
        return false;

    if (q(w, root + 592))
    {
        const uint32_t cells = d(w, root + 552);
        uint64_t array;

        if (!copy(w, "cells", 56ull * cells, &array))
            return false;

        for (uint32_t k = 0; k < cells && array != ZB_NO_FILE; ++k)
            if (!cell(w, array + 56ull * k))
                return false;
    }

    if (!image_pointer(w, root + 608) || !geometry(w, root))
        return false;

    if (q(w, root + 696) && !copy_only(w, "brush models", 64ull * d(w, root + 688)))
        return false;

    if (q(w, root + 736))
    {
        const uint32_t count = d(w, root + 732);
        uint64_t array;

        if (!copy(w, "material memory", 16ull * count, &array))
            return false;

        for (uint32_t k = 0; k < count && array != ZB_NO_FILE; ++k)
            if (!material_pointer(w, array + 16ull * k))
                return false;
    }

    if (!dpvs(w, root))
        return false;

    static const uint32_t offsets[] = { 1312, 1320, 1328, 1336 };

    for (uint32_t offset : offsets)
        if (!material_pointer(w, root + offset))
            return false;

    if (q(w, root + 1352) && !copy_only(w, "occluders", 68ull * d(w, root + 1344)))
        return false;

    static const uint32_t forty[2][2] = { { 1376, 1368 }, { 1392, 1388 } };

    for (const auto& pr : forty)
    {
        if (!q(w, root + pr[0]))
            continue;

        const uint32_t n = d(w, root + pr[1]);
        uint64_t array;

        if (!copy(w, "array40", 40ull * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE; ++k)
        {
            const uint64_t element = array + 40ull * k;

            if (q(w, element + 8) && !copy_only(w, "array40 data", d(w, element)))
                return false;

            if (q(w, element + 32) && !copy_only(w, "array40 records", 40ull * d(w, element + 24)))
                return false;
        }
    }

    if (q(w, root + 1408))
    {
        const uint32_t n = d(w, root + 1400);
        uint64_t array;

        if (!copy(w, "records +1408", 8ull * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE; ++k)
        {
            const uint64_t v = q(w, array + 8ull * k);

            if (v == PORT_INLINE || v == PORT_INLINE_ALIAS)
                return zb_rw_fail(w->rw, "%s: inline world +1408 records are not supported", w->label);
        }
    }

    static const uint32_t more[][3] = { { 1424, 1416, 20 }, { 1440, 1432, 84 }, { 1456, 1448, 360 }, { 1472, 1464, 16 } };

    for (const auto& a : more)
        if (q(w, root + a[0]) && !copy_only(w, "world array", (uint64_t)a[2] * d(w, root + a[1])))
            return false;

    if (q(w, root + 1488))
    {
        const uint32_t n = d(w, root + 1480);
        zb_struct_t b;
        uint64_t decals;

        if (!rebuild(w, "decals", 184ull * n, 184 * n, &b, &decals) || !zb_struct_move_all(&b))
            return false;

        for (uint32_t k = 0; k < n; ++k)
            scale_float(w, &b, 184 * k + 168, decals + 184ull * k + 152);

        if (!zb_struct_commit(&b))
            return false;

        for (uint32_t k = 0; k < n; ++k)
            if (!material_pointer(w, decals + 184ull * k + 152))
                return false;
    }

    if (!image_pointer(w, root + 1496))
        return false;

    if (q(w, root + 1512))
    {
        const uint32_t n = d(w, root + 1508);
        uint64_t array;

        if (!copy(w, "records 192", 192ull * n, &array))
            return false;

        for (uint32_t k = 0; k < n && array != ZB_NO_FILE; ++k)
            if (!record192(w, array + 192ull * k))
                return false;
    }

    static const uint32_t tail[][3] = { { 5656, 5648, 64 }, { 5672, 5664, 144 }, { 5688, 5680, 144 }, { 6984, 6976, 384 }, { 7000, 6992, 464 },
        { 7016, 7008, 464 }, { 7048, 7040, 64 }, { 7064, 7056, 144 }, { 7080, 7072, 144 }, { 8184, 8176, 336 }, { 8200, 8192, 688 }, { 8216, 8208, 688 },
        { 8232, 8224, 164 }, { 8248, 8240, 164 } };

    for (const auto& a : tail)
        if (q(w, root + a[0]) && !copy_only(w, "world array", (uint64_t)a[2] * d(w, root + a[1])))
            return false;

    return true;
}

bool port_world(port_t* p, zb_rewrite_t* rw)
{
    world_t w;
    const char* const name = zb_pc_name(p->b, rw->pc);

    w.p = p;
    w.rw = rw;
    snprintf(w.label, sizeof(w.label), "gfx_map '%s'", name ? name : "");

    if (!world(&w))
        return false;

    uint32_t count;
    const pcwalk_span_t* const deferred = zb_deferred(p->b, rw->pc, &count);

    for (uint32_t i = 0; i < count; ++i)
        if (!zb_rw_copy_deferred_span(rw, &deferred[i]))
            return false;

    return zb_rw_finish(rw);
}
