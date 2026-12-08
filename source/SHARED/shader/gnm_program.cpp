#include "SHARED/shader/gnm_program.hpp"
#include "SHARED/shader/gcn.hpp"

#include <string.h>

uint32_t gnm_crc32(const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t i = 0; i < size; ++i)
    {
        crc ^= bytes[i];

        for (uint32_t bit = 0; bit < 8; ++bit)
            crc = (crc >> 1) ^ (0xEDB88320u & (0u - (crc & 1u)));
    }

    return ~crc;
}

uint32_t gnm_rsrc1(uint32_t vgprs, uint32_t sgprs, uint32_t vgpr_comp_cnt)
{
    const uint32_t v = ((vgprs ? vgprs : 1) + 3) / 4 - 1;
    const uint32_t s = ((sgprs ? sgprs : 1) + 7) / 8 - 1;

    return (v & 0x3F) | ((s & 0xF) << 6) | (0xC0u << 12) | (1u << 21) | ((vgpr_comp_cnt & 3) << 24);
}

uint32_t gnm_vgpr_count(uint32_t rsrc1)
{
    return ((rsrc1 & 0x3F) + 1) * 4;
}

uint32_t gnm_sgpr_count(uint32_t rsrc1)
{
    return (((rsrc1 >> 6) & 0xF) + 1) * 8;
}

static void put32(uint8_t* out, size_t at, uint32_t value)
{
    out[at] = (uint8_t)value;
    out[at + 1] = (uint8_t)(value >> 8);
    out[at + 2] = (uint8_t)(value >> 16);
    out[at + 3] = (uint8_t)(value >> 24);
}

static uint32_t get32(const uint8_t* in, size_t at)
{
    return (uint32_t)in[at] | ((uint32_t)in[at + 1] << 8) | ((uint32_t)in[at + 2] << 16) | ((uint32_t)in[at + 3] << 24);
}

static size_t align4(size_t value)
{
    return (value + 3) & ~(size_t)3;
}

size_t gnm_vs_header_size(const gnm_vs_info_t* info)
{
    return align4(GNM_VS_HEADER_BASE + 4 * (size_t)info->slot_count + 4 * (size_t)info->input_count + 2 * (size_t)info->export_count);
}

size_t gnm_ps_header_size(const gnm_ps_info_t* info)
{
    return align4(GNM_PS_HEADER_BASE + 4 * (size_t)info->slot_count + 2 * (size_t)info->input_count);
}

static void put_common(uint8_t* out, uint32_t shader_size, uint32_t slot_count, uint16_t embedded_dqw)
{
    put32(out, 0, (shader_size & 0x7FFFFF) | ((slot_count & 0xFF) << 24));
    put32(out, 4, embedded_dqw);
}

static size_t put_slots(uint8_t* out, size_t at, const gnm_usage_slot_t* slots, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        out[at++] = slots[i].type;
        out[at++] = slots[i].api_slot;
        out[at++] = slots[i].start_register;
        out[at++] = slots[i].flags;
    }

    return at;
}

size_t gnm_vs_header(const gnm_vs_info_t* info, uint32_t shader_size, uint8_t* out, size_t capacity)
{
    const size_t size = gnm_vs_header_size(info);

    if (!out || capacity < size || info->slot_count > GNM_USAGE_SLOTS_MAX || info->input_count > GNM_VS_INPUTS_MAX ||
        info->export_count > GNM_VS_EXPORTS_MAX)
        return 0;

    memset(out, 0, size);
    put_common(out, shader_size, info->slot_count, info->embedded_dqw);
    put32(out, 8, (uint32_t)size);
    put32(out, 12, 0xFFFFFFFFu);
    put32(out, 16, info->rsrc1);
    put32(out, 20, info->rsrc2);
    put32(out, 24, info->vs_out_config);
    put32(out, 28, info->pos_format);
    put32(out, 32, info->cl_vs_out_cntl);
    out[36] = (uint8_t)info->input_count;
    out[37] = (uint8_t)info->export_count;
    out[38] = 0;
    out[39] = info->fetch_control;

    size_t at = put_slots(out, GNM_VS_HEADER_BASE, info->slots, info->slot_count);

    for (uint32_t i = 0; i < info->input_count; ++i)
    {
        out[at++] = info->inputs[i].semantic;
        out[at++] = info->inputs[i].vgpr;
        out[at++] = info->inputs[i].size;
        out[at++] = 0;
    }

    for (uint32_t i = 0; i < info->export_count; ++i)
    {
        out[at++] = info->exports[i].semantic;
        out[at++] = (uint8_t)((info->exports[i].out_index & 0x1F) | ((info->exports[i].f16 & 3) << 6));
    }

    return size;
}

size_t gnm_ps_header(const gnm_ps_info_t* info, uint32_t shader_size, uint8_t* out, size_t capacity)
{
    const size_t size = gnm_ps_header_size(info);

    if (!out || capacity < size || info->slot_count > GNM_USAGE_SLOTS_MAX || info->input_count > GNM_PS_INPUTS_MAX)
        return 0;

    memset(out, 0, size);
    put_common(out, shader_size, info->slot_count, info->embedded_dqw);
    put32(out, 8, (uint32_t)size);
    put32(out, 12, 0xFFFFFFFFu);
    put32(out, 16, info->rsrc1);
    put32(out, 20, info->rsrc2);
    put32(out, 24, info->z_format);
    put32(out, 28, info->col_format);
    put32(out, 32, info->input_ena);
    put32(out, 36, info->input_addr);
    put32(out, 40, info->in_control);
    put32(out, 44, info->baryc_cntl);
    put32(out, 48, info->db_shader_control);
    put32(out, 52, info->cb_shader_mask);
    out[56] = (uint8_t)info->input_count;

    size_t at = put_slots(out, GNM_PS_HEADER_BASE, info->slots, info->slot_count);

    for (uint32_t i = 0; i < info->input_count; ++i)
    {
        const gnm_ps_input_t* input = &info->inputs[i];
        const uint32_t value = input->semantic | ((uint32_t)(input->default_value & 3) << 8) | (input->flat ? 0x400u : 0u) |
                               (input->linear ? 0x800u : 0u) | (input->custom ? 0x1000u : 0u);

        out[at++] = (uint8_t)value;
        out[at++] = (uint8_t)(value >> 8);
    }

    return size;
}

static uint32_t footer_pad(const gnm_footer_t* footer, uint32_t program_words)
{
    return (program_words + footer->slot_count + footer->chunk_mask_count + 2) & 1;
}

uint32_t gnm_footer_words(const gnm_footer_t* footer, uint32_t program_words)
{
    return footer->slot_count + footer->chunk_mask_count + footer_pad(footer, program_words) + 2 + GNM_FOOTER_SIZE / 4;
}

static uint32_t hash_words(const uint32_t* words, uint32_t count)
{
    uint32_t hash = 0x811C9DC5u;

    for (uint32_t i = 0; i < count; ++i)
        for (uint32_t b = 0; b < 4; ++b)
        {
            hash ^= (words[i] >> (8 * b)) & 0xFF;
            hash *= 0x01000193u;
        }

    return hash;
}

bool gnm_finish_code(uint32_t* words, uint32_t capacity, uint32_t program_words, const gnm_footer_t* footer, uint32_t* total_words)
{
    const uint32_t pad = footer_pad(footer, program_words);
    const uint32_t total = program_words + gnm_footer_words(footer, program_words);

    if (total_words)
        *total_words = total;

    if (!words || capacity < total || program_words < 2 || words[0] != GNM_MARKER_WORD || footer->slot_count > 255 ||
        footer->chunk_mask_count + pad + 2 > 255 || program_words * 4 > 0xFFFFFFu)
        return false;

    uint32_t at = program_words;

    for (uint32_t i = 0; i < footer->slot_count; ++i)
    {
        const gnm_usage_slot_t* slot = &footer->slots[i];

        words[at++] = (uint32_t)slot->type | ((uint32_t)slot->api_slot << 8) | ((uint32_t)slot->start_register << 16) | ((uint32_t)slot->flags << 24);
    }

    for (uint32_t i = 0; i < footer->chunk_mask_count; ++i)
        words[at++] = footer->chunk_masks[i];

    if (pad)
        words[at++] = 0;

    words[at++] = ((uint32_t)footer->embedded_dqw << 16) | 2u;
    words[at++] = GNM_TRAILER_MAGIC;

    const uint32_t footer_at = at;
    const uint32_t base = footer->chunk_mask_count + pad + 2;
    uint8_t info[GNM_FOOTER_SIZE];

    memset(info, 0, sizeof(info));
    memcpy(info, "OrbShdr", 7);
    info[7] = 7;
    put32(info, 8, 1u | ((uint32_t)(footer->stage & 0xF) << 2) | (1u << 6) | ((program_words * 4) << 8));
    info[12] = (uint8_t)base;
    info[13] = (uint8_t)footer->slot_count;
    info[14] = 0x08;
    info[15] = 3;
    words[1] = footer_at * 4 / 8 - 1;
    put32(info, 16, hash_words(words, program_words));
    put32(info, 20, 0);

    for (uint32_t i = 0; i < 4; ++i)
        words[at + i] = get32(info, 4 * i);

    put32(info, 24, gnm_crc32(words, ((size_t)at + 4) * 4));

    for (uint32_t i = 4; i < GNM_FOOTER_SIZE / 4; ++i)
        words[at + i] = get32(info, 4 * i);

    return true;
}

struct fetch_layout_t
{
    uint32_t user_sgprs;
    uint32_t rsrc1;
    uint8_t  fetch_control;
    uint32_t input_count;
    size_t   inputs_at;
    uint8_t  table_register;
};

static bool fetch_layout(const uint8_t* header, size_t size, fetch_layout_t* out)
{
    if (!header || size < GNM_VS_HEADER_BASE)
        return false;

    const uint32_t slots = header[3];

    out->rsrc1 = get32(header, 16);
    out->user_sgprs = (get32(header, 20) >> 1) & 0x1F;
    out->fetch_control = header[39];
    out->input_count = header[36];
    out->inputs_at = GNM_VS_HEADER_BASE + 4 * (size_t)slots;
    out->table_register = 0xFF;

    if (out->inputs_at + 4 * (size_t)out->input_count > size)
        return false;

    for (uint32_t i = 0; i < slots; ++i)
        if (header[GNM_VS_HEADER_BASE + 4 * i] == GNM_USAGE_PTR_VERTEX_BUFFER_TABLE)
        {
            out->table_register = header[GNM_VS_HEADER_BASE + 4 * i + 2];
            break;
        }

    return true;
}

static void fetch_emit(gcn_code_t* code, const uint8_t* header, const fetch_layout_t* layout, uint32_t* modifier)
{
    const uint32_t vertex = layout->fetch_control & 0xF;
    const uint32_t instance = layout->fetch_control >> 4;
    const uint32_t base = (layout->user_sgprs + 3) & ~3u;
    uint32_t field = (layout->rsrc1 >> 6) & 0xF;
    uint32_t available = (field + 1) * 8 - base;

    if (available == 0)
    {
        field++;
        available = 8;
    }

    if (modifier)
        *modifier = (layout->rsrc1 & 0x03000000u) | ((field & 0xF) << 6);

    if (vertex)
        gcn_vop2(code, GCN_V_ADD_I32, 0, gcn_s(vertex), 0);

    if (instance)
        gcn_vop2(code, GCN_V_ADD_I32, 3, gcn_s(instance), 3);

    const uint32_t batch = available / 4;
    uint32_t done = 0;

    while (done < layout->input_count)
    {
        const uint32_t count = layout->input_count - done < batch ? layout->input_count - done : batch;

        for (uint32_t i = 0; i < count; ++i)
        {
            const uint8_t semantic = header[layout->inputs_at + 4 * (size_t)(done + i)];

            gcn_emit_word(code, 0xC0000000u | ((uint32_t)GCN_S_LOAD_DWORDX4 << 22) | (((base + 4 * i) & 0x7F) << 15) |
                                    ((uint32_t)((layout->table_register >> 1) & 0x3F) << 9) | 0x100u | (uint32_t)((semantic * 4) & 0xFF));
        }

        gcn_sopp(code, GCN_S_WAITCNT, gcn_waitcnt(GCN_WAIT_NONE_VM, GCN_WAIT_NONE_EXP, 0));

        for (uint32_t i = 0; i < count; ++i)
        {
            const size_t at = layout->inputs_at + 4 * (size_t)(done + i);
            const uint8_t components = header[at + 2];
            gcn_buffer_t args = {};

            args.vdata = header[at + 1];
            args.vaddr = 0;
            args.srsrc = (uint8_t)(base + 4 * i);
            args.soffset = GCN_ZERO;
            args.idxen = true;
            gcn_mubuf(code, (gcn_mubuf_t)(GCN_BUFFER_LOAD_FORMAT_X + (((components ? components : 1) - 1) & 3)), &args);
        }

        done += count;
    }

    gcn_sopp(code, GCN_S_WAITCNT, 0);
    gcn_sop1(code, GCN_S_SETPC_B64, 0, gcn_s(0));
    gcn_emit_word(code, layout->input_count);
}

size_t gnm_vs_fetch_size(const uint8_t* vs_header, size_t header_size)
{
    fetch_layout_t layout;

    if (!fetch_layout(vs_header, header_size, &layout))
        return 0;

    gcn_code_t code;

    gcn_code_init(&code, nullptr, 0);
    fetch_emit(&code, vs_header, &layout, nullptr);
    return (size_t)code.count * 4;
}

size_t gnm_vs_fetch_shader(const uint8_t* vs_header, size_t header_size, uint32_t* out, size_t capacity_words, uint32_t* modifier)
{
    fetch_layout_t layout;

    if (!fetch_layout(vs_header, header_size, &layout))
        return 0;

    gcn_code_t code;

    gcn_code_init(&code, out, (uint32_t)capacity_words);
    fetch_emit(&code, vs_header, &layout, modifier);
    return code.overflow ? 0 : (size_t)code.count * 4;
}

uint32_t gnm_ps_usage_entry(const uint8_t* vs_exports, uint32_t export_count, uint16_t ps_input)
{
    const uint32_t semantic = ps_input & 0xFF;
    const uint32_t value = (uint32_t)((ps_input >> 8) & 3) << 8;

    for (uint32_t i = 0; i < export_count; ++i)
        if (vs_exports[2 * i] == semantic)
        {
            uint32_t result = (vs_exports[2 * i + 1] & 0x1Fu) | value;

            if (ps_input & 0x1000)
                result |= 0x420;
            else if (ps_input & 0x400)
                result |= 0x400;

            return result;
        }

    return 0x20 | value;
}

uint32_t gnm_ps_usage_table(const uint8_t* vs_header, size_t vs_size, const uint8_t* ps_header, size_t ps_size, uint32_t* out, uint32_t capacity)
{
    if (!vs_header || !ps_header || vs_size < GNM_VS_HEADER_BASE || ps_size < GNM_PS_HEADER_BASE)
        return 0;

    const size_t exports_at = GNM_VS_HEADER_BASE + 4 * (size_t)vs_header[3] + 4 * (size_t)vs_header[36];
    const uint32_t export_count = vs_header[37];
    const size_t inputs_at = GNM_PS_HEADER_BASE + 4 * (size_t)ps_header[3];
    const uint32_t input_count = ps_header[56];

    if (exports_at + 2 * (size_t)export_count > vs_size || inputs_at + 2 * (size_t)input_count > ps_size)
        return 0;

    for (uint32_t i = 0; i < input_count && i < capacity; ++i)
        out[i] = gnm_ps_usage_entry(vs_header + exports_at, export_count,
                                    (uint16_t)(ps_header[inputs_at + 2 * i] | (ps_header[inputs_at + 2 * i + 1] << 8)));

    return input_count;
}

size_t gnm_file_header(gnm_stage_t stage, size_t header_size, uint8_t* out, size_t capacity)
{
    if (!out || capacity < GNM_FILE_HEADER_SIZE)
        return 0;

    memset(out, 0, GNM_FILE_HEADER_SIZE);
    put32(out, 0, 0x72646853u);
    out[4] = 7;
    out[6] = 2;
    out[8] = stage == GNM_STAGE_VS ? 1 : 2;
    out[9] = (uint8_t)(header_size / 4);
    out[11] = 1;
    return GNM_FILE_HEADER_SIZE;
}
