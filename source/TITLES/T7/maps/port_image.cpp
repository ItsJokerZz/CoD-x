#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/gnm.hpp"

#include <stdio.h>

static constexpr uint32_t PC_IMAGE = 264;
static constexpr uint32_t PS4_IMAGE = 304;
static constexpr uint32_t PC_KLF_ROOT = 168;
static constexpr uint32_t PS4_KLF_ROOT = 152;
static constexpr uint32_t PC_KLF_ELEMENT = 496;
static constexpr uint32_t PS4_KLF_ELEMENT = 488;
static constexpr int STREAMED_PARTS = 4;
static constexpr uint32_t PART_SIZE = 40;

bool port_image_struct_reads(const port_t* p, uint32_t asset, zb_vec_t<uint32_t>* out)
{
    out->count = 0;

    uint32_t reg_count;
    uint32_t read_count;
    const pcwalk_registration_t* const regs = port_registrations(p, asset, &reg_count);
    const pcwalk_span_t* const reads = port_reads(p, asset, &read_count);

    for (uint32_t r = 0; r < reg_count; ++r)
    {
        if (regs[r].type != PORT_IMAGE)
            continue;

        for (uint32_t i = read_count; i--;)
        {
            if (reads[i].file >= regs[r].file)
                continue;

            if (port_same_at(&reads[i], &regs[r]) && reads[i].size == PC_IMAGE)
            {
                if (!zb_push(out, i))
                    return false;
                break;
            }
        }
    }

    for (uint32_t i = 1; i < out->count; ++i)
    {
        const uint32_t v = out->items[i];
        uint32_t j = i;

        while (j && out->items[j - 1] > v)
        {
            out->items[j] = out->items[j - 1];
            --j;
        }

        out->items[j] = v;
    }

    return true;
}

bool port_detect_ps4_origin(port_t* p)
{
    zb_vec_t<uint32_t> structs = {};
    uint32_t ps4_sized = 0;
    uint32_t pc_sized = 0;

    for (uint32_t a = 0; a < p->walk->asset_count; ++a)
    {
        if (!port_image_struct_reads(p, a, &structs))
        {
            zb_vec_free(&structs);
            return false;
        }

        uint32_t read_count;
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        for (uint32_t k = 0; k < structs.count; ++k)
        {
            gnm_image_t info;

            t7_gnm_image(p->zone + reads[structs.items[k]].file, &info);

            if (info.reference || info.streamed || info.pixels_pointer != PORT_INLINE || !info.pixels_size || !t7_gnm_known_dxgi(info.dxgi))
                continue;

            char error[GNM_ERROR_SIZE];
            gnm_texture_t texture;
            int64_t ps4 = 0;

            if (!t7_gnm_image_texture(&info, &texture, error, sizeof(error)) || !t7_gnm_convert_size(&texture, 0, info.levels, &ps4, error, sizeof(error)))
                continue;

            const int64_t pc = t7_gnm_pc_size(&info, 0, info.levels, nullptr, true);

            if (ps4 == pc)
                continue;

            if (info.pixels_size == (uint64_t)ps4)
                ++ps4_sized;
            else if (info.pixels_size == (uint64_t)pc)
                ++pc_sized;
        }
    }

    zb_vec_free(&structs);

    p->ps4_origin = ps4_sized >= 8 && ps4_sized > pc_sized;

    return true;
}

static bool texture_total(const gnm_texture_t* texture, int64_t* total, char* error, size_t error_size)
{
    gnm_mip_t mips[GNM_MAX_MIPS];
    int count = 0;

    return t7_gnm_layout(texture, mips, GNM_MAX_MIPS, &count, total, error, error_size);
}

static bool streamed_parts(port_t* p, zb_rewrite_t* rw, const uint8_t* pc, const gnm_image_t* info, const gnm_texture_t* texture, uint8_t out[160])
{
    memset(out, 0, 160);

    if (!info->parts)
        return true;

    gnm_mip_t mips[GNM_MAX_MIPS];
    int count = 0;
    int64_t total = 0;
    char error[GNM_ERROR_SIZE];

    if (!t7_gnm_layout(texture, mips, GNM_MAX_MIPS, &count, &total, error, sizeof(error)))
        return zb_rw_fail(rw, "%s", error);

    const int slices = t7_gnm_array_slices(texture);
    int previous = 0;

    for (int part = 0; part < info->parts && part < STREAMED_PARTS; ++part)
    {
        const uint8_t* const src = pc + PART_SIZE * (uint32_t)part;
        const uint32_t level_count_and_size = zb_read32(src);
        const int cumulative = (int)(level_count_and_size & 0xF);
        const uint64_t key = zb_read64(src + 8);
        int64_t ps4_cumulative = 0;
        const int from = info->levels - cumulative > 0 ? info->levels - cumulative : 0;

        for (int m = from; m < count; ++m)
            ps4_cumulative += slices * mips[m].size_per_slice;

        zb_write32(out + PART_SIZE * (uint32_t)part, (uint32_t)(ps4_cumulative << 4) | (uint32_t)cumulative);
        memcpy(out + PART_SIZE * (uint32_t)part + 4, src + 4, 4);
        zb_write64(out + PART_SIZE * (uint32_t)part + 8, key);
        memcpy(out + PART_SIZE * (uint32_t)part + 16, src + 16, PART_SIZE - 16);

        const int first = info->levels - cumulative;
        const int end = info->levels - previous;

        previous = cumulative;

        if (!key || first < 0 || end <= first || !t7_gnm_known_dxgi(info->dxgi))
            continue;

        port_stream_t s;

        memset(&s, 0, sizeof(s));
        s.key = key;
        s.kind = PORT_STREAM_IMAGE;
        s.first_mip = first;
        s.end_mip = end;
        memcpy(s.data, pc, PORT_IMAGE_STRUCT);
        s.pc_size = t7_gnm_pc_size(info, first, end, nullptr, true);
        s.ps4_size = port_stream_ps4_size(&s);

        if (p->ps4_origin && (int64_t)(level_count_and_size >> 4) == ps4_cumulative && from < info->levels &&
            ps4_cumulative != t7_gnm_pc_size(info, from, info->levels, nullptr, true))
        {
            s.passthrough = true;
            s.pc_size = s.ps4_size;
        }

        if (!port_add_stream(p, &s))
            return zb_rw_fail(rw, "out of memory for streams");
    }

    return true;
}

static constexpr uint64_t GENERATED_MINIMUM = 64 * 1024;

struct pixel_generator_t
{
    zb_generator_t generator;
    gnm_image_t    info;
    gnm_texture_t  texture;
    const uint8_t* pixels;
    size_t         pixel_size;
    int            end_mip;
    bool           whole;
};

static bool pixel_tile(const pixel_generator_t* g, uint8_t* out, uint64_t size, char* error, size_t error_size)
{
    int64_t consumed = 0;

    return t7_gnm_convert_mips(&g->info, g->pixels, g->pixel_size, 0, g->end_mip, g->whole ? nullptr : &g->texture, g->whole, out, (size_t)size, &consumed, error,
        error_size);
}

static bool pixel_fill(const zb_generator_t* generator, uint8_t* out, uint64_t size)
{
    char error[GNM_ERROR_SIZE];

    return pixel_tile((const pixel_generator_t*)generator, out, size, error, sizeof(error));
}

static bool zero_fill_after(const uint8_t* data, uint64_t from, uint64_t size)
{
    for (uint64_t i = from; i < size; ++i)
        if (data[i])
            return false;

    return true;
}

static bool pixel_piece(zb_rewrite_t* rw, const pcwalk_span_t* read, const gnm_image_t* info, int end_mip, const gnm_texture_t* texture, bool whole,
    bool deferred, bool passthrough)
{
    char error[GNM_ERROR_SIZE];
    int64_t size = 0;
    gnm_texture_t own;
    const gnm_texture_t* t = texture;

    if (whole)
    {
        if (!t7_gnm_image_texture(info, &own, error, sizeof(error)))
            return zb_rw_fail(rw, "%s", error);

        t = &own;
    }

    if (!t7_gnm_convert_size(t, 0, end_mip, &size, error, sizeof(error)))
        return zb_rw_fail(rw, "%s", error);

    const int64_t pc_size = t7_gnm_pc_size(info, 0, end_mip, whole ? nullptr : texture, whole);
    const bool padded_pc = t7_gnm_texel_bytes(info->dxgi) == 0 && pc_size > 0 && pc_size <= size &&
                           zero_fill_after(rw->b->zone + read->file, (uint64_t)pc_size, read->size);

    if (passthrough && read->size == (uint64_t)size && size != pc_size && !padded_pc)
    {
        zb_struct_t s;

        if (!zb_struct_rebuild(&s, rw, read, (uint32_t)size, deferred))
            return false;

        memcpy(s.data, rw->b->zone + read->file, (size_t)size);
        zb_struct_map_source(&s, 0, 0, read->size ? 1u : 0u);

        return zb_struct_commit(&s);
    }

    if ((uint64_t)size >= GENERATED_MINIMUM)
    {
        pixel_generator_t* const g = (pixel_generator_t*)codx_calloc(1, sizeof(pixel_generator_t));

        if (!g)
            return zb_rw_fail(rw, "out of memory for a generated image");

        g->generator.fill = pixel_fill;
        g->info = *info;
        g->texture = *t;
        g->pixels = rw->b->zone + read->file;
        g->pixel_size = (size_t)read->size;
        g->end_mip = end_mip;
        g->whole = whole;
        g->generator.size = (uint64_t)size;

        uint8_t* const check = (uint8_t*)codx_malloc((size_t)size);
        const bool valid = check && pixel_tile(g, check, (uint64_t)size, error, sizeof(error));

        codx_free(check);

        if (!valid)
        {
            codx_free(g);
            return zb_rw_fail(rw, "%s", check ? error : "out of memory checking a generated image");
        }

        zb_struct_t s;

        if (!zb_struct_generate(&s, rw, read, (uint32_t)size, deferred, &g->generator))
            return false;

        zb_struct_map_source(&s, 0, 0, read->size ? 1u : 0u);

        return zb_struct_commit(&s);
    }

    zb_struct_t s;

    if (!zb_struct_rebuild(&s, rw, read, (uint32_t)size, deferred))
        return false;

    int64_t consumed = 0;

    if (!t7_gnm_convert_mips(info, rw->b->zone + read->file, (size_t)read->size, 0, end_mip, whole ? nullptr : texture, whole, s.data, (size_t)size, &consumed, error,
            sizeof(error)))
    {
        zb_struct_abandon(&s);
        return zb_rw_fail(rw, "%s", error);
    }

    zb_struct_map_source(&s, 0, 0, read->size ? 1u : 0u);

    return zb_struct_commit(&s);
}

bool port_image(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const struct_read = zb_rw_take_size(rw, PC_IMAGE);

    if (!struct_read)
        return false;

    const uint8_t* const pc = p->zone + struct_read->file;
    gnm_image_t info;

    t7_gnm_image(pc, &info);

    zb_struct_t image;

    if (!zb_struct_rebuild(&image, rw, struct_read, PS4_IMAGE, false) || !zb_struct_carry_pointer(&image, 248, 288) || !zb_struct_move(&image, 256, 296, 8))
        return false;

    char name[PORT_TEXT_SIZE] = "";

    if (info.name_pointer == PORT_INLINE)
    {
        const pcwalk_span_t* const name_read = zb_rw_peek(rw, 0);

        if (!name_read)
        {
            zb_struct_abandon(&image);
            return false;
        }

        snprintf(name, sizeof(name), "%s", (const char*)(p->zone + name_read->file));

        if (!zb_rw_copy(rw, 1))
        {
            zb_struct_abandon(&image);
            return false;
        }
    }

    if (info.reference)
        return zb_struct_commit(&image);

    char error[GNM_ERROR_SIZE];
    gnm_texture_t texture;
    gnm_texture_t low;
    int64_t total = 0;
    int64_t low_total = 0;
    const bool has_low = info.low_pointer || info.low_size;

    if (!t7_gnm_image_texture(&info, &texture, error, sizeof(error)) || !texture_total(&texture, &total, error, sizeof(error)) ||
        (has_low && (!t7_gnm_image_low_texture(&info, &low, error, sizeof(error)) || !texture_total(&low, &low_total, error, sizeof(error)))))
    {
        zb_struct_abandon(&image);
        return zb_rw_fail(rw, "image '%s': %s", name, error);
    }

    uint8_t parts[160];

    if (!streamed_parts(p, rw, pc, &info, &texture, parts))
    {
        zb_struct_abandon(&image);
        return false;
    }

    uint8_t header[GNM_HEADER_SIZE];

    zb_struct_write(&image, 0, parts, sizeof(parts));
    zb_struct_move(&image, 160, 160, 8);
    t7_gnm_header(&texture, header);
    zb_struct_write(&image, 168, header, GNM_HEADER_SIZE);

    if (has_low)
    {
        t7_gnm_header(&low, header);
        zb_struct_write(&image, 200, header, GNM_HEADER_SIZE);
    }

    zb_struct_move(&image, 184, 232, 4);
    const bool delayed = p->map_zone;

    zb_struct_u8(&image, 236, delayed ? 1 : 0);
    zb_struct_u8(&image, 237, 0);
    zb_struct_u16(&image, 238, (uint16_t)info.width);
    zb_struct_u16(&image, 240, (uint16_t)info.height);
    zb_struct_u16(&image, 242, (uint16_t)(info.map_type == 1 && info.category == 2 ? 0 : info.depth));
    zb_struct_u8(&image, 244, 0);
    zb_struct_u8(&image, 245, 1);
    zb_struct_move(&image, 208, 248, 4);
    zb_struct_carry_pointer(&image, 216, 256);
    zb_struct_carry_pointer(&image, 224, 264);

    if (info.pixels_size)
        zb_struct_u32(&image, 272, (uint32_t)total);

    if (info.low_size)
        zb_struct_u32(&image, 276, (uint32_t)low_total);

    zb_struct_u32(&image, 280, (uint32_t)texture.format.ps4);

    if (!zb_struct_commit(&image))
        return false;

    if (!info.streamed && info.pixels_pointer == PORT_INLINE && info.pixels_size)
    {
        const pcwalk_span_t* const pixels = zb_rw_take_size(rw, info.pixels_size);

        if (!pixels || !pixel_piece(rw, pixels, &info, info.levels, nullptr, true, info.category != 5 && delayed, p->ps4_origin))
            return false;
    }
    else if (info.pixels_pointer != 0 && info.pixels_pointer != PORT_INLINE && !info.streamed)
    {
        port_warn(p, "image '%s': pixel data is shared with another image (kept)", name);
    }

    if (info.low_pointer == PORT_INLINE && info.low_size)
    {
        const pcwalk_span_t* const pixels = zb_rw_take_size(rw, info.low_size);

        if (!pixels || !pixel_piece(rw, pixels, &info, 1, &low, false, false, p->ps4_origin))
            return false;
    }

    return !rw->failed;
}

static bool image_pointer(port_t* p, zb_rewrite_t* rw, uint64_t value)
{
    if (value == PORT_INLINE || value == PORT_INLINE_ALIAS)
        return port_image(p, rw);

    return true;
}

static bool klf_buffer(port_t* p, zb_rewrite_t* rw, uint64_t buffer)
{
    if (port_q(p, buffer) != PORT_INLINE)
        return true;

    const uint64_t size = (uint64_t)port_d(p, buffer + 8) * port_d(p, buffer + 12);

    return !size || zb_rw_copy_checked(rw, size);
}

static bool klf(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const root_read = zb_rw_take_size(rw, PC_KLF_ROOT);

    if (!root_read)
        return false;

    const uint64_t root = root_read->file;
    zb_struct_t s;

    if (!zb_struct_rebuild(&s, rw, root_read, PS4_KLF_ROOT, false) || !zb_struct_move(&s, 0, 0, 48) || !zb_struct_move(&s, 88, 80, 16) ||
        !zb_struct_move(&s, 144, 128, 24) || !zb_struct_commit(&s))
        return false;

    if (port_q(p, root) == PORT_INLINE && !zb_rw_copy(rw, 1))
        return false;

    const uint32_t elements = port_w(p, root + 144);
    const uint32_t second = port_w(p, root + 146);

    if (port_q(p, root + 8) && elements)
    {
        const pcwalk_span_t* const element_read = zb_rw_take_size(rw, (uint64_t)PC_KLF_ELEMENT * elements);

        if (!element_read || !zb_struct_rebuild(&s, rw, element_read, PS4_KLF_ELEMENT * elements, false))
            return false;

        for (uint32_t i = 0; i < elements; ++i)
        {
            zb_struct_move(&s, PC_KLF_ELEMENT * i, PS4_KLF_ELEMENT * i, 440);
            zb_struct_move(&s, PC_KLF_ELEMENT * i + 480, PS4_KLF_ELEMENT * i + 472, 16);
        }

        if (!zb_struct_commit(&s))
            return false;

        for (uint32_t i = 0; i < elements; ++i)
        {
            const uint64_t element = element_read->file + (uint64_t)PC_KLF_ELEMENT * i;

            if (port_q(p, element) == PORT_INLINE && !zb_rw_copy(rw, 1))
                return false;

            if (!klf_buffer(p, rw, element + 424) || !image_pointer(p, rw, port_q(p, element + 480)))
                return false;
        }
    }

    if (port_q(p, root + 16) == PORT_INLINE && elements && !zb_rw_copy(rw, 1))
        return false;

    if (port_q(p, root + 24) == PORT_INLINE && second && !zb_rw_copy(rw, 1))
        return false;

    return klf_buffer(p, rw, root + 32) && klf_buffer(p, rw, root + 88) && image_pointer(p, rw, port_q(p, root + 152));
}

static bool texture_combo(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const root_read = zb_rw_take_size(rw, 128);
    zb_struct_t s;

    if (!root_read || !zb_struct_rebuild(&s, rw, root_read, 128, false) || !zb_struct_move(&s, 0, 0, 8) || !zb_struct_move(&s, 120, 120, 8) ||
        !zb_struct_commit(&s))
        return false;

    if (port_q(p, root_read->file) == PORT_INLINE && !zb_rw_copy(rw, 1))
        return false;

    while (!zb_rw_done(rw))
        if (!zb_rw_take(rw))
            return false;

    return true;
}

bool port_image_asset(port_t* p, zb_rewrite_t* rw, int32_t type)
{
    switch (type)
    {
    case PORT_IMAGE:
        return port_image(p, rw);
    case PORT_KLF:
        return klf(p, rw);
    default:
        return texture_combo(p, rw);
    }
}
