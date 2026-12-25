#include "TITLES/T7/maps/zonebuild.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>

static constexpr uint64_t POINTER_SIZE = 8;

static bool packed_kind(uint8_t kind)
{
    return kind == PCWALK_POINTER_PACKED || kind == PCWALK_POINTER_PACKED_ALIAS;
}

void zb_rewrite_init(zb_rewrite_t* rw, zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset)
{
    memset(rw, 0, sizeof(*rw));
    rw->b = b;
    rw->asset = asset;
    rw->pc = pc_asset;
    rw->first = b->walk->assets[pc_asset].span;
    rw->count = b->walk->assets[pc_asset].span_count;
    rw->copy_start = ZB_NO_FILE;
    rw->copy_end = ZB_NO_FILE;
}

void zb_rewrite_range(zb_rewrite_t* rw, uint32_t first, uint32_t end)
{
    rw->position = first;

    if (end < rw->count)
        rw->count = end;
}

bool zb_rw_fail(zb_rewrite_t* rw, const char* format, ...)
{
    if (!rw->failed)
    {
        va_list args;

        va_start(args, format);
        vsnprintf(rw->b->error, sizeof(rw->b->error), format, args);
        va_end(args);
    }

    rw->failed = true;

    return false;
}

bool zb_rw_done(const zb_rewrite_t* rw)
{
    return rw->position >= rw->count;
}

bool zb_rw_has(const zb_rewrite_t* rw, uint32_t ahead)
{
    return rw->position + ahead < rw->count;
}

const pcwalk_span_t* zb_rw_peek(zb_rewrite_t* rw, uint32_t ahead)
{
    const uint32_t i = rw->position + ahead;

    if (rw->failed)
        return nullptr;

    if (i >= rw->count)
    {
        zb_rw_fail(rw, "read %u wanted, the PC asset has %u", i, rw->count);
        return nullptr;
    }

    return &rw->b->walk->spans[rw->first + i];
}

const pcwalk_span_t* zb_rw_take(zb_rewrite_t* rw)
{
    const pcwalk_span_t* const read = zb_rw_peek(rw, 0);

    if (read)
        ++rw->position;

    return read;
}

const pcwalk_span_t* zb_rw_take_size(zb_rewrite_t* rw, uint64_t size)
{
    const pcwalk_span_t* const read = zb_rw_peek(rw, 0);

    if (!read)
        return nullptr;

    if (read->size != size)
    {
        zb_rw_fail(rw, "PC read %u at 0x%llx is %llu bytes, %llu expected", rw->position, (unsigned long long)read->file, (unsigned long long)read->size,
            (unsigned long long)size);
        return nullptr;
    }

    ++rw->position;

    return read;
}

const pcwalk_span_t* zb_rw_take_kind(zb_rewrite_t* rw, uint8_t kind)
{
    const pcwalk_span_t* const read = zb_rw_peek(rw, 0);

    if (!read)
        return nullptr;

    if (read->kind != kind)
    {
        zb_rw_fail(rw, "PC read %u at 0x%llx is kind %u, kind %u was expected", rw->position, (unsigned long long)read->file, read->kind, kind);
        return nullptr;
    }

    ++rw->position;

    return read;
}

bool zb_rw_flush(zb_rewrite_t* rw)
{
    if (rw->copy_start == ZB_NO_FILE)
        return true;

    const uint32_t piece = zb_copy_piece(rw->b, rw->copy_start, rw->copy_end - rw->copy_start);
    const bool ok = rw->copy_deferred ? zb_asset_deferred(rw->b, rw->asset, piece) : zb_asset_main(rw->b, rw->asset, piece);

    rw->copy_start = ZB_NO_FILE;
    rw->copy_end = ZB_NO_FILE;

    return ok || zb_rw_fail(rw, "out of memory for a copied read");
}

static bool append_copy(zb_rewrite_t* rw, uint64_t start, uint64_t size, bool deferred)
{
    if (!size)
        return true;

    if (rw->copy_start != ZB_NO_FILE && rw->copy_end == start && rw->copy_deferred == deferred)
    {
        rw->copy_end = start + size;
        return true;
    }

    if (!zb_rw_flush(rw))
        return false;

    rw->copy_start = start;
    rw->copy_end = start + size;
    rw->copy_deferred = deferred;

    return true;
}

bool zb_rw_copy(zb_rewrite_t* rw, uint32_t count)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        const pcwalk_span_t* const read = zb_rw_take(rw);

        if (!read || !append_copy(rw, read->file, read->size, false))
            return false;
    }

    return true;
}

bool zb_rw_copy_checked(zb_rewrite_t* rw, uint64_t size)
{
    const pcwalk_span_t* const read = zb_rw_take_size(rw, size);

    return read && append_copy(rw, read->file, read->size, false);
}

bool zb_rw_copy_to(zb_rewrite_t* rw, uint32_t end)
{
    while (rw->position < end)
        if (!zb_rw_copy(rw, 1))
            return false;

    return true;
}

bool zb_rw_copy_span(zb_rewrite_t* rw, const pcwalk_span_t* read)
{
    return append_copy(rw, read->file, read->size, false);
}

bool zb_rw_copy_deferred_span(zb_rewrite_t* rw, const pcwalk_span_t* read)
{
    return append_copy(rw, read->file, read->size, true);
}

bool zb_rw_insert_bytes(zb_rewrite_t* rw, const void* data, uint64_t size, bool deferred)
{
    if (!zb_rw_flush(rw))
        return false;

    uint8_t* const copy = (uint8_t*)codx_malloc(size ? (size_t)size : 1);

    if (!copy)
        return zb_rw_fail(rw, "out of memory for an inserted read");

    if (size)
        memcpy(copy, data, (size_t)size);

    const uint32_t piece = zb_data_piece(rw->b, copy, size, nullptr, 0, nullptr, 0, nullptr, 0);
    const bool ok = deferred ? zb_asset_deferred(rw->b, rw->asset, piece) : zb_asset_main(rw->b, rw->asset, piece);

    return ok || zb_rw_fail(rw, "out of memory for an inserted read");
}

bool zb_rw_finish(zb_rewrite_t* rw)
{
    if (rw->failed)
        return false;

    if (!zb_rw_done(rw))
    {
        const pcwalk_span_t* const next = zb_rw_peek(rw, 0);

        return zb_rw_fail(rw, "%u PC reads left unconverted (next at 0x%llx, %llu bytes)", rw->count - rw->position, (unsigned long long)next->file,
            (unsigned long long)next->size);
    }

    if (rw->pending)
        return zb_rw_fail(rw, "%u rebuilt reads were never committed", rw->pending);

    return zb_rw_flush(rw);
}

bool zb_rw_finish_at(zb_rewrite_t* rw, uint32_t end)
{
    if (rw->failed)
        return false;

    if (rw->position != end)
        return zb_rw_fail(rw, "converted reads up to %u, the sub-asset ends at %u", rw->position, end);

    if (rw->pending)
        return zb_rw_fail(rw, "%u rebuilt reads were never committed", rw->pending);

    return zb_rw_flush(rw);
}

static bool reserve(zb_rewrite_t* rw, bool deferred, uint32_t* piece)
{
    if (!zb_rw_flush(rw))
        return false;

    *piece = zb_pending_piece(rw->b);

    if (*piece == ZB_NONE || !(deferred ? zb_asset_deferred(rw->b, rw->asset, *piece) : zb_asset_main(rw->b, rw->asset, *piece)))
        return zb_rw_fail(rw, "out of memory for a rebuilt read");

    ++rw->pending;

    return true;
}

static bool struct_open(zb_struct_t* s, zb_rewrite_t* rw, uint64_t source, uint32_t source_size, uint32_t size, bool deferred, bool allocate = true)
{
    memset(s, 0, sizeof(*s));
    s->rw = rw;
    s->source = source;
    s->source_size = source_size;
    s->size = size;
    s->data = allocate ? (uint8_t*)codx_calloc(size ? size : 1, 1) : nullptr;

    if (allocate && !s->data)
    {
        s->failed = true;
        return zb_rw_fail(rw, "out of memory for a %u-byte rebuilt read", size);
    }

    if (!reserve(rw, deferred, &s->piece))
    {
        codx_free(s->data);
        s->data = nullptr;
        s->failed = true;
        return false;
    }

    return true;
}

bool zb_struct_rebuild(zb_struct_t* s, zb_rewrite_t* rw, const pcwalk_span_t* read, uint32_t size, bool deferred)
{
    if (!read)
    {
        memset(s, 0, sizeof(*s));
        s->rw = rw;
        s->failed = true;
        return false;
    }

    return struct_open(s, rw, read->file, (uint32_t)read->size, size, deferred);
}

bool zb_struct_generate(zb_struct_t* s, zb_rewrite_t* rw, const pcwalk_span_t* read, uint32_t size, bool deferred, zb_generator_t* generator)
{
    if (!read || !generator)
    {
        memset(s, 0, sizeof(*s));
        s->rw = rw;
        s->failed = true;
        return false;
    }

    if (!zb_push(&rw->b->generators, generator))
    {
        codx_free(generator);
        memset(s, 0, sizeof(*s));
        s->rw = rw;
        s->failed = true;
        return zb_rw_fail(rw, "out of memory for a generated read");
    }

    generator->source = read->file;
    generator->source_size = read->size;
    generator->size = size;

    if (!struct_open(s, rw, read->file, (uint32_t)read->size, size, deferred, false))
        return false;

    s->generator = generator;

    return true;
}

bool zb_struct_take(zb_struct_t* s, zb_rewrite_t* rw, uint32_t size, bool deferred)
{
    return zb_struct_rebuild(s, rw, zb_rw_take(rw), size, deferred);
}

bool zb_struct_insert(zb_struct_t* s, zb_rewrite_t* rw, uint32_t size, bool deferred)
{
    return struct_open(s, rw, ZB_NO_FILE, 0, size, deferred);
}

static bool struct_fail(zb_struct_t* s, const char* what, uint32_t a, uint32_t b, uint32_t c)
{
    s->failed = true;

    return zb_rw_fail(s->rw, "%s [%u, %u) -> %u outside the %u-byte PC read or the %u-byte output", what, a, a + c, b, s->source_size, s->size);
}

static bool add_source_fixups(zb_struct_t* s, uint64_t file, uint64_t size, uint32_t to)
{
    const pcwalk_index_t* const index = s->rw->b->index;
    uint32_t first;
    const uint32_t count = t7_pcwalk_pointers_in(index, file, size, &first);

    for (uint32_t i = 0; i < count; ++i)
    {
        const pcwalk_pointer_t& p = index->pointers[first + i];

        if (packed_kind(p.kind) && !zb_push(&s->fixups, zb_fixup_t { to + (p.field - file), zb_source_target(p.block, p.target, p.field) }))
            return zb_rw_fail(s->rw, "out of memory for fixups");
    }

    return true;
}

bool zb_struct_move(zb_struct_t* s, uint32_t from, uint32_t to, uint32_t size)
{
    if (!size || s->failed)
        return !s->failed;

    if (s->source == ZB_NO_FILE || (uint64_t)from + size > s->source_size || (uint64_t)to + size > s->size)
        return struct_fail(s, "move", from, to, size);

    memcpy(s->data + to, s->rw->b->zone + s->source + from, size);

    if (!zb_push(&s->spans, zb_span_t { s->source + from, size, to }))
        return zb_rw_fail(s->rw, "out of memory for spans");

    return add_source_fixups(s, s->source + from, size, to);
}

bool zb_struct_move_all(zb_struct_t* s)
{
    return zb_struct_move(s, 0, 0, s->source_size < s->size ? s->source_size : s->size);
}

bool zb_struct_map_source(zb_struct_t* s, uint32_t from, uint32_t to, uint32_t size)
{
    if (s->source == ZB_NO_FILE || !size)
        return true;

    return zb_push(&s->spans, zb_span_t { s->source + from, size, to }) || zb_rw_fail(s->rw, "out of memory for spans");
}

bool zb_struct_carry_pointer(zb_struct_t* s, uint32_t from, uint32_t to)
{
    if (s->failed)
        return false;

    if (s->source == ZB_NO_FILE || (uint64_t)from + POINTER_SIZE > s->source_size || (uint64_t)to + POINTER_SIZE > s->size)
        return struct_fail(s, "carry", from, to, 8);

    memcpy(s->data + to, s->rw->b->zone + s->source + from, POINTER_SIZE);

    const pcwalk_pointer_t* const p = t7_pcwalk_pointer(s->rw->b->index, s->source + from);

    if (p && packed_kind(p->kind) && !zb_push(&s->fixups, zb_fixup_t { to, zb_source_target(p->block, p->target, p->field) }))
        return zb_rw_fail(s->rw, "out of memory for fixups");

    return true;
}

void zb_struct_clear_pointer(zb_struct_t* s, uint32_t at)
{
    uint32_t kept = 0;

    for (uint32_t i = 0; i < s->fixups.count; ++i)
        if (s->fixups.items[i].offset != at)
            s->fixups.items[kept++] = s->fixups.items[i];

    s->fixups.count = kept;
}

bool zb_struct_copy_file(zb_struct_t* s, uint64_t pc_file, uint32_t at, uint32_t size)
{
    if (!size || s->failed)
        return !s->failed;

    if ((uint64_t)at + size > s->size || pc_file + size > s->rw->b->zone_size)
        return struct_fail(s, "copy file", (uint32_t)pc_file, at, size);

    memcpy(s->data + at, s->rw->b->zone + pc_file, size);

    if (!zb_push(&s->spans, zb_span_t { pc_file, size, at }))
        return zb_rw_fail(s->rw, "out of memory for spans");

    return add_source_fixups(s, pc_file, size, at);
}

bool zb_struct_pointer(zb_struct_t* s, uint32_t at, zb_target_t target)
{
    zb_struct_clear_pointer(s, at);

    return zb_push(&s->fixups, zb_fixup_t { at, target }) || zb_rw_fail(s->rw, "out of memory for fixups");
}

void zb_struct_marker(zb_struct_t* s, uint32_t at, uint64_t value)
{
    zb_struct_clear_pointer(s, at);
    zb_struct_u64(s, at, value);
}

bool zb_struct_pool(zb_struct_t* s, uint32_t key, uint32_t at)
{
    return zb_push(&s->pools, zb_pool_t { at, key }) || zb_rw_fail(s->rw, "out of memory for pools");
}

void zb_struct_u8(zb_struct_t* s, uint32_t at, uint8_t value)
{
    if (s->data && at < s->size)
        s->data[at] = value;
}

void zb_struct_u16(zb_struct_t* s, uint32_t at, uint16_t value)
{
    if (s->data && (uint64_t)at + 2 <= s->size)
        zb_write16(s->data + at, value);
}

void zb_struct_u32(zb_struct_t* s, uint32_t at, uint32_t value)
{
    if (s->data && (uint64_t)at + 4 <= s->size)
        zb_write32(s->data + at, value);
}

void zb_struct_u64(zb_struct_t* s, uint32_t at, uint64_t value)
{
    if (s->data && (uint64_t)at + 8 <= s->size)
        zb_write64(s->data + at, value);
}

void zb_struct_write(zb_struct_t* s, uint32_t at, const void* data, uint32_t size)
{
    if (s->data && (uint64_t)at + size <= s->size && size)
        memcpy(s->data + at, data, size);
}

bool zb_struct_commit(zb_struct_t* s)
{
    if (s->failed || (!s->data && !s->generator))
    {
        zb_struct_abandon(s);
        return false;
    }

    const bool ok = zb_fill_piece(s->rw->b, s->piece, s->data, s->size, s->fixups.items, s->fixups.count, s->spans.items, s->spans.count, s->pools.items,
        s->pools.count);

    if (ok)
    {
        s->rw->b->pieces.items[s->piece].generator = s->generator;
        s->data = nullptr;
        --s->rw->pending;
    }

    zb_struct_abandon(s);

    return ok || zb_rw_fail(s->rw, "out of memory committing a rebuilt read");
}

void zb_struct_abandon(zb_struct_t* s)
{
    codx_free(s->data);
    s->data = nullptr;
    zb_vec_free(&s->fixups);
    zb_vec_free(&s->spans);
    zb_vec_free(&s->pools);
}
