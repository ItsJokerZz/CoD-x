#include "TITLES/T7/maps/port.hpp"
#include "SHARED/memory/arena.hpp"
#include "TITLES/T7/maps/gsc.hpp"
#include "TITLES/T7/maps/havok.hpp"
#include "SHARED/core/log.hpp"

#include <stdio.h>
#include "TITLES/T7/gsc/detours.hpp"

static constexpr uint32_t SCRIPT_HEADER = 24;
static constexpr uint64_t COM_WORLD_SIZE = 136;
static constexpr uint32_t COM_LIGHT_COUNT = 0xC;
static constexpr uint32_t COM_LIGHTS = 0x10;
static constexpr uint32_t COM_LIGHT_SIZE = 564;
static constexpr uint32_t COM_LIGHT_SCRATCH = 0x20C;
static constexpr uint32_t COM_LIGHT_SCRATCH_SIZE = 0x24;

static bool light_scratch(port_t* p, uint32_t asset, port_clear_t* out)
{
    uint32_t count = 0;
    const pcwalk_span_t* const reads = zb_reads(p->b, asset, &count);

    uint32_t root = count;

    for (uint32_t i = 0; reads && i < count && root == count; ++i)
        if (reads[i].kind == PCWALK_SPAN_READ && reads[i].size == COM_WORLD_SIZE)
            root = i;

    if (root == count)
    {
        log_strict("maps", "The map's light list was not found");
        return false;
    }

    const uint64_t world = reads[root].file;
    const uint32_t lights = port_d(p, world + COM_LIGHT_COUNT);
    const uint64_t start = world + COM_WORLD_SIZE;
    const uint64_t size = (uint64_t)lights * COM_LIGHT_SIZE;

    if (!lights || port_q(p, world + COM_LIGHTS) != PORT_INLINE || start + size > p->zone_size)
    {
        log_strict("maps", "The map's light list is not where expected");
        return false;
    }

    *out = { start, size, COM_LIGHT_SIZE, COM_LIGHT_SCRATCH, COM_LIGHT_SCRATCH_SIZE, 0, 0 };
    return true;
}

static bool copy_deferred(port_t* p, zb_rewrite_t* rw)
{
    uint32_t count;
    const pcwalk_span_t* const deferred = zb_deferred(p->b, rw->pc, &count);

    for (uint32_t i = 0; i < count; ++i)
        if (!zb_rw_copy_deferred_span(rw, &deferred[i]))
            return false;

    return true;
}

struct script_lookup_t
{
    port_t*        p;
    gsc_export_t*  exports;
    size_t         capacity;
};

static constexpr char NAME_FOLD = 0x20;

static bool same_folded(const char* a, const char* b)
{
    size_t k = 0;

    while (a[k] && b[k] && (a[k] | NAME_FOLD) == (b[k] | NAME_FOLD))
        ++k;

    return !a[k] && !b[k];
}

static bool script_index(port_t* p)
{
    if (p->script_hash_ready)
        return true;

    for (uint32_t i = 0; i < p->walk->asset_count; ++i)
    {
        if (p->walk->assets[i].type != PORT_SCRIPT || p->walk->assets[i].span_count < 2)
            continue;

        const char* const name = zb_pc_name(p->b, i);

        if (name && !zb_hash_insert(&p->script_hash, zb_hash_text_folded(name), i))
            return false;
    }

    p->script_hash_ready = true;

    return true;
}

static bool script_exports(void* context, const char* script, const gsc_export_t** exports, size_t* count)
{
    script_lookup_t* const l = (script_lookup_t*)context;
    port_t* const p = l->p;

    if (!script_index(p))
        return false;

    const uint64_t key = zb_hash_text_folded(script);
    uint32_t cursor = ZB_HASH_START;
    uint32_t at = 0;
    uint32_t best = ZB_HASH_START;

    while (zb_hash_next(&p->script_hash, key, &cursor, &at))
    {
        const char* const name = zb_pc_name(p->b, at);

        if (at < best && name && same_folded(name, script))
            best = at;
    }

    if (best != ZB_HASH_START)
    {
        const uint32_t i = best;
        uint32_t read_count;
        const pcwalk_span_t* const reads = port_reads(p, i, &read_count);
        const uint32_t stored = port_d(p, reads[0].file + 8);
        const pcwalk_span_t& buffer = reads[read_count - 1];

        if (buffer.size != (uint64_t)stored + 1)
            return false;

        uint32_t detours;
        const uint32_t start = t7_detours_start(p->zone + buffer.file, stored, &detours);
        const uint8_t* const data = p->zone + buffer.file + start;
        const uint32_t length = stored - start;

        if (length < 0x48)
            return false;

        const size_t want = zb_read16(data + 0x3A) + 1u;

        if (want > l->capacity)
        {
            gsc_export_t* const grown = (gsc_export_t*)codx_realloc(l->exports, want * sizeof(gsc_export_t));

            if (!grown)
                return false;

            l->exports = grown;
            l->capacity = want;
        }

        *count = t7_gsc_exports(data, length, l->exports, l->capacity);
        *exports = l->exports;

        return true;
    }

    return false;
}

static bool script(port_t* p, zb_rewrite_t* rw)
{
    if (rw->count < 2)
        return zb_rw_fail(rw, "a script parse tree needs a header read and a buffer read, this one has %u", rw->count);

    const pcwalk_span_t* const header = zb_rw_take_size(rw, SCRIPT_HEADER);
    zb_struct_t head;

    if (!zb_struct_rebuild(&head, rw, header, SCRIPT_HEADER, false) || !zb_struct_move_all(&head))
        return false;

    if (!zb_rw_copy(rw, rw->count - 2))
    {
        zb_struct_abandon(&head);
        return false;
    }

    const pcwalk_span_t* const buffer_read = zb_rw_take(rw);
    const uint32_t length = port_d(p, header->file + 8);

    if (!buffer_read || buffer_read->size != (uint64_t)length + 1)
    {
        zb_struct_abandon(&head);
        return zb_rw_fail(rw, "script buffer does not match its header length %u", length);
    }

    uint32_t detours;
    const uint32_t start = t7_detours_start(p->zone + buffer_read->file, length, &detours);
    const uint32_t code = length - start;
    const uint32_t tail = t7_detours_tail_size(detours);
    zb_struct_t buffer;

    if (!zb_struct_rebuild(&buffer, rw, buffer_read, code + 1 + tail, false))
    {
        zb_struct_abandon(&head);
        return false;
    }

    memcpy(buffer.data, p->zone + buffer_read->file + start, code);
    buffer.data[code] = 0;
    t7_detours_write_tail(buffer.data + code + 1, p->zone + buffer_read->file, detours);

    char error[GSC_ERROR_SIZE];

    if (!t7_gsc_convert(&t7_gsc_tables, buffer.data, code, error, sizeof(error)))
    {
        zb_struct_abandon(&head);
        zb_struct_abandon(&buffer);
        return zb_rw_fail(rw, "%s", error);
    }

    script_lookup_t lookup = { p, nullptr, 0 };
    const char* const name = zb_pc_name(p->b, rw->pc);
    const bool checked = t7_gsc_builtins(&t7_gsc_tables, buffer.data, code, name ? name : "script", script_exports, &lookup, error, sizeof(error));

    codx_free(lookup.exports);

    if (!checked)
    {
        zb_struct_abandon(&head);
        zb_struct_abandon(&buffer);
        return zb_rw_fail(rw, "%s", error);
    }

    zb_struct_map_source(&buffer, 0, 0, 1);
    zb_struct_u32(&head, 8, code + tail);

    return zb_struct_commit(&head) && zb_struct_commit(&buffer);
}

static bool nav(port_t* p, zb_rewrite_t* rw, uint32_t header_size, int blobs)
{
    const pcwalk_span_t* const header = zb_rw_take_size(rw, header_size);
    zb_struct_t head;

    if (!zb_struct_rebuild(&head, rw, header, header_size, false) || !zb_struct_move_all(&head))
        return false;

    uint8_t* converted[8] = {};
    size_t converted_size[8] = {};
    uint32_t converted_read[8];
    const pcwalk_span_t* const reads = p->walk->spans + rw->first;
    bool ok = true;

    for (int b = 0; b < blobs && ok; ++b)
    {
        converted_read[b] = ZB_NONE;

        const uint32_t size = port_d(p, header->file + 8 + 16 * (uint64_t)b);
        const uint64_t field = header->file + 16 + 16 * (uint64_t)b;
        const pcwalk_pointer_t* const ptr = t7_pcwalk_pointer(p->index, field);

        if (!size || !ptr)
            continue;

        uint32_t found = ZB_NONE;

        if (ptr->kind == PCWALK_POINTER_INLINE || ptr->kind == PCWALK_POINTER_INLINE_ALIAS)
            for (uint32_t i = 0; i < rw->count; ++i)
                if (reads[i].block == ptr->block && reads[i].offset == ptr->target)
                {
                    found = i;
                    break;
                }

        if (found == ZB_NONE)
        {
            ok = zb_rw_fail(rw, "nav blob %d is not loaded inline", b);
            break;
        }

        if (reads[found].size != size)
        {
            ok = zb_rw_fail(rw, "nav blob %d read is %llu bytes, the header says %u", b, (unsigned long long)reads[found].size, size);
            break;
        }

        char error[HAVOK_ERROR_SIZE];

        if (!t7_havok_nav_convert(p->zone + reads[found].file, size, &converted[b], &converted_size[b], error, sizeof(error)))
        {
            ok = zb_rw_fail(rw, "nav blob %d: %s", b, error);
            break;
        }

        converted_read[b] = found;
        zb_struct_u32(&head, 8 + 16 * (uint32_t)b, (uint32_t)converted_size[b]);
    }

    ok = ok && zb_struct_commit(&head);

    if (!ok)
        zb_struct_abandon(&head);

    while (ok && !zb_rw_done(rw))
    {
        int blob = -1;

        for (int b = 0; b < blobs; ++b)
            if (converted_read[b] == rw->position)
                blob = b;

        if (blob < 0)
        {
            ok = zb_rw_copy(rw, 1);
            continue;
        }

        zb_struct_t s;

        ok = zb_struct_take(&s, rw, (uint32_t)converted_size[blob], false);

        if (ok)
        {
            zb_struct_write(&s, 0, converted[blob], (uint32_t)converted_size[blob]);
            zb_struct_map_source(&s, 0, 0, 1);
            ok = zb_struct_commit(&s);
        }
    }

    for (int b = 0; b < blobs; ++b)
        t7_havok_free(converted[b]);

    return ok;
}

static bool contains_u32(const zb_vec_t<uint32_t>* v, uint32_t value)
{
    for (uint32_t i = 0; v && i < v->count; ++i)
        if (v->items[i] == value)
            return true;

    return false;
}

bool port_copy_range(port_t* p, zb_rewrite_t* rw, const zb_vec_t<uint64_t>* nulls, const zb_vec_t<uint32_t>* dropped, const zb_vec_t<port_span_t>* spans,
    const zb_vec_t<port_span_t>* outer, uint32_t end, const port_clear_t* clear)
{
    uint32_t next = 0;

    while (!zb_rw_done(rw) && rw->position < end)
    {
        if (rw->failed)
            return false;

        if (next < outer->count && outer->items[next].first == rw->position)
        {
            const port_span_t span = outer->items[next++];
            const pcwalk_registration_t* const reg = &p->walk->registrations[span.registration];
            const int32_t type = reg->type;

            if (contains_u32(dropped, span.index))
            {
                while (rw->position < span.end)
                    if (!zb_rw_take(rw))
                        return false;

                continue;
            }

            if (port_identical_type(type))
            {
                zb_vec_t<port_span_t> inner = {};

                if (!port_outermost(spans, span.first, span.end, span.index, &inner))
                    return zb_rw_fail(rw, "out of memory");

                bool ok;

                if (!inner.count && !clear)
                    ok = zb_rw_copy_to(rw, span.end);
                else
                    ok = port_copy_range(p, rw, nulls, dropped, spans, &inner, span.end, clear);

                zb_vec_free(&inner);

                if (!ok)
                    return false;

                continue;
            }

            if (!port_nested(p, rw, type, span.end))
                return false;

            if (rw->position != span.end)
                return zb_rw_fail(rw, "inline %s '%s' converted to read %u, it ends at %u", port_type_name(type), port_registration_name(p, reg), rw->position,
                    span.end);

            continue;
        }

        const pcwalk_span_t* const read = zb_rw_peek(rw, 0);

        if (!read)
            return false;

        bool any = false;
        const bool cleared = clear && read->kind == PCWALK_SPAN_READ && read->file < clear->file + clear->size && read->file + read->size > clear->file;

        for (uint32_t i = 0; nulls && i < nulls->count; ++i)
            if (nulls->items[i] >= read->file && nulls->items[i] + 8 <= read->file + read->size)
                any = true;

        if (!any && !cleared)
        {
            if (!zb_rw_copy(rw, 1))
                return false;

            continue;
        }

        zb_rw_take(rw);

        zb_struct_t s;

        if (!zb_struct_rebuild(&s, rw, read, (uint32_t)read->size, false) || !zb_struct_move_all(&s))
            return false;

        for (uint32_t i = 0; nulls && i < nulls->count; ++i)
            if (nulls->items[i] >= read->file && nulls->items[i] + 8 <= read->file + read->size)
                zb_struct_marker(&s, (uint32_t)(nulls->items[i] - read->file), 0);

        for (uint64_t record = clear ? clear->file : 0; cleared && record < clear->file + clear->size; record += clear->stride)
        {
            for (uint64_t file = record + clear->at; file < record + clear->at + clear->length; ++file)
                if (file >= read->file && file < read->file + read->size)
                    zb_struct_u8(&s, (uint32_t)(file - read->file), 0);

            for (uint64_t file = record + clear->extra_at; file < record + clear->extra_at + clear->extra_length; ++file)
                if (file >= read->file && file < read->file + read->size)
                    zb_struct_u8(&s, (uint32_t)(file - read->file), 0);
        }

        if (!zb_struct_commit(&s))
            return false;
    }

    return !rw->failed;
}

bool port_fx(port_t* p, zb_rewrite_t* rw, uint32_t first, uint32_t end, int32_t own)
{
    zb_vec_t<port_span_t> spans = {};
    zb_vec_t<port_span_t> outer = {};
    bool ok = port_all_spans(p, rw->pc, &spans) && port_outermost(&spans, first, end, own < 0 ? ZB_NONE : (uint32_t)own, &outer);

    if (!ok)
        zb_rw_fail(rw, "out of memory");
    else
        ok = port_copy_range(p, rw, nullptr, nullptr, &spans, &outer, end);

    zb_vec_free(&spans);
    zb_vec_free(&outer);

    return ok;
}

bool port_misc(port_t* p, zb_rewrite_t* rw)
{
    const int32_t type = p->walk->assets[rw->pc].type;
    bool ok;

    switch (type)
    {
    case PORT_SCRIPT:
        ok = script(p, rw);
        break;
    case PORT_NAV_MESH:
        ok = nav(p, rw, 104, 6);
        break;
    case PORT_NAV_VOLUME:
        ok = nav(p, rw, 72, 4);
        break;
    case PORT_FX:
        ok = port_fx(p, rw, 0, rw->count, -1);
        break;
    default:
    {
        zb_vec_t<port_span_t> spans = {};
        zb_vec_t<port_span_t> outer = {};
        port_clear_t clear = {};
        const bool clearing = type == PORT_COM_MAP && light_scratch(p, rw->pc, &clear);

        ok = port_all_spans(p, rw->pc, &spans) && port_outermost(&spans, 0, rw->count, ZB_NONE, &outer);
        ok = ok ? port_copy_range(p, rw, nullptr, nullptr, &spans, &outer, rw->count, clearing ? &clear : nullptr) : zb_rw_fail(rw, "out of memory");
        zb_vec_free(&spans);
        zb_vec_free(&outer);
        break;
    }
    }

    return ok && copy_deferred(p, rw) && zb_rw_finish(rw);
}

static uint32_t hash_name(const char* name)
{
    uint32_t h = 5381;

    for (const unsigned char* c = (const unsigned char*)name; *c; ++c)
        h = h * 65599u + (uint32_t)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c);

    return h;
}

static void ps4_sound_name(const char* name, char* out, size_t size)
{
    snprintf(out, size, "%s", name);

    const char* dots[64];
    int count = 0;

    for (const char* c = name; *c && count < 64; ++c)
        if (*c == '.')
            dots[count++] = c;

    if (count < 3)
        return;

    const char* const last = dots[count - 1] + 1;

    if ((last[0] | 0x20) != 's' || (last[1] | 0x20) != 'n' || (last[2] | 0x20) != 'd' || last[3])
        return;

    const char* const tag = dots[count - 3] + 1;
    const size_t tag_length = (size_t)(dots[count - 2] - tag);

    if (tag_length < 3)
        return;

    snprintf(out, size, "%.*s.%c%c89.orbis.snd", (int)(dots[count - 3] - name), name, tag[0], tag[1]);
}

struct sound_rename_t
{
    uint64_t file;
    char     pc[256];
    char     ps4[256];
    bool     keep;
};

static bool in_served_bank(const port_t* p, uint32_t id)
{
    uint32_t low = 0;
    uint32_t high = p->options.bank_id_count;

    while (low < high)
    {
        const uint32_t middle = (low + high) / 2;

        if (p->options.bank_ids[middle] < id)
            low = middle + 1;
        else
            high = middle;
    }

    return low < p->options.bank_id_count && p->options.bank_ids[low] == id;
}

bool port_sound(port_t* p, zb_rewrite_t* rw)
{
    const pcwalk_span_t* const reads = p->walk->spans + rw->first;
    zb_vec_t<sound_rename_t> renamed = {};
    zb_vec_t<uint64_t> id_fields = {};
    zb_vec_t<uint32_t> ids = {};
    bool ok = true;

    for (uint32_t i = 0; ok && i < rw->count; ++i)
    {
        if (reads[i].kind != PCWALK_SPAN_STRING || reads[i].size < 2 || reads[i].size > 255)
            continue;

        sound_rename_t r;

        r.keep = false;
        r.file = reads[i].file;
        memcpy(r.pc, p->zone + reads[i].file, (size_t)reads[i].size);
        r.pc[reads[i].size - 1] = 0;

        const size_t length = strlen(r.pc);

        if (length < 4 || (r.pc[length - 4] != '.') || (r.pc[length - 3] | 0x20) != 's' || (r.pc[length - 2] | 0x20) != 'n' || (r.pc[length - 1] | 0x20) != 'd')
            continue;

        ps4_sound_name(r.pc, r.ps4, sizeof(r.ps4));

        if (!strcmp(r.ps4, r.pc))
            continue;

        ok = zb_push(&renamed, r);
    }

    const pcwalk_asset_t& asset = p->walk->assets[rw->pc];
    uint32_t first;
    const uint32_t pointer_count = ok ? t7_pcwalk_pointers_in(p->index, asset.start, asset.end - asset.start, &first) : 0;
    uint32_t mismatched = 0;

    for (uint32_t k = 0; ok && k < pointer_count; ++k)
    {
        const pcwalk_pointer_t& ptr = p->index->pointers[first + k];
        uint64_t at;

        if (ptr.field < 8 || !t7_pcwalk_file_offset(p->index, ptr.block, ptr.target, ptr.field, &at))
            continue;

        sound_rename_t* found = nullptr;

        for (uint32_t r = 0; r < renamed.count; ++r)
            if (renamed.items[r].file == at)
                found = &renamed.items[r];

        if (!found)
            continue;

        if (in_served_bank(p, port_d(p, ptr.field - 8)))
        {
            found->keep = true;
            continue;
        }

        if (port_d(p, ptr.field - 8) != hash_name(found->pc))
        {
            ++mismatched;
            continue;
        }

        ok = zb_push(&id_fields, ptr.field - 8) && zb_push(&ids, hash_name(found->ps4));
    }

    if (mismatched)
        port_warn(p, "sound bank '%s': %u file name pointers without the expected asset id before them (left unchanged)", zb_pc_name(p->b, rw->pc), mismatched);

    while (ok && !zb_rw_done(rw))
    {
        const pcwalk_span_t* const read = zb_rw_peek(rw, 0);
        const sound_rename_t* found = nullptr;

        if (read->kind == PCWALK_SPAN_STRING)
            for (uint32_t r = 0; r < renamed.count; ++r)
                if (renamed.items[r].file == read->file && !renamed.items[r].keep)
                    found = &renamed.items[r];

        if (found)
        {
            zb_rw_take(rw);
            ok = port_string_rebuild(rw, read, found->ps4);
            continue;
        }

        bool patch = false;

        for (uint32_t i = 0; i < id_fields.count; ++i)
            if (id_fields.items[i] >= read->file && id_fields.items[i] + 4 <= read->file + read->size)
                patch = true;

        if (!patch)
        {
            ok = zb_rw_copy(rw, 1);
            continue;
        }

        zb_rw_take(rw);

        zb_struct_t s;

        ok = zb_struct_rebuild(&s, rw, read, (uint32_t)read->size, false) && zb_struct_move_all(&s);

        for (uint32_t i = 0; ok && i < id_fields.count; ++i)
            if (id_fields.items[i] >= read->file && id_fields.items[i] + 4 <= read->file + read->size)
                zb_struct_u32(&s, (uint32_t)(id_fields.items[i] - read->file), ids.items[i]);

        ok = ok && zb_struct_commit(&s);
    }

    zb_vec_free(&renamed);
    zb_vec_free(&id_fields);
    zb_vec_free(&ids);

    return ok && zb_rw_finish(rw);
}
