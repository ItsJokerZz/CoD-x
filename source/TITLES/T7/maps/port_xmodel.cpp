#include "TITLES/T7/maps/port.hpp"
#include "TITLES/T7/maps/gnm.hpp"

#include <math.h>
#include <stdio.h>

static constexpr uint32_t PC_MODEL = 0x188;
static constexpr uint32_t PS4_MODEL = 0x180;
static constexpr uint32_t PC_ONLY_FIELD = 0x120;
static constexpr uint32_t MESH_ROOT = 0x78;
static constexpr uint32_t SHARED = 0x50;
static constexpr uint32_t SURFACE = 0x60;
static constexpr float TEXEL_DENSITY_SCALE = 1.0f / 64.0f;
static constexpr int MATERIAL_PC_SIZE = 672;
static constexpr uint32_t TEXTURE_COUNT = 0x270;
static constexpr uint32_t TEXTURE_TABLE = 0x280;
static constexpr uint32_t TEXTURE_ENTRY = 32;

static constexpr uint32_t STOCK_MAGIC = 0x49535843u;
static constexpr uint32_t STOCK_VERSION = 1;
static constexpr size_t STOCK_HEADER = 16;
static constexpr size_t STOCK_PALETTE_ENTRY = 8;
static constexpr size_t STOCK_KEY = 4;
static constexpr int STOCK_MOST_PARTS = 4;

static const uint8_t* g_stock_palette = nullptr;
static const uint8_t* g_stock_keys = nullptr;
static const uint8_t* g_stock_values = nullptr;
static uint32_t g_stock_count = 0;
static uint32_t g_stock_palette_count = 0;

bool port_stock_images_load(const uint8_t* data, size_t size)
{
    g_stock_count = 0;

    if (!data || size < STOCK_HEADER || zb_read32(data) != STOCK_MAGIC || zb_read32(data + 4) != STOCK_VERSION)
        return false;

    const uint32_t count = zb_read32(data + 8);
    const uint32_t palette = zb_read32(data + 12);

    if (size < STOCK_HEADER + (size_t)palette * STOCK_PALETTE_ENTRY + (size_t)count * (STOCK_KEY + 1))
        return false;

    g_stock_palette = data + STOCK_HEADER;
    g_stock_keys = g_stock_palette + (size_t)palette * STOCK_PALETTE_ENTRY;
    g_stock_values = g_stock_keys + (size_t)count * STOCK_KEY;
    g_stock_palette_count = palette;
    g_stock_count = count;

    return true;
}

static bool stock_image(const char* name, int64_t* area, int* parts)
{
    while (*name == ',')
        ++name;

    const uint32_t key = (uint32_t)zb_hash_text(name);
    uint32_t low = 0;
    uint32_t high = g_stock_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;
        const uint32_t found = zb_read32(g_stock_keys + (size_t)middle * STOCK_KEY);

        if (found == key)
        {
            const uint32_t slot = g_stock_values[middle];

            if (slot >= g_stock_palette_count)
                return false;

            *area = (int64_t)zb_read32(g_stock_palette + (size_t)slot * STOCK_PALETTE_ENTRY);
            *parts = (int)zb_read32(g_stock_palette + (size_t)slot * STOCK_PALETTE_ENTRY + 4);

            return true;
        }

        if (found < key)
            low = middle + 1;
        else
            high = middle;
    }

    return false;
}

struct trav_t
{
    port_t*       p;
    zb_rewrite_t* rw;
    const char*   label;
};

static bool peek(trav_t* t, const char* role, uint64_t size, uint8_t kind, const pcwalk_span_t** out)
{
    const pcwalk_span_t* const read = zb_rw_peek(t->rw, 0);

    if (!read)
        return zb_rw_fail(t->rw, "%s: %s expected, the PC asset has no reads left", t->label, role);

    if (read->kind != kind || (size != ZB_NO_FILE && read->size != size))
        return zb_rw_fail(t->rw, "%s: %s expected (kind %u, %llu bytes); PC read %u is (kind %u, %llu bytes)", t->label, role, kind, (unsigned long long)size,
            t->rw->position, read->kind, (unsigned long long)read->size);

    *out = read;

    return true;
}

static bool copy(trav_t* t, const char* role, uint64_t size, uint64_t* at, uint8_t kind = PCWALK_SPAN_READ)
{
    *at = ZB_NO_FILE;

    if (!size)
        return true;

    const pcwalk_span_t* read;

    if (!peek(t, role, size, kind, &read))
        return false;

    *at = read->file;

    return zb_rw_copy(t->rw, 1);
}

static bool xstring(trav_t* t, uint64_t field)
{
    uint64_t at;

    return port_q(t->p, field) != PORT_INLINE || copy(t, "name", ZB_NO_FILE, &at, PCWALK_SPAN_STRING);
}

uint32_t port_normal_from_pc(uint32_t value)
{
    const int x = (int)(value & 0x3FF) - 512;
    const int y = (int)((value >> 10) & 0x3FF) - 512;
    const int z = (int)((value >> 20) & 0x3FF) - 512;
    const double length = sqrt((double)x * x + (double)y * y + (double)z * z);

    auto component = [length](int c) -> int {
        double s = length > 0 ? nearbyint(c / length * 511.0) : c;

        if (s < -511)
            s = -511;

        if (s > 511)
            s = 511;

        return (int)s;
    };

    return (value & 0xC0000000u) | ((uint32_t)component(x) & 0x3FF) | (((uint32_t)component(y) & 0x3FF) << 10) | (((uint32_t)component(z) & 0x3FF) << 20);
}

static int signed10(int c)
{
    return c >= 512 ? c - 1024 : c;
}

void port_repack_normals(uint8_t* data, uint64_t first, uint32_t stride, uint64_t count, const int* fields, int field_count)
{
    uint64_t vectors = 0;
    uint64_t biased_fits = 0;
    uint64_t signed_fits = 0;

    for (uint64_t i = 0; i < count; ++i)
        for (int f = 0; f < field_count; ++f)
        {
            const uint32_t v = zb_read32(data + first + i * stride + (uint64_t)fields[f]);
            const int x = (int)(v & 0x3FF);
            const int y = (int)((v >> 10) & 0x3FF);
            const int z = (int)((v >> 20) & 0x3FF);
            const double biased = sqrt((double)(x - 512) * (x - 512) + (double)(y - 512) * (y - 512) + (double)(z - 512) * (z - 512)) - 511.0;
            const double sgn = sqrt((double)signed10(x) * signed10(x) + (double)signed10(y) * signed10(y) + (double)signed10(z) * signed10(z)) - 511.0;

            ++vectors;
            biased_fits += fabs(biased) < 2.0;
            signed_fits += fabs(sgn) < 2.0;
        }

    if (!vectors)
        return;

    const bool signed_holds = signed_fits * 10 >= vectors * 9;

    if (signed_holds && biased_fits * 2 <= vectors)
        return;

    for (uint64_t i = 0; i < count; ++i)
        for (int f = 0; f < field_count; ++f)
        {
            uint8_t* const at = data + first + i * stride + (uint64_t)fields[f];

            zb_write32(at, port_normal_from_pc(zb_read32(at)));
        }
}

static bool named_ready(port_t* p)
{
    if (p->named_ready)
        return true;

    for (uint32_t a = 0; a < p->walk->asset_count; ++a)
    {
        uint32_t reg_count;
        uint32_t read_count;
        const pcwalk_registration_t* const regs = port_registrations(p, a, &reg_count);
        const pcwalk_span_t* const reads = port_reads(p, a, &read_count);

        for (uint32_t r = 0; r < reg_count; ++r)
        {
            const int32_t type = regs[r].type;
            const uint64_t size = type == PORT_IMAGE ? PORT_IMAGE_STRUCT : type == PORT_MATERIAL ? (uint64_t)MATERIAL_PC_SIZE : 0;

            if (!size || regs[r].name == PCWALK_NONE)
                continue;

            for (uint32_t i = read_count; i--;)
            {
                if (reads[i].file >= regs[r].file || !port_same_at(&reads[i], &regs[r]) || reads[i].size != size)
                    continue;

                if (!zb_push(type == PORT_IMAGE ? &p->images : &p->materials, port_named_t { regs[r].name, reads[i].file }))
                    return false;

                break;
            }
        }
    }

    for (uint32_t i = 0; i < p->images.count; ++i)
        if (!zb_hash_insert(&p->image_hash, zb_hash_text(p->walk->text + p->images.items[i].name), i))
            return false;

    for (uint32_t i = 0; i < p->materials.count; ++i)
        if (!zb_hash_insert(&p->material_hash, zb_hash_text(p->walk->text + p->materials.items[i].name), i) ||
            !zb_hash_insert(&p->material_file_hash, p->materials.items[i].file, i))
            return false;

    p->named_ready = true;

    return true;
}

static uint64_t named_file(const port_t* p, const zb_vec_t<port_named_t>* list, const zb_hash_t* hash, const char* name)
{
    const uint64_t key = zb_hash_text(name);
    uint32_t cursor = ZB_HASH_START;
    uint32_t at = 0;
    uint32_t best = ZB_HASH_START;

    while (zb_hash_next(hash, key, &cursor, &at))
        if (at < best && at < list->count && !strcmp(p->walk->text + list->items[at].name, name))
            best = at;

    return best == ZB_HASH_START ? ZB_NO_FILE : list->items[best].file;
}

static uint64_t material_root(port_t* p, uint64_t field)
{
    int32_t type = -1;
    const char* const name = port_referenced(p, field, &type);

    if (name && type == PORT_MATERIAL)
    {
        const uint64_t named = named_file(p, &p->materials, &p->material_hash, name);

        if (named != ZB_NO_FILE)
            return named;
    }

    uint64_t target;

    if (!port_follow(p, field, &target))
        return ZB_NO_FILE;

    uint32_t cursor = ZB_HASH_START;
    uint32_t at = 0;

    while (zb_hash_next(&p->material_file_hash, target, &cursor, &at))
        if (at < p->materials.count && p->materials.items[at].file == target)
            return target;

    return ZB_NO_FILE;
}

float port_texel_scale(port_t* p, uint64_t material_field, bool* ruled)
{
    *ruled = false;

    if (p->ps4_origin)
        return 1.0f;

    if (!named_ready(p))
        return TEXEL_DENSITY_SCALE;

    const uint64_t root = material_root(p, material_field);

    if (root == ZB_NO_FILE)
        return TEXEL_DENSITY_SCALE;

    uint32_t cursor = ZB_HASH_START;
    uint32_t known = 0;

    while (zb_hash_next(&p->scale_hash, root, &cursor, &known))
        if (known < p->scale_roots.count && known < p->scale_values.count && p->scale_roots.items[known] == root)
        {
            *ruled = p->scale_values.items[known] > 0;
            return *ruled ? p->scale_values.items[known] : TEXEL_DENSITY_SCALE;
        }

    double full = 0;
    double resident = 0;
    const uint32_t count = port_b(p, root + TEXTURE_COUNT);
    uint64_t table;

    if (count && port_q(p, root + TEXTURE_TABLE) && port_follow(p, root + TEXTURE_TABLE, &table) && table + (uint64_t)TEXTURE_ENTRY * count <= p->zone_size)
    {
        for (uint32_t e = 0; e < count; ++e)
        {
            int32_t type = -1;
            const char* const name = port_referenced(p, table + TEXTURE_ENTRY * (uint64_t)e, &type);

            if (!name || type != PORT_IMAGE)
                continue;

            const uint64_t image = named_file(p, &p->images, &p->image_hash, name);
            int64_t area = 0;
            int image_parts = 0;
            bool own = false;

            if (image != ZB_NO_FILE)
            {
                gnm_image_t info;

                t7_gnm_image(p->zone + image, &info);

                if (!info.reference)
                {
                    area = (int64_t)info.width * info.height;
                    image_parts = info.parts;
                    own = true;
                }
            }

            if (!own && !stock_image(name, &area, &image_parts))
                continue;

            if (image_parts < 2 || area <= 0)
                continue;

            const double size = sqrt((double)area);
            const int parts = image_parts < STOCK_MOST_PARTS ? image_parts : STOCK_MOST_PARTS;

            full += size;
            resident += size / (double)(1 << (parts - 1));
        }
    }

    float scale = 0;

    if (resident > 0)
    {
        const double ratio = full / resident;

        scale = (float)(1 / (ratio * ratio));
    }

    if (zb_push(&p->scale_roots, root) && zb_push(&p->scale_values, scale))
        zb_hash_insert(&p->scale_hash, root, p->scale_roots.count - 1);

    *ruled = scale > 0;

    return *ruled ? scale : TEXEL_DENSITY_SCALE;
}

static bool shared_surface(trav_t* t, uint64_t* shared)
{
    port_t* const p = t->p;

    if (!copy(t, "shared surface data", SHARED, shared))
        return false;

    if (port_q(p, *shared + 0x10) != PORT_INLINE || (port_b(p, *shared) & 1))
        return true;

    const uint32_t size = port_d(p, *shared + 0x18);

    if (!size)
        return true;

    const pcwalk_span_t* read;

    if (!peek(t, "mesh payload", size, PCWALK_SPAN_READ, &read))
        return false;

    zb_rw_take(t->rw);

    zb_struct_t s;

    if (!zb_struct_rebuild(&s, t->rw, read, size, false) || !zb_struct_move_all(&s))
        return false;

    const uint32_t count = port_d(p, *shared + 4);
    const uint32_t offset = port_d(p, *shared + 0x20);

    if ((uint64_t)offset + (uint64_t)count * 16 > size)
    {
        zb_struct_abandon(&s);
        return zb_rw_fail(t->rw, "%s: mesh vertex records run past the payload", t->label);
    }

    static const int fields[2] = { 8, 12 };

    port_repack_normals(s.data, offset, 16, count, fields, 2);

    return zb_struct_commit(&s);
}

static bool mesh(trav_t* t)
{
    port_t* const p = t->p;
    const pcwalk_span_t* root_read;

    if (!peek(t, "mesh root", MESH_ROOT, PCWALK_SPAN_READ, &root_read))
        return false;

    const uint64_t root = root_read->file;

    zb_rw_take(t->rw);

    zb_struct_t s;

    if (!zb_struct_rebuild(&s, t->rw, root_read, MESH_ROOT, false) || !zb_struct_move_all(&s))
        return false;

    bool ok = xstring(t, root);
    uint64_t shared = ZB_NO_FILE;

    if (ok && port_q(p, root + 0x70) == PORT_INLINE)
        ok = shared_surface(t, &shared);

    if (ok && port_q(p, root + 0x68))
    {
        const uint32_t surfaces = port_b(p, root + 0x3C);
        uint64_t records;

        ok = copy(t, "surfaces", (uint64_t)SURFACE * surfaces, &records);

        for (uint32_t i = 0; ok && i < surfaces && records != ZB_NO_FILE; ++i)
        {
            const uint64_t record = records + (uint64_t)SURFACE * i;
            uint64_t ignored;

            if (port_q(p, record + 0x10) == PORT_INLINE)
                ok = shared_surface(t, &ignored);

            if (!ok || port_q(p, record + 0x18) != PORT_INLINE)
                continue;

            const uint32_t lists = port_b(p, record + 1);
            uint64_t vertex_lists;

            ok = copy(t, "vertex lists", 16ull * lists, &vertex_lists);

            for (uint32_t v = 0; ok && v < lists && vertex_lists != ZB_NO_FILE; ++v)
            {
                if (port_q(p, vertex_lists + 16ull * v + 8) != PORT_INLINE)
                    continue;

                uint64_t tree;
                uint64_t at;

                ok = copy(t, "collision tree", 0x38, &tree);

                if (ok && port_q(p, tree + 0x20))
                    ok = copy(t, "collision tree nodes", 16ull * port_d(p, tree + 0x18), &at);

                if (ok && port_q(p, tree + 0x30))
                    ok = copy(t, "collision tree leafs", 2ull * port_d(p, tree + 0x28), &at);
            }
        }
    }

    const uint64_t key = port_q(p, root + 0x48);

    if (ok && key && shared == ZB_NO_FILE)
    {
        const pcwalk_pointer_t* const ptr = t7_pcwalk_pointer(p->index, root + 0x70);
        uint64_t at;

        if (ptr && ptr->kind == PCWALK_POINTER_PACKED && t7_pcwalk_file_offset(p->index, ptr->block, ptr->target, root + 0x70, &at))
            shared = at;
    }

    if (ok && key && shared != ZB_NO_FILE && (port_b(p, shared) & 1))
    {
        port_stream_t stream;

        memset(&stream, 0, sizeof(stream));
        stream.key = key;
        stream.kind = PORT_STREAM_MESH;
        memcpy(stream.data, p->zone + shared, SHARED);
        stream.pc_size = port_d(p, shared + 0x18);
        stream.ps4_size = stream.pc_size;

        if (!port_add_stream(p, &stream))
            ok = zb_rw_fail(t->rw, "out of memory for streams");
    }

    if (!ok)
    {
        zb_struct_abandon(&s);
        return false;
    }

    return zb_struct_commit(&s);
}

static bool nested_asset(trav_t* t, int32_t type)
{
    uint32_t end;
    const pcwalk_registration_t* reg;

    if (!port_nested_end(t->p, t->rw, type, &end, &reg))
        return false;

    if (type == PORT_PHYS_PRESET || type == PORT_PHYS_CONSTRAINTS)
        return zb_rw_copy_to(t->rw, end);

    const uint32_t start = t->rw->position;

    if (!port_nested(t->p, t->rw, type, end))
        return false;

    if (t->rw->position != end)
        return zb_rw_fail(t->rw, "%s: embedded %s '%s' converted %u reads of %u", t->label, port_type_name(type), port_registration_name(t->p, reg),
            t->rw->position - start, end - start);

    return true;
}

static bool nested_mesh(trav_t* t, uint64_t field)
{
    return port_q(t->p, field) < PORT_INLINE_ALIAS || mesh(t);
}

static bool model(trav_t* t)
{
    port_t* const p = t->p;
    const pcwalk_span_t* root_read;

    if (!peek(t, "model root", PC_MODEL, PCWALK_SPAN_READ, &root_read))
        return false;

    const uint64_t root = root_read->file;

    zb_rw_take(t->rw);

    zb_struct_t s;

    if (!zb_struct_rebuild(&s, t->rw, root_read, PS4_MODEL, false) || !zb_struct_move(&s, 0, 0, PC_ONLY_FIELD) ||
        !zb_struct_move(&s, PC_ONLY_FIELD + 8, PC_ONLY_FIELD, PC_MODEL - PC_ONLY_FIELD - 8) || !zb_struct_commit(&s))
        return false;

    const int bones = port_b(p, root + 8);
    const int root_bones = port_b(p, root + 9);
    const int cosmetic = port_w(p, root + 10);
    const int total = bones + cosmetic;
    uint64_t at;

    if (!xstring(t, root))
        return false;

    const struct
    {
        uint32_t    field;
        const char* role;
        int64_t     size;
    } arrays[] = {
        { 0x10, "bone names", 4ll * total },
        { 0x18, "parent list", (int64_t)(total - root_bones) },
        { 0x20, "quats", 8ll * (total - root_bones) },
        { 0x28, "translations", 16ll * (total - root_bones) },
        { 0x30, "part classification", (int64_t)total },
        { 0x38, "base matrices", 32ll * total },
    };

    for (const auto& a : arrays)
        if (port_q(p, root + a.field) == PORT_INLINE && a.size && !copy(t, a.role, (uint64_t)a.size, &at))
            return false;

    for (int lod = 0; lod < 8; ++lod)
        if (!nested_mesh(t, root + 0x88 + 8ull * lod))
            return false;

    if (port_q(p, root + 0xC8))
    {
        const uint32_t lods = port_d(p, root + 0x40);
        uint64_t materials;

        if (!copy(t, "lod materials", 24ull * lods, &materials))
            return false;

        for (uint32_t i = 0; i < lods && materials != ZB_NO_FILE; ++i)
        {
            const uint64_t entry = materials + 24ull * i;
            const uint32_t count = port_w(p, entry);
            uint64_t pointers = ZB_NO_FILE;

            if (port_q(p, entry + 8))
            {
                if (!copy(t, "material pointers", 8ull * count, &pointers))
                    return false;

                for (uint32_t m = 0; m < count && pointers != ZB_NO_FILE; ++m)
                    if (port_q(p, pointers + 8ull * m) >= PORT_INLINE_ALIAS && !nested_asset(t, PORT_MATERIAL))
                        return false;
            }

            if (port_q(p, entry + 16) && count)
            {
                const pcwalk_span_t* read;

                if (!peek(t, "texel density", 4ull * count, PCWALK_SPAN_READ, &read))
                    return false;

                zb_rw_take(t->rw);

                zb_struct_t d;

                if (!zb_struct_rebuild(&d, t->rw, read, 4 * count, false) || !zb_struct_move_all(&d))
                    return false;

                for (uint32_t m = 0; m < count; ++m)
                {
                    float value;

                    memcpy(&value, d.data + 4 * m, 4);

                    if (value == 0)
                        continue;

                    bool ruled = false;
                    const float scale = pointers != ZB_NO_FILE ? port_texel_scale(p, pointers + 8ull * m, &ruled) : TEXEL_DENSITY_SCALE;

                    value *= scale;
                    memcpy(d.data + 4 * m, &value, 4);
                }

                if (!zb_struct_commit(&d))
                    return false;
            }
        }
    }

    if (port_q(p, root + 0xD8))
    {
        const uint32_t count = port_d(p, root + 0xE0);
        uint64_t array;

        if (!copy(t, "root 0xD8 array", 48ull * count, &array))
            return false;

        for (uint32_t i = 0; i < count && array != ZB_NO_FILE; ++i)
            if (port_q(p, array + 48ull * i) && !copy(t, "root 0xD8 sub-array", 48ull * port_d(p, array + 48ull * i + 8), &at))
                return false;
    }

    const uint32_t flags = port_d(p, root + 0x11C);
    const uint64_t bone_info = port_q(p, root + 0xE8);

    if (bone_info && (!(flags & 0x10000000) || bone_info == PORT_INLINE) && bones && !copy(t, "bone info", 44ull * bones, &at))
        return false;

    if (!nested_mesh(t, root + 0x110))
        return false;

    if (port_q(p, root + 0x128) >= PORT_INLINE_ALIAS && !nested_asset(t, PORT_PHYS_PRESET))
        return false;

    if (port_q(p, root + 0x130))
    {
        const uint32_t geoms = port_b(p, root + 0x118);
        uint64_t array;

        if (!copy(t, "phys geoms", 16ull * geoms, &array))
            return false;

        for (uint32_t i = 0; i < geoms && array != ZB_NO_FILE; ++i)
        {
            if (!port_q(p, array + 16ull * i))
                continue;

            uint64_t list;

            if (!copy(t, "phys geom list", 24, &list))
                return false;

            if (!port_q(p, list + 8))
                continue;

            const uint32_t count = port_d(p, list);
            uint64_t items;

            if (!copy(t, "phys geom items", 72ull * count, &items))
                return false;

            for (uint32_t j = 0; j < count && items != ZB_NO_FILE; ++j)
            {
                if (port_q(p, items + 72ull * j) != PORT_INLINE)
                    continue;

                uint64_t brush;

                if (!copy(t, "phys brush", 112, &brush))
                    return false;

                if (port_q(p, brush + 0x20))
                {
                    const uint32_t sides = port_d(p, brush + 0x1C);
                    uint64_t side_array;

                    if (!copy(t, "phys brush sides", 16ull * sides, &side_array))
                        return false;

                    for (uint32_t k = 0; k < sides && side_array != ZB_NO_FILE; ++k)
                        if (port_q(p, side_array + 16ull * k) == PORT_INLINE && !copy(t, "phys brush side", 20, &at))
                            return false;
                }

                if (port_q(p, brush + 0x60) == PORT_INLINE && port_d(p, brush + 0x58) && !copy(t, "phys brush 0x60", 12ull * port_d(p, brush + 0x58), &at))
                    return false;

                if (port_q(p, brush + 0x68) == PORT_INLINE && port_d(p, brush + 0x1C) && !copy(t, "phys brush 0x68", 20ull * port_d(p, brush + 0x1C), &at))
                    return false;
            }
        }
    }

    if (port_q(p, root + 0x138) >= PORT_INLINE_ALIAS && !nested_asset(t, PORT_PHYS_CONSTRAINTS))
        return false;

    if (port_q(p, root + 0x148))
    {
        const uint32_t count = port_d(p, root + 0x140);
        uint64_t attachments;

        if (!copy(t, "attachments", 40ull * count, &attachments))
            return false;

        for (uint32_t i = 0; i < count && attachments != ZB_NO_FILE; ++i)
            if (port_q(p, attachments + 40ull * i) >= PORT_INLINE_ALIAS && !model(t))
                return false;
    }

    return true;
}

bool port_xmodel(port_t* p, zb_rewrite_t* rw, int32_t type)
{
    char label[PORT_TEXT_SIZE];
    const char* const name = zb_pc_name(p->b, rw->pc);

    snprintf(label, sizeof(label), "%s '%s'", port_type_name(p->walk->assets[rw->pc].type), name ? name : "");

    trav_t t = { p, rw, label };

    return type == PORT_XMODEL ? model(&t) : mesh(&t);
}
