#include "TITLES/T7/maps/pcwalk.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdlib.h>
#include <string.h>

static constexpr uint64_t ASSET_ENTRY = 16;
static constexpr uint64_t ASSET_HEADER_SLOT = 8;
static constexpr uint64_t POINTER_SIZE = 8;
static constexpr uint64_t OFFSET_MASK = 0x0FFFFFFFFFFFFFFFull;
static constexpr uint64_t NO_FILE = ~0ull;
static constexpr int BLOCK_TEMP = 0;

template <typename T, typename Less>
static bool stable_sort(T* items, uint32_t count, Less less)
{
    if (count < 2)
        return true;

    T* const scratch = (T*)codx_malloc((size_t)count * sizeof(T));

    if (!scratch)
        return false;

    T* from = items;
    T* to = scratch;

    for (uint32_t width = 1; width < count; width = width > count / 2 ? count : width * 2)
    {
        for (uint32_t low = 0; low < count; low += 2 * width)
        {
            const uint32_t middle = low + width < count ? low + width : count;
            const uint32_t high = middle + width < count ? middle + width : count;
            uint32_t a = low;
            uint32_t b = middle;
            uint32_t at = low;

            while (a < middle && b < high)
                to[at++] = less(from[b], from[a]) ? from[b++] : from[a++];

            while (a < middle)
                to[at++] = from[a++];

            while (b < high)
                to[at++] = from[b++];
        }

        T* const swap = from;
        from = to;
        to = swap;
    }

    if (from != items)
        memcpy(items, from, (size_t)count * sizeof(T));

    codx_free(scratch);

    return true;
}

template <typename T, typename Same>
static uint32_t keep_last(T* items, uint32_t count, Same same)
{
    uint32_t kept = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        if (i + 1 < count && same(items[i], items[i + 1]))
            continue;

        items[kept++] = items[i];
    }

    return kept;
}

static uint64_t slot_key(int block, uint64_t offset)
{
    return ((uint64_t)(uint32_t)block << 60) | (offset & OFFSET_MASK);
}

static const char* registration_name(const pcwalk_t* walk, const pcwalk_registration_t* registration)
{
    const char* const name = t7_pcwalk_text(walk, registration->name);

    return name ? name : "";
}

const char* t7_pcwalk_name(const pcwalk_t* walk, const pcwalk_registration_t* registration)
{
    return registration ? registration_name(walk, registration) : "";
}

static const pcwalk_registration_t* registration_of(const pcwalk_t* walk, int32_t asset, int32_t registration)
{
    if (asset < 0 || (uint32_t)asset >= walk->asset_count || registration < 0)
        return nullptr;

    const pcwalk_asset_t& item = walk->assets[asset];

    if ((uint32_t)registration >= item.registration_count)
        return nullptr;

    return &walk->registrations[item.registration + (uint32_t)registration];
}

static uint32_t first_file_after(const pcwalk_index_t* index, uint64_t file)
{
    uint32_t low = 0;
    uint32_t high = index->file_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (index->by_file[middle].file <= file)
            low = middle + 1;
        else
            high = middle;
    }

    return low;
}

static uint32_t first_file_from(const pcwalk_index_t* index, uint64_t file)
{
    uint32_t low = 0;
    uint32_t high = index->file_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (index->by_file[middle].file < file)
            low = middle + 1;
        else
            high = middle;
    }

    return low;
}

bool t7_pcwalk_file_offset(const pcwalk_index_t* index, int block, uint64_t offset, uint64_t near, uint64_t* file)
{
    *file = NO_FILE;

    if (block < 0 || block >= PCWALK_BLOCKS)
        return false;

    if (block == BLOCK_TEMP)
    {
        const uint32_t before = near == NO_FILE ? index->file_count : first_file_from(index, near);

        for (uint32_t j = before; j--;)
        {
            const pcwalk_place_t& place = index->by_file[j];

            if (place.block == BLOCK_TEMP && place.offset <= offset && offset < place.offset + place.size)
            {
                *file = place.file + (offset - place.offset);
                return true;
            }
        }

        return false;
    }

    const pcwalk_place_t* const places = index->by_block[block];
    uint32_t low = 0;
    uint32_t high = index->block_count[block];

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (places[middle].offset <= offset)
            low = middle + 1;
        else
            high = middle;
    }

    if (!low)
        return false;

    const pcwalk_place_t& found = places[low - 1];

    if (offset >= found.offset + found.size)
        return false;

    *file = found.file + (offset - found.offset);

    return true;
}

bool t7_pcwalk_block_address(const pcwalk_index_t* index, uint64_t file, int* block, uint64_t* offset)
{
    *block = -1;
    *offset = 0;

    const uint32_t at = first_file_after(index, file);

    if (!at)
        return false;

    const pcwalk_place_t& place = index->by_file[at - 1];

    if (file >= place.file + place.size || place.block < 0)
        return false;

    *block = place.block;
    *offset = place.offset + (file - place.file);

    return true;
}

int32_t t7_pcwalk_asset_at(const pcwalk_index_t* index, uint64_t file)
{
    const uint32_t at = first_file_after(index, file);

    if (!at)
        return -2;

    const pcwalk_place_t& place = index->by_file[at - 1];

    return file < place.file + place.size ? place.asset : -2;
}

const pcwalk_pointer_t* t7_pcwalk_pointer(const pcwalk_index_t* index, uint64_t field)
{
    uint32_t low = 0;
    uint32_t high = index->pointer_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (index->pointers[middle].field < field)
            low = middle + 1;
        else
            high = middle;
    }

    return low < index->pointer_count && index->pointers[low].field == field ? &index->pointers[low] : nullptr;
}

uint32_t t7_pcwalk_pointers_in(const pcwalk_index_t* index, uint64_t start, uint64_t size, uint32_t* first)
{
    uint32_t low = 0;
    uint32_t high = index->pointer_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (index->pointers[middle].field < start)
            low = middle + 1;
        else
            high = middle;
    }

    *first = low;

    uint32_t count = 0;

    while (low + count < index->pointer_count && index->pointers[low + count].field + POINTER_SIZE <= start + size)
        ++count;

    return count;
}

bool t7_pcwalk_follow(const pcwalk_index_t* index, uint64_t field, uint64_t* file)
{
    const pcwalk_pointer_t* const pointer = t7_pcwalk_pointer(index, field);

    *file = NO_FILE;

    return pointer && t7_pcwalk_file_offset(index, pointer->block, pointer->target, field, file);
}

static const pcwalk_owner_t* owner_of(const pcwalk_index_t* index, int block, uint64_t offset)
{
    const uint64_t key = slot_key(block, offset);
    uint32_t low = 0;
    uint32_t high = index->owner_count;

    if (block < 0)
        return nullptr;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (index->owners[middle].key < key)
            low = middle + 1;
        else
            high = middle;
    }

    return low < index->owner_count && index->owners[low].key == key ? &index->owners[low] : nullptr;
}

int32_t t7_pcwalk_alias_owner(const pcwalk_index_t* index, int block, uint64_t offset)
{
    const pcwalk_owner_t* const owner = owner_of(index, block, offset);

    return owner ? owner->asset : -1;
}

const pcwalk_alias_t* t7_pcwalk_alias(const pcwalk_index_t* index, int block, uint64_t offset)
{
    const pcwalk_owner_t* const owner = owner_of(index, block, offset);

    return owner ? &index->walk->aliases[owner->alias] : nullptr;
}

const pcwalk_registration_t* t7_pcwalk_alias_registration(const pcwalk_index_t* index, int block, uint64_t offset)
{
    const pcwalk_alias_t* const alias = t7_pcwalk_alias(index, block, offset);

    return alias ? registration_of(index->walk, alias->asset, alias->registration) : nullptr;
}

const pcwalk_registration_t* t7_pcwalk_inline_registration(const pcwalk_index_t* index, uint64_t field)
{
    uint32_t low = 0;
    uint32_t high = index->inline_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (index->inlines[middle].field < field)
            low = middle + 1;
        else
            high = middle;
    }

    if (low >= index->inline_count || index->inlines[low].field != field)
        return nullptr;

    return registration_of(index->walk, index->inlines[low].asset, index->inlines[low].registration);
}

const pcwalk_registration_t* t7_pcwalk_referenced(const pcwalk_index_t* index, uint64_t field)
{
    const pcwalk_t* const walk = index->walk;
    const pcwalk_pointer_t* const pointer = t7_pcwalk_pointer(index, field);
    const pcwalk_registration_t* registration = nullptr;

    if (!pointer)
        return nullptr;

    if (pointer->kind == PCWALK_POINTER_INLINE || pointer->kind == PCWALK_POINTER_INLINE_ALIAS)
    {
        registration = t7_pcwalk_inline_registration(index, field);
    }
    else
    {
        if (pointer->kind == PCWALK_POINTER_PACKED_ALIAS)
            registration = t7_pcwalk_alias_registration(index, pointer->block, pointer->target);

        if (!registration)
        {
            uint64_t cell;

            if (!t7_pcwalk_file_offset(index, pointer->block, pointer->target, field, &cell))
                return nullptr;

            const uint64_t table = walk->asset_table;

            if (cell >= table && cell < table + ASSET_ENTRY * walk->asset_count)
            {
                const pcwalk_asset_t& asset = walk->assets[(cell - table) / ASSET_ENTRY];

                if (!asset.registration_count)
                    return nullptr;

                registration = &walk->registrations[asset.registration + asset.registration_count - 1];
            }
            else
            {
                registration = t7_pcwalk_inline_registration(index, cell);
            }
        }
    }

    return registration && registration_name(walk, registration)[0] ? registration : nullptr;
}

const pcwalk_registration_t* t7_pcwalk_registration_at(const pcwalk_index_t* index, int block, uint64_t offset, uint64_t file)
{
    const pcwalk_t* const walk = index->walk;
    uint32_t low = 0;
    uint32_t high = index->by_header_count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;
        const pcwalk_registration_t& item = walk->registrations[index->by_header[middle]];

        if (item.block < block || (item.block == block && item.offset < offset))
            low = middle + 1;
        else
            high = middle;
    }

    uint32_t end = low;

    while (end < index->by_header_count && walk->registrations[index->by_header[end]].block == block &&
           walk->registrations[index->by_header[end]].offset == offset)
        ++end;

    if (end == low)
        return nullptr;

    if (block != BLOCK_TEMP)
        return &walk->registrations[index->by_header[low]];

    uint32_t found = low;

    while (found < end && walk->registrations[index->by_header[found]].file <= file)
        ++found;

    return &walk->registrations[index->by_header[found < end ? found : end - 1]];
}

static int compare_cell(const pcwalk_t* walk, int32_t type, const char* name, const pcwalk_cell_t& cell)
{
    if (type != cell.type)
        return type < cell.type ? -1 : 1;

    const char* const other = t7_pcwalk_text(walk, cell.name);

    return strcmp(name, other ? other : "");
}

const pcwalk_cell_t* t7_pcwalk_header_cell(const pcwalk_index_t* index, int32_t type, const char* name)
{
    uint32_t low = 0;
    uint32_t high = index->cell_count;

    if (!name)
        name = "";

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (compare_cell(index->walk, type, name, index->cells[middle]) > 0)
            low = middle + 1;
        else
            high = middle;
    }

    return low < index->cell_count && !compare_cell(index->walk, type, name, index->cells[low]) ? &index->cells[low] : nullptr;
}

static bool add_cell(pcwalk_cell_t* cells, uint32_t* count, uint32_t capacity, const pcwalk_registration_t* registration, int block, uint64_t offset)
{
    if (*count >= capacity)
        return false;

    cells[*count] = { offset, registration->name, *count, registration->type, (int8_t)block };
    ++*count;

    return true;
}

static bool build_cells(pcwalk_index_t* index)
{
    const pcwalk_t* const walk = index->walk;
    const uint32_t capacity = walk->alias_count + index->pointer_count + walk->asset_count + 1;
    pcwalk_cell_t* const cells = (pcwalk_cell_t*)codx_malloc((size_t)capacity * sizeof(pcwalk_cell_t));
    uint32_t count = 0;

    if (!cells)
        return false;

    for (uint32_t a = 0; a < walk->asset_count; ++a)
    {
        const pcwalk_asset_t& asset = walk->assets[a];

        for (uint32_t i = 0; i < asset.alias_count; ++i)
        {
            const pcwalk_alias_t& alias = walk->aliases[asset.alias + i];
            const pcwalk_registration_t* const known = registration_of(walk, (int32_t)a, alias.registration);

            if (known)
            {
                if (registration_name(walk, known)[0])
                    add_cell(cells, &count, capacity, known, alias.slot_block, alias.slot);

                continue;
            }

            const pcwalk_registration_t* const found = t7_pcwalk_registration_at(index, alias.header_block, alias.header, asset.start);

            if (found)
                add_cell(cells, &count, capacity, found, alias.slot_block, alias.slot);
        }
    }

    for (uint32_t i = 0; i < index->pointer_count; ++i)
    {
        const pcwalk_pointer_t& pointer = index->pointers[i];

        if (pointer.kind != PCWALK_POINTER_INLINE && pointer.kind != PCWALK_POINTER_INLINE_ALIAS)
            continue;

        const pcwalk_registration_t* registration = t7_pcwalk_inline_registration(index, pointer.field);

        if (!registration)
        {
            if (walk->inline_count)
                continue;

            registration = t7_pcwalk_registration_at(index, pointer.block, pointer.target, pointer.field);

            if (!registration)
                continue;
        }

        if (!registration_name(walk, registration)[0])
            continue;

        int block;
        uint64_t offset;

        if (t7_pcwalk_block_address(index, pointer.field, &block, &offset) && block != BLOCK_TEMP)
            add_cell(cells, &count, capacity, registration, block, offset);
    }

    for (uint32_t a = 0; a < walk->asset_count; ++a)
    {
        const pcwalk_asset_t& asset = walk->assets[a];

        if (!asset.registration_count)
            continue;

        int block;
        uint64_t offset;

        if (t7_pcwalk_block_address(index, walk->asset_table + ASSET_ENTRY * a + ASSET_HEADER_SLOT, &block, &offset))
            add_cell(cells, &count, capacity, &walk->registrations[asset.registration + asset.registration_count - 1], block, offset);
    }

    const bool sorted = stable_sort(cells, count, [walk](const pcwalk_cell_t& x, const pcwalk_cell_t& y) {
        const char* const name = t7_pcwalk_text(walk, x.name);

        return compare_cell(walk, x.type, name ? name : "", y) < 0;
    });

    if (!sorted)
    {
        codx_free(cells);
        return false;
    }

    uint32_t kept = 0;

    for (uint32_t i = 0; i < count; ++i)
    {
        const char* const name = t7_pcwalk_text(walk, cells[i].name);

        if (kept && !compare_cell(walk, cells[i].type, name ? name : "", cells[kept - 1]))
            continue;

        cells[kept++] = cells[i];
    }

    index->cells = cells;
    index->cell_count = kept;

    return true;
}

bool t7_pcwalk_index(const pcwalk_t* walk, pcwalk_index_t* index)
{
    memset(index, 0, sizeof(*index));
    index->walk = walk;

    if (!walk->recorded)
        return false;

    uint32_t per_block[PCWALK_BLOCKS] = {};
    uint32_t sized = 0;

    for (uint32_t i = 0; i < walk->span_count; ++i)
    {
        const pcwalk_span_t& span = walk->spans[i];

        if (!span.size)
            continue;

        ++sized;

        if (span.block >= 0 && span.block < PCWALK_BLOCKS)
            ++per_block[span.block];
    }

    index->by_file = (pcwalk_place_t*)codx_malloc((size_t)(sized ? sized : 1) * sizeof(pcwalk_place_t));

    for (int b = 0; b < PCWALK_BLOCKS; ++b)
        index->by_block[b] = (pcwalk_place_t*)codx_malloc((size_t)(per_block[b] ? per_block[b] : 1) * sizeof(pcwalk_place_t));

    index->pointers = (pcwalk_pointer_t*)codx_malloc((size_t)(walk->pointer_count ? walk->pointer_count : 1) * sizeof(pcwalk_pointer_t));
    index->owners = (pcwalk_owner_t*)codx_malloc((size_t)(walk->alias_count ? walk->alias_count : 1) * sizeof(pcwalk_owner_t));
    index->inlines = (pcwalk_inline_t*)codx_malloc((size_t)(walk->inline_count ? walk->inline_count : 1) * sizeof(pcwalk_inline_t));
    index->by_header = (uint32_t*)codx_malloc((size_t)(walk->registration_count ? walk->registration_count : 1) * sizeof(uint32_t));

    bool ok = index->by_file && index->pointers && index->owners && index->inlines && index->by_header;

    for (int b = 0; b < PCWALK_BLOCKS; ++b)
        ok = ok && index->by_block[b];

    if (!ok)
    {
        t7_pcwalk_index_free(index);
        return false;
    }

    for (uint32_t i = 0; i < walk->span_count; ++i)
    {
        const pcwalk_span_t& span = walk->spans[i];
        const pcwalk_place_t place = { span.offset, span.size, span.file, span.asset, span.block, span.kind };

        if (!span.size)
            continue;

        index->by_file[index->file_count++] = place;

        if (span.block >= 0 && span.block < PCWALK_BLOCKS)
            index->by_block[span.block][index->block_count[span.block]++] = place;
    }

    ok = stable_sort(index->by_file, index->file_count, [](const pcwalk_place_t& x, const pcwalk_place_t& y) { return x.file < y.file; });

    for (int b = 0; ok && b < PCWALK_BLOCKS; ++b)
        ok = stable_sort(index->by_block[b], index->block_count[b],
            [](const pcwalk_place_t& x, const pcwalk_place_t& y) { return x.offset < y.offset || (x.offset == y.offset && x.file < y.file); });

    memcpy(index->pointers, walk->pointers, (size_t)walk->pointer_count * sizeof(pcwalk_pointer_t));
    ok = ok && stable_sort(index->pointers, walk->pointer_count, [](const pcwalk_pointer_t& x, const pcwalk_pointer_t& y) { return x.field < y.field; });
    index->pointer_count = keep_last(index->pointers, walk->pointer_count, [](const pcwalk_pointer_t& x, const pcwalk_pointer_t& y) { return x.field == y.field; });

    for (uint32_t a = 0; a < walk->asset_count; ++a)
    {
        const pcwalk_asset_t& asset = walk->assets[a];

        for (uint32_t i = 0; i < asset.alias_count; ++i)
        {
            const pcwalk_alias_t& alias = walk->aliases[asset.alias + i];

            index->owners[index->owner_count++] = { slot_key(alias.slot_block, alias.slot), (int32_t)a, asset.alias + i };
        }
    }

    ok = ok && stable_sort(index->owners, index->owner_count, [](const pcwalk_owner_t& x, const pcwalk_owner_t& y) { return x.key < y.key; });
    index->owner_count = keep_last(index->owners, index->owner_count, [](const pcwalk_owner_t& x, const pcwalk_owner_t& y) { return x.key == y.key; });

    memcpy(index->inlines, walk->inlines, (size_t)walk->inline_count * sizeof(pcwalk_inline_t));
    ok = ok && stable_sort(index->inlines, walk->inline_count, [](const pcwalk_inline_t& x, const pcwalk_inline_t& y) { return x.field < y.field; });
    index->inline_count = keep_last(index->inlines, walk->inline_count, [](const pcwalk_inline_t& x, const pcwalk_inline_t& y) { return x.field == y.field; });

    for (uint32_t i = 0; i < walk->registration_count; ++i)
        index->by_header[i] = i;

    index->by_header_count = walk->registration_count;

    const pcwalk_registration_t* const registrations = walk->registrations;

    ok = ok && stable_sort(index->by_header, index->by_header_count, [registrations](uint32_t x, uint32_t y) {
        const pcwalk_registration_t& a = registrations[x];
        const pcwalk_registration_t& b = registrations[y];

        if (a.block != b.block)
            return a.block < b.block;

        if (a.offset != b.offset)
            return a.offset < b.offset;

        return a.file < b.file;
    });

    ok = ok && build_cells(index);

    if (!ok)
        t7_pcwalk_index_free(index);

    return ok;
}

void t7_pcwalk_index_free(pcwalk_index_t* index)
{
    for (int b = 0; b < PCWALK_BLOCKS; ++b)
        codx_free(index->by_block[b]);

    codx_free(index->by_file);
    codx_free(index->pointers);
    codx_free(index->owners);
    codx_free(index->inlines);
    codx_free(index->by_header);
    codx_free(index->cells);
    memset(index, 0, sizeof(*index));
}
