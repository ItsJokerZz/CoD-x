#include "TITLES/T7/maps/port.hpp"
#include "SHARED/memory/arena.hpp"
#include "SHARED/core/bytes.hpp"

#include <stdarg.h>
#include <stdlib.h>
#include <stdio.h>

static constexpr uint64_t ASSET_ENTRY = 16;

static const char* const TYPE_NAMES[] = { "physpreset", "physconstraints", "destructibledef", "xanim", "xmodel", "xmodelmesh", "material", "computeshaderset",
    "techset", "image", "sound", "sound_patch", "col_map", "com_map", "game_map", "map_ents", "gfx_map", "lightdef", "lensflaredef", "ui_map", "font", "fonticon",
    "localize", "weapon", "weapondef", "weaponvariant", "weaponfull", "cgmediatable", "playersoundstable", "playerfxtable", "sharedweaponsounds", "attachment",
    "attachmentunique", "weaponcamo", "customizationtable", "customizationtable_feimages", "customizationtablecolor", "snddriverglobals", "fx", "tagfx", "klf",
    "impactsfxtable", "impactsoundstable", "player_character", "aitype", "character", "xmodelalias", "rawfile", "stringtable", "structuredtable",
    "leaderboarddef", "ddl", "glasses", "texturelist", "scriptparsetree", "keyvaluepairs", "vehicle", "addon_map_ents", "tracer", "slug", "surfacefxtable",
    "surfacesounddef", "footsteptable", "entityfximpacts", "entitysoundimpacts", "zbarrier", "vehiclefxdef", "vehiclesounddef", "typeinfo", "scriptbundle",
    "scriptbundlelist", "rumble", "bulletpenetration", "locdmgtable", "aimtable", "animselectortable", "animmappingtable", "animstatemachine", "behaviortree",
    "behaviorstatemachine", "ttf", "sanim", "lightdescription", "shellshock", "xcam", "bgcache", "texturecombo", "flametable", "bitfield",
    "attachmentcosmeticvariant", "maptable", "maptableloadingimages", "medal", "medaltable", "objective", "objectivelist", "umbra_tome", "navmesh", "navvolume",
    "binaryhtml", "laser", "beam", "streamerhint" };

static const int32_t IDENTICAL_TYPES[] = { 0, 1, 2, 3, 12, 13, 14, 15, 52, 42, 44, 45, 47, 48, 55, 60, 61, 62, 64, 69, 76, 84, 85, 89, 30, 65, 46, 74, 31, 32, 33,
    71, 58, 41, 63, 39, 100, 83, 101, 94, 80, 22, 56, 67, 28, 29, 34, 66, 102, 87, 88, 11, 36, 90, 50, 93, 92, 70, 27, 95, 73, 91, 79, 72, 35, 17, 49, 21, 37, 51,
    18, 20, 43, 53, 57, 59, 68, 99 };

static const int32_t IDENTITY_TYPES[] = { 23, 82, 75, 77, 78 };

uint64_t port_q(const port_t* p, uint64_t at)
{
    return at + 8 <= p->zone_size ? zb_read64(p->zone + at) : 0;
}

uint32_t port_d(const port_t* p, uint64_t at)
{
    return at + 4 <= p->zone_size ? zb_read32(p->zone + at) : 0;
}

uint16_t port_w(const port_t* p, uint64_t at)
{
    return at + 2 <= p->zone_size ? zb_read16(p->zone + at) : 0;
}

uint8_t port_b(const port_t* p, uint64_t at)
{
    return at < p->zone_size ? p->zone[at] : 0;
}

const char* port_type_name(int32_t type)
{
    return type >= 0 && (size_t)type < sizeof(TYPE_NAMES) / sizeof(TYPE_NAMES[0]) ? TYPE_NAMES[type] : "type?";
}

void port_warn(port_t* p, const char* format, ...)
{
    ++p->warnings;

    if (!p->options.warn || p->warnings > PORT_WARNINGS_MAX)
        return;

    char text[PORT_TEXT_SIZE];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    p->options.warn(p->options.warn_context, text);
}

const pcwalk_span_t* port_reads(const port_t* p, uint32_t asset, uint32_t* count)
{
    *count = p->walk->assets[asset].span_count;

    return p->walk->spans + p->walk->assets[asset].span;
}

const pcwalk_registration_t* port_registrations(const port_t* p, uint32_t asset, uint32_t* count)
{
    *count = p->walk->assets[asset].registration_count;

    return p->walk->registrations + p->walk->assets[asset].registration;
}

const char* port_registration_name(const port_t* p, const pcwalk_registration_t* registration)
{
    const char* const name = t7_pcwalk_name(p->walk, registration);

    return name ? name : "";
}

bool port_same_at(const pcwalk_span_t* read, const pcwalk_registration_t* registration)
{
    return read->kind == PCWALK_SPAN_READ && read->block == registration->block && read->offset == registration->offset;
}

bool port_follow(const port_t* p, uint64_t field, uint64_t* file)
{
    return t7_pcwalk_follow(p->index, field, file);
}

const char* port_referenced(const port_t* p, uint64_t field, int32_t* type)
{
    const pcwalk_registration_t* const r = t7_pcwalk_referenced(p->index, field);

    if (!r)
        return nullptr;

    *type = r->type;

    return port_registration_name(p, r);
}

bool port_identical_type(int32_t type)
{
    for (int32_t t : IDENTICAL_TYPES)
        if (t == type)
            return true;

    return false;
}

bool port_identity_type(int32_t type)
{
    for (int32_t t : IDENTITY_TYPES)
        if (t == type)
            return true;

    return false;
}

bool port_has_converted_subs(const port_t* p, uint32_t asset)
{
    uint32_t count;
    const pcwalk_registration_t* const regs = port_registrations(p, asset, &count);

    for (uint32_t r = 0; r + 1 < count; ++r)
        if (!port_identical_type(regs[r].type))
            return true;

    return false;
}

bool port_all_spans(const port_t* p, uint32_t asset, zb_vec_t<port_span_t>* out)
{
    out->count = 0;

    uint32_t reg_count;
    uint32_t read_count;
    const pcwalk_registration_t* const regs = port_registrations(p, asset, &reg_count);
    const pcwalk_span_t* const reads = port_reads(p, asset, &read_count);

    for (uint32_t r = 0; r + 1 < reg_count; ++r)
    {
        const pcwalk_registration_t& reg = regs[r];
        uint32_t end = read_count;

        for (uint32_t i = 0; i < read_count; ++i)
            if (reads[i].file >= reg.file)
            {
                end = i;
                break;
            }

        for (uint32_t i = end; i--;)
            if (port_same_at(&reads[i], &reg))
            {
                if (!zb_push(out, port_span_t { i, end, (uint32_t)(&reg - p->walk->registrations), r }))
                    return false;
                break;
            }
    }

    for (uint32_t i = 1; i < out->count; ++i)
    {
        const port_span_t item = out->items[i];
        uint32_t j = i;

        while (j && (out->items[j - 1].first > item.first || (out->items[j - 1].first == item.first && out->items[j - 1].end < item.end)))
        {
            out->items[j] = out->items[j - 1];
            --j;
        }

        out->items[j] = item;
    }

    return true;
}

bool port_outermost(const zb_vec_t<port_span_t>* spans, uint32_t first, uint32_t end, uint32_t except, zb_vec_t<port_span_t>* out)
{
    out->count = 0;

    for (uint32_t i = 0; i < spans->count; ++i)
    {
        const port_span_t& s = spans->items[i];

        if (s.index == except || s.first < first || s.end > end)
            continue;

        if (out->count && s.first < out->items[out->count - 1].end)
            continue;

        if (!zb_push(out, s))
            return false;
    }

    return true;
}

bool port_nested_end(port_t* p, zb_rewrite_t* rw, int32_t type, uint32_t* end, const pcwalk_registration_t** found)
{
    const pcwalk_span_t* const first = zb_rw_peek(rw, 0);

    if (!first)
        return false;

    uint32_t count;
    const pcwalk_registration_t* const regs = port_registrations(p, rw->pc, &count);
    const pcwalk_registration_t* best = nullptr;

    for (uint32_t r = 0; r < count; ++r)
    {
        const pcwalk_registration_t& c = regs[r];

        if (c.type == type && c.file > first->file && c.block == first->block && c.offset == first->offset && (!best || c.file < best->file))
            best = &c;
    }

    if (!best)
        return zb_rw_fail(rw, "nested %s at PC read %u has no registration", port_type_name(type), rw->position);

    uint32_t e = rw->position;
    const pcwalk_span_t* const reads = p->walk->spans + rw->first;

    while (e < rw->count && reads[e].file < best->file)
        ++e;

    *end = e;

    if (found)
        *found = best;

    return true;
}

bool port_nested(port_t* p, zb_rewrite_t* rw, int32_t type, uint32_t end)
{
    switch (type)
    {
    case PORT_IMAGE:
        return port_image(p, rw);
    case PORT_MATERIAL:
        return port_material(p, rw);
    case PORT_XMODEL:
    case PORT_XMODEL_MESH:
        return port_xmodel(p, rw, type);
    case PORT_FX:
    {
        zb_vec_t<port_span_t> spans = {};

        if (!port_all_spans(p, rw->pc, &spans))
            return zb_rw_fail(rw, "out of memory");

        int32_t own = -1;

        for (uint32_t i = 0; i < spans.count; ++i)
            if (spans.items[i].first == rw->position && spans.items[i].end == end && p->walk->registrations[spans.items[i].registration].type == type)
            {
                own = (int32_t)spans.items[i].index;
                break;
            }

        zb_vec_free(&spans);

        if (own < 0)
            return zb_rw_fail(rw, "no registration covers reads %u..%u", rw->position, end);

        return port_fx(p, rw, rw->position, end, own);
    }
    case PORT_SANIM:
        return port_sanim(p, rw, end);
    default:
        break;
    }

    return zb_rw_fail(rw, "loads %s inline, which has no converter", port_type_name(type));
}

bool port_string_rebuild(zb_rewrite_t* rw, const pcwalk_span_t* read, const char* text)
{
    const uint32_t length = (uint32_t)strlen(text) + 1;
    zb_struct_t s;

    if (!zb_struct_rebuild(&s, rw, read, length, false))
        return false;

    zb_struct_write(&s, 0, text, length);
    zb_struct_map_source(&s, 0, 0, (uint32_t)(read->size < length ? read->size : length));

    return zb_struct_commit(&s);
}

static bool sorted_contains(const zb_vec_t<uint64_t>* v, uint64_t key)
{
    uint32_t low = 0;
    uint32_t high = v->count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (v->items[middle] < key)
            low = middle + 1;
        else
            high = middle;
    }

    return low < v->count && v->items[low] == key;
}

static int compare_field(const void* a, const void* b)
{
    return compare_u64(&((const port_field_t*)a)->field, &((const port_field_t*)b)->field);
}

port_sub_t* port_rehome_sub(port_fallout_t* fallout, uint64_t field)
{
    uint32_t low = 0;
    uint32_t high = fallout->rehome.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (fallout->rehome.items[middle].field < field)
            low = middle + 1;
        else
            high = middle;
    }

    if (low < fallout->rehome.count && fallout->rehome.items[low].field == field)
        return &fallout->subs.items[fallout->rehome.items[low].sub];

    return nullptr;
}

port_fallout_t* port_fallout_of(port_t* p, uint64_t field, bool rehome, bool inline_copy, bool null_field)
{
    for (uint32_t i = 0; i < p->fallouts.count; ++i)
    {
        port_fallout_t* const f = &p->fallouts.items[i];

        if ((rehome && port_rehome_sub(f, field)) || (inline_copy && sorted_contains(&f->inline_copy, field)) ||
            (null_field && sorted_contains(&f->null_fields, field)))
            return f;
    }

    return nullptr;
}

bool port_fallout_contains(const port_t* p, const port_fallout_t* fallout, uint64_t file)
{
    const pcwalk_asset_t& a = p->walk->assets[fallout->asset];

    return file >= a.start && file < a.end;
}

static bool dropped_registration(const port_t* p, const pcwalk_registration_t* r)
{
    const char* const name = port_registration_name(p, r);
    const size_t length = strlen(name);

    if (r->type == PORT_MATERIAL && length >= 4 && !strcmp(name + length - 4, "|dup"))
        return true;

    return r->type == PORT_IMAGE && name[0] != ',' && length >= 6 && !strcmp(name + length - 6, "_combo");
}

struct placement_t
{
    uint64_t offset;
    uint64_t size;
    uint32_t read;
    int8_t   block;
};

static int compare_placement(const void* a, const void* b)
{
    const placement_t* const x = (const placement_t*)a;
    const placement_t* const y = (const placement_t*)b;

    if (x->block != y->block)
        return x->block < y->block ? -1 : 1;

    if (x->offset != y->offset)
        return x->offset < y->offset ? -1 : 1;

    return x->read < y->read ? -1 : x->read > y->read ? 1 : 0;
}

static bool read_at(const placement_t* places, uint32_t count, const pcwalk_span_t* reads, int8_t block, uint64_t offset, uint32_t* read, uint64_t* file)
{
    uint32_t low = 0;
    uint32_t high = count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (places[middle].block < block || (places[middle].block == block && places[middle].offset <= offset))
            low = middle + 1;
        else
            high = middle;
    }

    if (!low || places[low - 1].block != block)
        return false;

    const placement_t& found = places[low - 1];

    if (offset >= found.offset + found.size)
        return false;

    *read = found.read;
    *file = reads[found.read].file + (offset - found.offset);

    return true;
}

static int32_t innermost(const port_fallout_t* f, uint32_t read)
{
    int32_t best = -1;

    for (uint32_t i = 0; i < f->subs.count; ++i)
    {
        const port_sub_t& s = f->subs.items[i];

        if (s.first <= read && read < s.end &&
            (best < 0 || s.end - s.first < f->subs.items[best].end - f->subs.items[best].first))
            best = (int32_t)i;
    }

    return best;
}

static int32_t sub_of_registration(const port_fallout_t* f, uint32_t registration)
{
    for (uint32_t i = 0; i < f->subs.count; ++i)
        if (f->subs.items[i].registration == registration)
            return (int32_t)i;

    return -1;
}

static bool compute_one(port_t* p, uint32_t tc, port_fallout_t* f)
{
    memset(f, 0, sizeof(*f));
    f->asset = tc;

    uint32_t read_count;
    uint32_t reg_count;
    const pcwalk_span_t* const reads = port_reads(p, tc, &read_count);
    const pcwalk_registration_t* const regs = port_registrations(p, tc, &reg_count);

    for (uint32_t r = 0; r < reg_count; ++r)
    {
        const pcwalk_registration_t& reg = regs[r];

        if (reg.type == PORT_TEXTURE_COMBO)
            continue;

        uint32_t end = read_count;

        for (uint32_t i = 0; i < read_count; ++i)
            if (reads[i].file >= reg.file)
            {
                end = i;
                break;
            }

        int64_t first = -1;

        for (uint32_t i = end; i--;)
            if (port_same_at(&reads[i], &reg))
            {
                first = i;
                break;
            }

        if (first < 0)
            continue;

        const uint32_t absolute = (uint32_t)(&reg - p->walk->registrations);

        if (sub_of_registration(f, absolute) >= 0)
            continue;

        if (!zb_push(&f->subs, port_sub_t { absolute, (uint32_t)first, end, dropped_registration(p, &reg), false }))
            return false;
    }

    placement_t* const places = (placement_t*)codx_malloc(((size_t)read_count + 1) * sizeof(placement_t));
    uint32_t place_count = 0;

    if (!places)
        return false;

    for (uint32_t i = 0; i < read_count; ++i)
        if (reads[i].block >= 0)
            places[place_count++] = placement_t { reads[i].offset, reads[i].size, i, reads[i].block };

    qsort(places, place_count, sizeof(placement_t), compare_placement);

    const pcwalk_index_t* const index = p->index;
    const uint64_t table_start = p->walk->asset_table;
    const uint64_t table_end = table_start + ASSET_ENTRY * p->walk->asset_count;
    bool ok = true;

    for (uint32_t k = 0; ok && k < index->pointer_count; ++k)
    {
        const pcwalk_pointer_t& ptr = index->pointers[k];
        const bool packed = ptr.kind == PCWALK_POINTER_PACKED || ptr.kind == PCWALK_POINTER_PACKED_ALIAS;

        if (!packed || port_fallout_contains(p, f, ptr.field))
            continue;

        const bool from_table = ptr.field >= table_start && ptr.field < table_end;
        int32_t header = -1;

        if (ptr.kind == PCWALK_POINTER_PACKED_ALIAS && t7_pcwalk_alias_owner(index, ptr.block, ptr.target) == (int32_t)tc)
        {
            const pcwalk_registration_t* const slot = t7_pcwalk_alias_registration(index, ptr.block, ptr.target);

            if (slot)
                header = sub_of_registration(f, (uint32_t)(slot - p->walk->registrations));
        }

        if (header < 0)
        {
            uint32_t read;
            uint64_t target_file;

            if (!read_at(places, place_count, reads, ptr.block, ptr.target, &read, &target_file))
                continue;

            if (ptr.kind == PCWALK_POINTER_PACKED_ALIAS)
            {
                const pcwalk_registration_t* const inl = t7_pcwalk_inline_registration(index, target_file);
                const int32_t inl_sub = inl && inl->asset == (int32_t)tc ? sub_of_registration(f, (uint32_t)(inl - p->walk->registrations)) : -1;

                if (inl_sub >= 0)
                {
                    header = inl_sub;
                }
                else
                {
                    const int32_t owning = innermost(f, read);

                    if (owning < 0 || f->subs.items[owning].dropped)
                        ok = zb_push(&f->null_fields, ptr.field);
                    else
                        ok = zb_push(&f->rehome, port_field_t { ptr.field, (uint32_t)owning });

                    continue;
                }
            }
            else
            {
                const int32_t owning = innermost(f, read);

                if (owning < 0)
                {
                    if (read > 1)
                        ok = zb_push(&f->null_fields, ptr.field);
                }
                else
                {
                    ok = zb_push(&f->inline_copy, ptr.field);
                }

                continue;
            }
        }

        if (f->subs.items[header].dropped && !from_table)
            ok = zb_push(&f->null_fields, ptr.field);
        else
            ok = zb_push(&f->rehome, port_field_t { ptr.field, (uint32_t)header });
    }

    codx_free(places);

    if (!ok)
        return false;

    qsort(f->null_fields.items, f->null_fields.count, sizeof(uint64_t), compare_u64);
    qsort(f->inline_copy.items, f->inline_copy.count, sizeof(uint64_t), compare_u64);
    qsort(f->rehome.items, f->rehome.count, sizeof(port_field_t), compare_field);

    return true;
}

bool port_compute_fallouts(port_t* p)
{
    for (uint32_t i = 0; i < p->walk->asset_count; ++i)
    {
        if (p->walk->assets[i].type != PORT_TEXTURE_COMBO || !p->walk->assets[i].span_count)
            continue;

        port_fallout_t f;

        if (!compute_one(p, i, &f) || !zb_push(&p->fallouts, f))
            return false;

        for (uint32_t k = 0; k < f.null_fields.count; ++k)
            if (!zb_null_field(p->b, f.null_fields.items[k]))
                return false;
    }

    return true;
}

bool port_rehome_convert(port_t* p, zb_asset_t* output, port_fallout_t* fallout, port_sub_t* sub)
{
    zb_rewrite_t rw;

    zb_rewrite_init(&rw, p->b, output, fallout->asset);
    zb_rewrite_range(&rw, sub->first, rw.count);

    const int32_t type = p->walk->registrations[sub->registration].type;
    bool ok;

    switch (type)
    {
    case PORT_IMAGE:
        ok = port_image(p, &rw);
        break;
    case PORT_TECHSET:
    {
        const pcwalk_span_t* const header = zb_rw_peek(&rw, 0);

        if (header && port_techset_is_stub(p, header))
            ok = port_techset_stub(p, &rw);
        else if (p->options.shaders)
            ok = port_techset_build(p, &rw);
        else
            ok = port_techset_stub(p, &rw);

        break;
    }
    default:
        ok = port_nested(p, &rw, type, sub->end);
        break;
    }

    return ok && zb_rw_finish_at(&rw, sub->end);
}

uint32_t port_pool(port_t* p, const char* key, bool* defined)
{
    const uint32_t id = zb_pool_key(p->b, key);

    *defined = false;

    if (id == ZB_NONE)
        return id;

    while (p->pool_owner.count <= id)
        if (!zb_push(&p->pool_owner, -1))
            return ZB_NONE;

    *defined = p->pool_owner.items[id] >= 0;

    return id;
}

void port_pool_define(port_t* p, uint32_t key)
{
    if (key < p->pool_owner.count)
        p->pool_owner.items[key] = (int32_t)p->current;
}

static void pools_rollback(port_t* p)
{
    for (uint32_t i = 0; i < p->pool_owner.count; ++i)
        if (p->pool_owner.items[i] == (int32_t)p->current)
            p->pool_owner.items[i] = -1;
}

static constexpr size_t IMAGE_MAP_TYPE = 162;
static constexpr size_t IMAGE_TEXTURE_WIDTH = 196;
static constexpr size_t IMAGE_TEXTURE_HEIGHT = 198;
static constexpr size_t IMAGE_DEPTH = 200;
static constexpr size_t IMAGE_LEVELS = 208;
static constexpr size_t IMAGE_DXGI = 240;

static bool same_image_part(const port_stream_t* a, const port_stream_t* b)
{
    return a->first_mip == b->first_mip && a->end_mip == b->end_mip && a->data[IMAGE_MAP_TYPE] == b->data[IMAGE_MAP_TYPE] &&
           a->data[IMAGE_LEVELS] == b->data[IMAGE_LEVELS] && zb_read16(a->data + IMAGE_TEXTURE_WIDTH) == zb_read16(b->data + IMAGE_TEXTURE_WIDTH) &&
           zb_read16(a->data + IMAGE_TEXTURE_HEIGHT) == zb_read16(b->data + IMAGE_TEXTURE_HEIGHT) && zb_read16(a->data + IMAGE_DEPTH) == zb_read16(b->data + IMAGE_DEPTH) &&
           zb_read32(a->data + IMAGE_DXGI) == zb_read32(b->data + IMAGE_DXGI);
}

bool port_add_stream(port_t* p, const port_stream_t* stream)
{
    uint32_t cursor = ZB_HASH_START;
    uint32_t at = 0;

    while (zb_hash_next(&p->stream_hash, stream->key, &cursor, &at))
    {
        const port_stream_t& known = p->streams.items[at];

        if (known.key != stream->key)
            continue;

        if (stream->kind != PORT_STREAM_IMAGE || known.kind != PORT_STREAM_IMAGE || same_image_part(&known, stream))
            return true;
    }

    return zb_push(&p->streams, *stream) && zb_hash_insert(&p->stream_hash, stream->key, p->streams.count - 1);
}

bool port_init(port_t* p, zb_builder_t* b, const port_options_t* options)
{
    memset(p, 0, sizeof(*p));
    p->b = b;
    p->walk = b->walk;
    p->index = b->index;
    p->zone = b->zone;
    p->zone_size = b->zone_size;
    p->options = *options;

    return true;
}

void port_free(port_t* p)
{
    for (uint32_t i = 0; i < p->fallouts.count; ++i)
    {
        port_fallout_t& f = p->fallouts.items[i];

        zb_vec_free(&f.subs);
        zb_vec_free(&f.null_fields);
        zb_vec_free(&f.rehome);
        zb_vec_free(&f.inline_copy);
    }

    zb_vec_free(&p->fallouts);
    zb_vec_free(&p->pool_owner);
    zb_vec_free(&p->streams);
    zb_vec_free(&p->images);
    zb_vec_free(&p->materials);
    zb_vec_free(&p->scale_roots);
    zb_vec_free(&p->scale_values);
    zb_vec_free(&p->console_sets);
    zb_vec_free(&p->console_ends);
    zb_vec_free(&p->console_later);
    zb_vec_free(&p->rebuilt_sets);
    zb_vec_free(&p->pssl_sets);
    zb_vec_free(&p->pssl_shaders);
    zb_hash_free(&p->stream_hash);
    zb_hash_free(&p->image_hash);
    zb_hash_free(&p->material_hash);
    zb_hash_free(&p->material_file_hash);
    zb_hash_free(&p->scale_hash);
    zb_hash_free(&p->script_hash);
}

static bool convert_asset(port_t* p, uint32_t i, zb_asset_t* out)
{
    zb_builder_t* const b = p->b;
    const int32_t type = p->walk->assets[i].type;
    zb_rewrite_t rw;

    zb_rewrite_init(&rw, b, out, i);
    b->error[0] = 0;

    if (port_identical_type(type) && type != PORT_COM_MAP && !port_has_converted_subs(p, i))
        return zb_copy_whole(b, out, i);

    bool ok;

    switch (type)
    {
    case PORT_SOUND:
        ok = port_sound(p, &rw);
        break;
    case PORT_XMODEL:
    case PORT_XMODEL_MESH:
        ok = port_xmodel(p, &rw, type) && zb_rw_finish(&rw);
        break;
    case PORT_IMAGE:
    case PORT_KLF:
    case PORT_TEXTURE_COMBO:
        ok = port_image_asset(p, &rw, type) && zb_rw_finish(&rw);
        break;
    case PORT_TECHSET:
        ok = port_techset(p, &rw) && zb_rw_finish(&rw);
        break;
    case PORT_MATERIAL:
        ok = port_material(p, &rw) && zb_rw_finish(&rw);
        break;
    case PORT_GFX_WORLD:
        ok = port_world(p, &rw);
        break;
    case PORT_SANIM:
        ok = port_sanim(p, &rw, rw.count) && zb_rw_finish(&rw);
        break;
    default:
        if (type == PORT_SCRIPT || type == PORT_NAV_MESH || type == PORT_NAV_VOLUME || type == PORT_FX || port_identity_type(type) || port_identical_type(type))
        {
            ok = port_misc(p, &rw);
            break;
        }

        snprintf(b->error, sizeof(b->error), "no PC->PS4 converter for %s assets yet", port_type_name(type));
        return false;
    }

    if (!ok && !b->error[0])
        snprintf(b->error, sizeof(b->error), "conversion failed");

    return ok;
}

struct rehome_slot_t
{
    uint32_t owner;
    uint32_t first;
};

struct home_child_t
{
    uint32_t owner;
    uint32_t first;
    uint32_t asset;
};

static int compare_child(const void* left, const void* right)
{
    const home_child_t* const a = (const home_child_t*)left;
    const home_child_t* const b = (const home_child_t*)right;

    if (a->owner != b->owner)
        return a->owner < b->owner ? -1 : 1;

    if (a->first != b->first)
        return a->first < b->first ? -1 : 1;

    return a->asset < b->asset ? -1 : (a->asset > b->asset ? 1 : 0);
}

bool port_zone(port_t* p)
{
    zb_builder_t* const b = p->b;
    const uint32_t count = p->walk->asset_count;

    for (uint32_t i = 0; i < p->walk->registration_count; ++i)
        if (p->walk->registrations[i].type == PORT_MATERIAL)
            zb_dup_define(port_registration_name(p, &p->walk->registrations[i]));

    if (!zb_map_script_strings(b) || !port_compute_fallouts(p) || !port_pssl_sets(p) || !port_console_sets(p) || !port_rebuilt_sets(p) || !port_detect_ps4_origin(p))
    {
        snprintf(p->error, sizeof(p->error), "out of memory preparing the zone");
        return false;
    }

    p->map_zone = false;

    for (uint32_t i = 0; i < count && !p->map_zone; ++i)
        p->map_zone = p->walk->assets[i].type == PORT_GFX_WORLD;

    zb_asset_t* const outputs = (zb_asset_t*)codx_calloc(count ? count : 1, sizeof(zb_asset_t));
    bool* const kept = (bool*)codx_calloc(count ? count : 1, sizeof(bool));
    rehome_slot_t* const homes = (rehome_slot_t*)codx_calloc(count ? count : 1, sizeof(rehome_slot_t));

    if (!outputs || !kept || !homes)
    {
        codx_free(outputs);
        codx_free(kept);
        codx_free(homes);
        snprintf(p->error, sizeof(p->error), "out of memory for the outputs");
        return false;
    }

    for (uint32_t i = 0; i < count; ++i)
    {
        p->current = i;

        const pcwalk_asset_t& a = p->walk->assets[i];
        const char* const name = zb_pc_name(b, i);

        zb_asset_t* const out = &outputs[i];

        zb_asset_init(out, a.type, name, (int32_t)i);
        zb_set_header(b, out, i);

        if (!a.span_count && (a.deferred == PCWALK_NONE || !a.deferred_count))
        {
            const uint64_t cell = p->walk->asset_table + ASSET_ENTRY * i + 8;
            bool rehomed = false;
            bool failed = false;

            for (uint32_t k = 0; k < p->fallouts.count && !rehomed && !failed; ++k)
            {
                port_fallout_t* const f = &p->fallouts.items[k];
                port_sub_t* const sub = port_rehome_sub(f, cell);

                if (!sub || sub->claimed)
                    continue;

                sub->claimed = true;
                memset(&out->header, 0, sizeof(out->header));
                out->header_marker = ZB_MARKER_INLINE;
                zb_asset_clear(out);
                b->error[0] = 0;

                if (port_rehome_convert(p, out, f, sub))
                {
                    rehomed = true;
                    homes[i] = rehome_slot_t { f->asset + 1, sub->first };
                }
                else
                {
                    failed = true;
                    ++p->failures;
                    port_warn(p, "cannot convert %s '%s' (PC asset %u): cannot re-home %s '%s' out of the texturecombo: %s", port_type_name(a.type), name ? name : "", i,
                        port_type_name(p->walk->registrations[sub->registration].type), port_registration_name(p, &p->walk->registrations[sub->registration]),
                        b->error);

                    if (!p->error[0])
                        snprintf(p->error, sizeof(p->error), "%s '%s': %s", port_type_name(a.type), name ? name : "", b->error);
                }
            }

            if (failed)
                continue;

            kept[i] = true;
            continue;
        }

        if (convert_asset(p, i, out))
        {
            kept[i] = true;
            continue;
        }

        zb_asset_clear(out);
        pools_rollback(p);
        ++p->failures;
        port_warn(p, "cannot convert %s '%s' (PC asset %u): %s", port_type_name(a.type), name ? name : "", i, b->error);

        if (!p->error[0])
            snprintf(p->error, sizeof(p->error), "%s '%s': %s", port_type_name(a.type), name ? name : "", b->error);
    }

    for (uint32_t k = 0; k < p->fallouts.count; ++k)
        for (uint32_t j = 0; j < p->fallouts.items[k].subs.count; ++j)
        {
            const port_sub_t& sub = p->fallouts.items[k].subs.items[j];

            if (sub.dropped && !sub.claimed)
                port_warn(p, "texturecombo: PC-only %s '%s' has no asset entry of its own; it stays inside the texturecombo", port_type_name(p->walk->registrations[sub.registration].type),
                    port_registration_name(p, &p->walk->registrations[sub.registration]));
        }

    bool ok = !p->failures;

    auto add = [&](uint32_t i) {
        if (ok && kept[i] && !zb_add_asset(b, &outputs[i], i))
        {
            ok = false;
            snprintf(p->error, sizeof(p->error), "out of memory adding assets");
        }
    };

    home_child_t* const children = (home_child_t*)codx_malloc(sizeof(home_child_t) * (count ? count : 1));
    uint32_t child_count = 0;

    if (!children)
    {
        ok = false;
        snprintf(p->error, sizeof(p->error), "out of memory ordering the assets");
    }
    else
    {
        for (uint32_t j = 0; j < count; ++j)
            if (homes[j].owner && homes[j].owner <= count)
                children[child_count++] = home_child_t { homes[j].owner, homes[j].first, j };

        qsort(children, child_count, sizeof(home_child_t), compare_child);
    }

    uint32_t at = 0;

    for (uint32_t i = 0; children && i < count; ++i)
    {
        if (homes[i].owner)
            continue;

        while (at < child_count && children[at].owner < i + 1)
            ++at;

        for (; at < child_count && children[at].owner == i + 1; ++at)
            add(children[at].asset);

        add(i);
    }

    codx_free(children);

    for (uint32_t i = 0; i < count; ++i)
        zb_asset_free(&outputs[i]);

    codx_free(outputs);
    codx_free(kept);
    codx_free(homes);

    return ok;
}
