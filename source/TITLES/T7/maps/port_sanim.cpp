#include "TITLES/T7/maps/port.hpp"
#include "SHARED/memory/arena.hpp"
#include "TITLES/T7/maps/gnm.hpp"
#include "TITLES/T7/maps/xpak.hpp"

#include <stdio.h>

static constexpr uint32_t PC_TEXTURE = 136;
static constexpr uint32_t PS4_TEXTURE = 208;
static constexpr uint32_t PC_LAYOUT_AT = 0x58;
static constexpr uint32_t PS4_LAYOUT_AT = 0xA0;
static constexpr uint32_t LAYOUT_FIELDS = 12;
static constexpr uint32_t LAYOUT_BYTES = LAYOUT_FIELDS * 4;
static constexpr uint32_t KEY_AT = 8;
static constexpr uint32_t SIZE_AT = 0x34;
static constexpr uint32_t INLINE_AT = 0x38;
static constexpr uint32_t KEPT_PREFIX = 0x40;
static constexpr uint32_t FORMAT_AT = PC_LAYOUT_AT + 36;
static constexpr uint32_t PC_FORMAT = 10;
static constexpr uint32_t MINIMUM_PITCH = 8;
static constexpr int KEY_TAG = 7;

struct sanim_layout_t
{
    uint32_t width;
    uint32_t frames;
    uint32_t base_row;
    uint32_t frame_row;
    uint32_t second_row;
    uint32_t second_block;
    uint32_t size;
    uint32_t pc_base;
    uint32_t pc_frame_row;
    uint32_t pc_second_row;
    uint32_t pc_second_block;
    uint32_t format;
    uint32_t second_format;
};

static uint32_t align_up(uint32_t value, uint32_t to)
{
    return (value + to - 1) / to * to;
}

static uint32_t gcd(uint32_t a, uint32_t b)
{
    while (b)
    {
        const uint32_t t = a % b;
        a = b;
        b = t;
    }

    return a;
}

static uint32_t block_texel(uint32_t format)
{
    const int bytes = t7_gnm_texel_bytes(format);

    return bytes == 8 || bytes == 16 ? (uint32_t)bytes : 0;
}

static bool layout_of(const uint8_t* pc, sanim_layout_t* out, char* error, size_t error_size)
{
    uint32_t f[LAYOUT_FIELDS];

    for (uint32_t i = 0; i < LAYOUT_FIELDS; ++i)
        f[i] = zb_read32(pc + i * 4);

    const uint32_t base_row = f[0];
    const uint32_t frame_row = f[1];
    const uint32_t second_row = f[2];
    const uint32_t pc_base = f[4];
    const uint32_t second = f[5];
    const uint32_t width = f[6];
    const uint32_t frames = f[7];
    const uint32_t size = f[8];
    const uint32_t texel = block_texel(f[9]);
    const uint32_t texel2 = block_texel(f[10]);
    int ps4_format = 0;
    int ps4_format2 = 0;

    if (!texel || !texel2 || !t7_gnm_ps4_format(f[9], &ps4_format) || !t7_gnm_ps4_format(f[10], &ps4_format2))
    {
        snprintf(error, error_size, "texture format %u/%u (only 8- and 16-byte uncompressed formats are known)", f[9], f[10]);
        return false;
    }

    if (!width || !frames || base_row != width * 16 || frame_row != width * texel || second_row != width * texel2 || f[3] ||
        pc_base != align_up(base_row, 256) || second != align_up(pc_base + frames * frame_row, 256) || size != second + align_up(frames * second_row, 256))
    {
        snprintf(error, error_size, "texture layout %ux%u (rows %u/%u/%u, blocks at %u and %u, %u bytes) does not follow the PC padding rules", width, frames,
            base_row, frame_row, second_row, pc_base, second, size);
        return false;
    }

    const uint32_t step = 64 / gcd(frames, 64);
    const uint32_t pitch = align_up(width, step > MINIMUM_PITCH ? step : MINIMUM_PITCH);
    const uint32_t ps4_base = align_up(width, 64) * 16;
    const uint32_t ps4_frame = pitch * texel;
    const uint32_t ps4_second_row = pitch * texel2;
    const uint32_t ps4_second = ps4_base + frames * ps4_frame;

    out->width = width;
    out->frames = frames;
    out->base_row = ps4_base;
    out->frame_row = ps4_frame;
    out->second_row = ps4_second_row;
    out->second_block = ps4_second;
    out->size = ps4_second + frames * ps4_second_row;
    out->pc_base = pc_base;
    out->pc_frame_row = frame_row;
    out->pc_second_row = second_row;
    out->pc_second_block = second;
    out->format = (uint32_t)ps4_format;
    out->second_format = (uint32_t)ps4_format2;

    return true;
}

static void layout_fields(const sanim_layout_t* l, uint32_t out[LAYOUT_FIELDS])
{
    const uint32_t fields[LAYOUT_FIELDS] = { l->base_row, l->frame_row, l->second_row, 0, l->base_row, l->second_block, l->width, l->frames, l->size, l->format,
        l->second_format, 0 };

    memcpy(out, fields, sizeof(fields));
}

static bool texels(const sanim_layout_t* l, const uint8_t* pc, size_t pc_size, uint8_t* out, size_t out_size, char* error, size_t error_size)
{
    const uint64_t last_frame = (uint64_t)l->pc_base + (uint64_t)l->frames * l->pc_frame_row;
    const uint64_t last_second = (uint64_t)l->pc_second_block + (uint64_t)l->frames * l->pc_second_row;

    if (out_size < l->size || pc_size < last_frame || pc_size < last_second || pc_size < (uint64_t)l->width * 16)
    {
        snprintf(error, error_size, "sanim texels: %zu PC bytes and %zu output bytes do not fit the %ux%u layout", pc_size, out_size, l->width, l->frames);
        return false;
    }

    memset(out, 0, l->size);
    memcpy(out, pc, (size_t)l->width * 16);

    for (uint32_t k = 0; k < l->frames; ++k)
    {
        memcpy(out + l->base_row + (size_t)k * l->frame_row, pc + l->pc_base + (size_t)k * l->pc_frame_row, l->pc_frame_row);
        memcpy(out + l->second_block + (size_t)k * l->second_row, pc + l->pc_second_block + (size_t)k * l->pc_second_row, l->pc_second_row);
    }

    return true;
}

int64_t port_sanim_ps4_size(const uint8_t* pc_layout)
{
    sanim_layout_t l;
    char error[8];

    return layout_of(pc_layout, &l, error, sizeof(error)) ? (int64_t)l.size : -1;
}

bool port_sanim_relayout(const uint8_t* pc_layout, const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, char* error, size_t error_size)
{
    sanim_layout_t l;

    return layout_of(pc_layout, &l, error, error_size) && texels(&l, in, in_size, out, out_size, error, error_size);
}

static bool find_texture(const port_t* p, const pcwalk_span_t* reads, uint32_t first, uint32_t end, uint32_t* texture, bool* has_data)
{
    for (uint32_t i = first; i < end; ++i)
    {
        if (reads[i].kind != PCWALK_SPAN_READ || reads[i].size != PC_TEXTURE)
            continue;

        const uint8_t* const candidate = p->zone + reads[i].file;
        const uint32_t size = zb_read32(candidate + SIZE_AT);
        const bool inline_data = zb_read64(candidate + INLINE_AT) == ~0ull && i + 1 < end && reads[i + 1].kind == PCWALK_SPAN_READ && reads[i + 1].size == size;

        if (!inline_data && zb_read32(candidate + FORMAT_AT) != PC_FORMAT)
            continue;

        *texture = i;
        *has_data = inline_data;

        return true;
    }

    return false;
}

bool port_sanim(port_t* p, zb_rewrite_t* rw, uint32_t end)
{
    const pcwalk_span_t* const reads = p->walk->spans + rw->first;
    uint32_t texture_read;
    bool has_data;

    if (!find_texture(p, reads, rw->position, end, &texture_read, &has_data))
        return zb_rw_copy_to(rw, end);

    if (!zb_rw_copy_to(rw, texture_read))
        return false;

    const pcwalk_span_t* const texture = zb_rw_take_size(rw, PC_TEXTURE);

    if (!texture)
        return false;

    const pcwalk_span_t* const data = has_data ? zb_rw_take(rw) : nullptr;
    const uint8_t* const pc = p->zone + texture->file;
    const char* const name = zb_pc_name(p->b, rw->pc);
    const uint64_t key = zb_read64(pc + KEY_AT);
    const uint32_t pc_size = zb_read32(pc + SIZE_AT);
    char error[ZB_LINE_SIZE];
    sanim_layout_t l;
    uint32_t fields[LAYOUT_FIELDS];
    uint32_t ps4_size = pc_size;
    const bool known = layout_of(pc + PC_LAYOUT_AT, &l, error, sizeof(error));

    if (known)
    {
        layout_fields(&l, fields);
        ps4_size = l.size;
    }
    else
    {
        for (uint32_t i = 0; i < LAYOUT_FIELDS; ++i)
            fields[i] = zb_read32(pc + PC_LAYOUT_AT + i * 4);

        for (uint32_t i = 9; i <= 10; ++i)
        {
            int ps4 = 0;

            if (t7_gnm_ps4_format(fields[i], &ps4))
                fields[i] = (uint32_t)ps4;
        }

        port_warn(p, "sanim '%s': %s; the PC texels were kept", name ? name : "", error);
    }

    uint8_t* converted = nullptr;
    uint64_t ps4_key = key;

    if (data && known)
    {
        converted = (uint8_t*)codx_malloc(l.size ? l.size : 1);

        if (!converted)
            return zb_rw_fail(rw, "out of memory for sanim texels");

        if (!texels(&l, p->zone + data->file, (size_t)data->size, converted, l.size, error, sizeof(error)))
        {
            codx_free(converted);
            return zb_rw_fail(rw, "sanim '%s': %s", name ? name : "", error);
        }

        ps4_key = t7_xpak_key(converted, l.size, KEY_TAG);
    }

    zb_struct_t s;

    if (!zb_struct_rebuild(&s, rw, texture, PS4_TEXTURE, false) || !zb_struct_move(&s, 0, 0, KEPT_PREFIX))
    {
        codx_free(converted);
        return false;
    }

    zb_struct_u64(&s, KEY_AT, ps4_key);
    zb_struct_u32(&s, SIZE_AT, ps4_size);

    for (uint32_t i = 0; i < LAYOUT_FIELDS; ++i)
        zb_struct_u32(&s, PS4_LAYOUT_AT + i * 4, fields[i]);

    if (!zb_struct_commit(&s))
    {
        codx_free(converted);
        return false;
    }

    if (data)
    {
        if (converted)
        {
            zb_struct_t payload;

            if (!zb_struct_rebuild(&payload, rw, data, l.size, false))
            {
                codx_free(converted);
                return false;
            }

            zb_struct_write(&payload, 0, converted, l.size);
            codx_free(converted);
            zb_struct_map_source(&payload, 0, 0, 1);

            if (!zb_struct_commit(&payload))
                return false;
        }
        else if (!zb_rw_copy_span(rw, data))
        {
            return false;
        }
    }
    else if (known && key)
    {
        port_stream_t stream;

        memset(&stream, 0, sizeof(stream));
        stream.key = key;
        stream.kind = PORT_STREAM_SANIM;
        stream.pc_size = pc_size;
        stream.ps4_size = l.size;
        memcpy(stream.data, pc + PC_LAYOUT_AT, LAYOUT_BYTES);

        if (!port_add_stream(p, &stream))
            return zb_rw_fail(rw, "out of memory for streams");
    }

    return zb_rw_copy_to(rw, end);
}
