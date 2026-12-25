#include "TITLES/T7/maps/pcwalk.hpp"
#include "SHARED/core/bytes.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>

static constexpr uint64_t INLINE = ~0ull;
static constexpr uint64_t INLINE_ALIAS = ~0ull - 1;
static constexpr uint64_t OFFSET_MASK = 0x0FFFFFFFFFFFFFFFull;
static constexpr uint64_t SIZE_MASK = 0xFFFFFFFFull;
static constexpr uint64_t COUNT_LIMIT = 1ull << 26;
static constexpr uint64_t STRING_LIMIT = 1ull << 20;
static constexpr uint64_t LIST_HEADER = 48;
static constexpr uint64_t ASSET_ENTRY = 16;
static constexpr uint64_t STRING_CELL = 8;
static constexpr uint64_t LIST_STRINGS = 0x08;
static constexpr uint64_t LIST_DEPEND_COUNT = 0x10;
static constexpr uint64_t LIST_DEPENDS = 0x18;
static constexpr uint64_t LIST_ASSET_COUNT = 0x20;
static constexpr uint64_t LIST_ASSETS = 0x28;
static constexpr uint32_t SCRIPT_ALIGN = 8;
static constexpr uint32_t DEPEND_ALIGN = 4;
static constexpr uint32_t TABLE_ALIGN = 8;
static constexpr uint64_t ALIAS_SIZE = 8;
static constexpr int FRAMES_MAX = 128;
static constexpr int CONTEXT_MAX = 160;
static constexpr uint32_t STACK_MAX = 256;
static constexpr uint8_t BLOCK_TEMP = 0;
static constexpr uint8_t BLOCK_RUNTIME_VIRTUAL = 1;
static constexpr uint8_t BLOCK_RUNTIME_PHYSICAL = 2;
static constexpr uint8_t BLOCK_VIRTUAL = 5;
static constexpr uint8_t BLOCK_STREAMER = 8;
static constexpr uint8_t BLOCK_MEMMAPPED = 9;
static constexpr size_t ARENA_BLOCK = (size_t)1 << 20;
static constexpr size_t ARENA_ALIGN = 16;
static constexpr uint32_t LIST_FIRST = 256;
static constexpr uint32_t LIST_LIMIT = 0x40000000u;
static constexpr uint8_t ROOT_ASSET = 0x80;
static constexpr uint8_t ROOT_STRINGS = 0x81;
static constexpr uint8_t ROOT_DEPENDS = 0x82;
static constexpr int TAG_FORWARD_HIT = 0;
static constexpr int TAG_FORWARD_MISS = 1;
static constexpr int TAG_HIT = 2;
static constexpr int TAG_MISS = 3;
static constexpr size_t LINE_SIZE = 1024;
static constexpr size_t HEADER_VERSION = 8;
static constexpr size_t HEADER_SERVER = 12;
static constexpr size_t HEADER_COMPRESSION = 13;
static constexpr size_t HEADER_PLATFORM = 14;
static constexpr size_t HEADER_ENCRYPTED = 15;
static constexpr size_t HEADER_ZONE_SIZE = 0x90;
static constexpr size_t HEADER_EXTERNAL_SIZE = 0x98;
static constexpr size_t HEADER_BLOCK_SIZES = 0xA8;
static constexpr size_t HEADER_NAME = 0xF8;
static constexpr uint8_t COMPRESSION_MAX = 2;
static const char ZONE_MAGIC[] = "TAff0000";

static const char* const KIND_NAMES[] = { "xstring", "pointer", "inline_array", "blob", "array", "embedded", "script_string", "side_effect" };

enum action_t : uint8_t
{
    ACTION_NONE,
    ACTION_IGNORED,
    ACTION_INLINE,
    ACTION_ALIAS,
    ACTION_OFFSET,
};

enum stream_t : int
{
    STREAM_FAILED = -1,
    STREAM_HIDDEN = 0,
    STREAM_READ = 1,
    STREAM_EMPTY = 2,
};

template <typename T>
struct list_t
{
    T*       items;
    uint32_t count;
    uint32_t capacity;
};

template <typename T>
static bool add(list_t<T>* list, const T& item)
{
    if (list->count == list->capacity)
    {
        if (list->capacity >= LIST_LIMIT)
            return false;

        const uint32_t capacity = list->capacity ? list->capacity * 2 : LIST_FIRST;
        T* const grown = (T*)codx_realloc(list->items, (size_t)capacity * sizeof(T));

        if (!grown)
            return false;

        list->items = grown;
        list->capacity = capacity;
    }

    list->items[list->count++] = item;

    return true;
}

template <typename T>
static void drop(list_t<T>* list)
{
    codx_free(list->items);
    list->items = nullptr;
    list->count = 0;
    list->capacity = 0;
}

template <typename T>
static T* take(list_t<T>* list, uint32_t* count)
{
    T* const items = list->items;

    *count = list->count;
    list->items = nullptr;
    list->count = 0;
    list->capacity = 0;

    return items;
}

struct arena_block_t
{
    arena_block_t* previous;
    size_t         size;
    size_t         used;
};

struct arena_t
{
    arena_block_t* top;
    arena_block_t* spare;
};

struct arena_mark_t
{
    arena_block_t* block;
    size_t         used;
};

struct capture_t
{
    uint64_t offset;
    uint32_t text;
    uint32_t name_at;
    int8_t   block;
};

struct frame_t
{
    const uint8_t* data;
    uint64_t       file;
    uint64_t       offset;
    uint64_t       count;
    capture_t*     capture;
    uint32_t       size;
    int16_t        type;
    int8_t         block;
    bool           has_count;
};

struct context_t
{
    int32_t  asset;
    uint32_t offset;
    int16_t  type;
    uint8_t  kind;
};

struct ref_t
{
    uint64_t offset;
    uint8_t  kind;
    uint8_t  block;
    bool     forward;
};

struct range_t
{
    uint64_t start;
    uint64_t end;
};

struct queued_t
{
    uint64_t size;
    uint64_t offset;
    int32_t  asset;
    int8_t   block;
};

struct entry_t
{
    uint64_t pos;
    uint8_t  block;
};

struct walker_t
{
    const pcwalk_tables_t*        tables;
    const pcwalk_header_t*        header;
    pcwalk_reader_t*              reader;
    pcwalk_t*                     out;
    bool                          record;
    bool                          failed;
    uint64_t                      pos;
    uint64_t                      cursor;
    uint64_t                      saved[PCWALK_BLOCKS];
    bool                          ps4;
    uint8_t                       current;
    uint32_t                      depth;
    entry_t                       stack[STACK_MAX];
    frame_t                       frames[FRAMES_MAX];
    int                           frame_count;
    context_t                     context[CONTEXT_MAX];
    int                           context_count;
    int32_t                       asset_index;
    int32_t                       asset_type;
    uint64_t                      asset_start;
    uint32_t                      asset_registration;
    arena_t                       arena;
    uint8_t*                      needs;
    list_t<uint64_t>              alias_slots;
    list_t<uint64_t>              string_starts;
    list_t<range_t>               ranges[PCWALK_BLOCKS];
    list_t<ref_t>                 refs;
    list_t<queued_t>              delay;
    list_t<pcwalk_asset_t>        assets;
    list_t<pcwalk_span_t>         spans;
    list_t<pcwalk_registration_t> registrations;
    list_t<pcwalk_pointer_t>      pointers;
    list_t<pcwalk_alias_t>        aliases;
    list_t<pcwalk_alias_t>        data_aliases;
    list_t<pcwalk_inline_t>       inlines;
    list_t<pcwalk_script_t>       scripts;
    list_t<pcwalk_text_t>         texts;
    list_t<char>                  text;
    list_t<uint32_t>              script_list;
    list_t<uint32_t>              depend_list;
};

static uint8_t* arena_data(arena_block_t* block)
{
    return (uint8_t*)(block + 1);
}

static arena_mark_t arena_mark(const arena_t* arena)
{
    return { arena->top, arena->top ? arena->top->used : 0 };
}

static uint8_t* arena_alloc(arena_t* arena, size_t size)
{
    size = (size + ARENA_ALIGN - 1) & ~(ARENA_ALIGN - 1);

    if (arena->top && arena->top->size - arena->top->used >= size)
    {
        uint8_t* const at = arena_data(arena->top) + arena->top->used;
        arena->top->used += size;
        return at;
    }

    arena_block_t* block = nullptr;

    if (arena->spare && arena->spare->size >= size)
    {
        block = arena->spare;
        arena->spare = nullptr;
    }
    else
    {
        const size_t want = size > ARENA_BLOCK ? size : ARENA_BLOCK;

        block = (arena_block_t*)codx_malloc(sizeof(arena_block_t) + want);

        if (!block)
            return nullptr;

        block->size = want;
    }

    block->previous = arena->top;
    block->used = size;
    arena->top = block;

    return arena_data(block);
}

static void arena_release(arena_t* arena, arena_mark_t mark)
{
    while (arena->top && arena->top != mark.block)
    {
        arena_block_t* const block = arena->top;

        arena->top = block->previous;

        if (!arena->spare || arena->spare->size < block->size)
        {
            codx_free(arena->spare);
            arena->spare = block;
        }
        else
        {
            codx_free(block);
        }
    }

    if (arena->top)
        arena->top->used = mark.used;
}

static void arena_free(arena_t* arena)
{
    arena_release(arena, { nullptr, 0 });
    codx_free(arena->spare);
    arena->spare = nullptr;
}

static uint64_t read_width(const uint8_t* at, uint32_t width)
{
    uint64_t value = 0;

    memcpy(&value, at, width);

    return value;
}

static void append(char* out, size_t size, size_t* used, const char* format, ...) __attribute__((format(printf, 4, 5)));

static void append(char* out, size_t size, size_t* used, const char* format, ...)
{
    if (*used + 1 >= size)
        return;

    va_list args;
    va_start(args, format);
    const int written = vsnprintf(out + *used, size - *used, format, args);
    va_end(args);

    if (written > 0)
        *used = *used + (size_t)written < size ? *used + (size_t)written : size - 1;
}

static const char* root_name(const walker_t* w, int32_t type)
{
    if (type < 0 || type >= PCWALK_ASSET_TYPES || !w->tables->roots[type].name)
        return "None";

    return w->tables->roots[type].name;
}

static void part_text(const walker_t* w, char* out, size_t size, size_t* used, uint8_t kind, int16_t type, uint32_t offset, int32_t asset)
{
    if (*used)
        append(out, size, used, " / ");

    if (kind == ROOT_ASSET)
        append(out, size, used, "asset %d %s", asset, root_name(w, type));
    else if (kind == ROOT_STRINGS)
        append(out, size, used, "ScriptStringList");
    else if (kind == ROOT_DEPENDS)
        append(out, size, used, "DependList");
    else
        append(out, size, used, "%s+0x%x(%s)", w->tables->types[type].name, offset, KIND_NAMES[kind]);
}

static void context_path(const walker_t* w, char* out, size_t size)
{
    size_t used = 0;

    out[0] = 0;

    for (int i = 0; i < w->context_count; ++i)
        part_text(w, out, size, &used, w->context[i].kind, w->context[i].type, w->context[i].offset, w->context[i].asset);
}

static bool fail(walker_t* w, const char* format, ...) __attribute__((format(printf, 2, 3)));

static bool fail(walker_t* w, const char* format, ...)
{
    if (w->failed)
        return false;

    va_list args;
    va_start(args, format);
    vsnprintf(w->out->error, sizeof(w->out->error), format, args);
    va_end(args);

    context_path(w, w->out->path, sizeof(w->out->path));
    w->failed = true;

    return false;
}

static bool out_of_memory(walker_t* w)
{
    return fail(w, "out of memory at stream offset 0x%llx", (unsigned long long)w->pos);
}

static void note_temp(walker_t* w)
{
    if (w->current == BLOCK_TEMP && w->cursor > w->out->temp_high)
        w->out->temp_high = w->cursor;
}

static bool vm_push(walker_t* w, uint8_t block)
{
    if (block == BLOCK_MEMMAPPED)
        block = w->current;

    if (w->depth >= STACK_MAX)
        return fail(w, "stream stack overflow");

    const uint8_t entry = w->current;

    if (block != w->current)
    {
        w->saved[w->current] = w->cursor;
        w->current = block;
        w->cursor = w->saved[block];
        w->saved[block] = 0;
    }

    w->stack[w->depth++] = { w->cursor, entry };

    return true;
}

static bool vm_pop(walker_t* w)
{
    if (!w->depth)
        return fail(w, "stream stack underflow");

    const entry_t entry = w->stack[--w->depth];

    if (w->current == BLOCK_TEMP)
        w->cursor = entry.pos;

    const uint64_t value = w->cursor;

    if (entry.block != w->current)
    {
        w->saved[w->current] = value;
        w->current = entry.block;
        w->cursor = w->saved[entry.block];
        w->saved[entry.block] = 0;
    }

    return true;
}

static void vm_alloc(walker_t* w, uint32_t align, int8_t* block, uint64_t* offset)
{
    const uint64_t mask = (uint64_t)(align ? align : 1) - 1;

    if (!w->ps4 || w->current != BLOCK_STREAMER)
        w->cursor = (w->cursor + mask) & ~mask;

    note_temp(w);
    *block = (int8_t)w->current;
    *offset = w->cursor;
}

static void vm_advance(walker_t* w, uint64_t size)
{
    w->cursor += size;
    note_temp(w);
}

static bool vm_place(walker_t* w, int8_t block, uint64_t offset, uint64_t size)
{
    if (block < 0 || block >= PCWALK_BLOCKS)
        return true;

    return add(&w->ranges[block], range_t { offset, offset + (size & SIZE_MASK) }) || out_of_memory(w);
}

static uint64_t vm_position(const walker_t* w, uint8_t block)
{
    return block == w->current ? w->cursor : w->saved[block];
}

static uint64_t slot_key(uint64_t block, uint64_t offset)
{
    return (block << 60) | (offset & OFFSET_MASK);
}

static bool add_alias_slot(walker_t* w, int8_t block, uint64_t offset)
{
    if (block < 0)
        return true;

    return add(&w->alias_slots, slot_key((uint64_t)block, offset)) || out_of_memory(w);
}

static bool vm_insert_pointer(walker_t* w, uint64_t* slot)
{
    if (w->depth >= STACK_MAX)
        return fail(w, "stream stack overflow");

    const uint8_t entry = w->current;
    uint64_t base;

    if (w->current == BLOCK_VIRTUAL)
    {
        base = w->cursor;
    }
    else
    {
        w->saved[w->current] = w->cursor;
        w->current = BLOCK_VIRTUAL;
        base = w->saved[BLOCK_VIRTUAL];
        w->saved[BLOCK_VIRTUAL] = 0;
    }

    *slot = (base + 7) & ~7ull;
    w->stack[w->depth++] = { base, entry };
    w->cursor = *slot + ALIAS_SIZE;

    if (!vm_pop(w))
        return false;

    return add_alias_slot(w, (int8_t)BLOCK_VIRTUAL, *slot) && vm_place(w, (int8_t)BLOCK_VIRTUAL, *slot, ALIAS_SIZE);
}

static bool reader_failed(walker_t* w, uint64_t at)
{
    const char* const error = w->reader->error ? w->reader->error(w->reader->context) : nullptr;

    if (error && error[0])
        return fail(w, "the zone stream failed at stream offset 0x%llx: %s", (unsigned long long)at, error);

    return false;
}

static const uint8_t* fetch(walker_t* w, uint64_t size, bool keep)
{
    static const uint8_t empty[1] = { 0 };

    if (!size)
        return empty;

    const uint8_t* direct = nullptr;
    uint8_t* copy = nullptr;
    uint64_t done = 0;

    while (done < size)
    {
        const uint8_t* data = nullptr;
        size_t available = 0;

        if (!w->reader->chunk(w->reader->context, &data, &available) || !available)
        {
            if (!reader_failed(w, w->pos + done))
                fail(w, "read of %llu bytes at stream offset 0x%llx runs past the end (0x%llx)", (unsigned long long)size, (unsigned long long)w->pos,
                    (unsigned long long)(w->pos + done));

            return nullptr;
        }

        const size_t now = (uint64_t)available < size - done ? available : (size_t)(size - done);

        if (keep)
        {
            if (!done && now == size && w->reader->stable)
            {
                direct = data;
            }
            else
            {
                if (!copy)
                {
                    copy = arena_alloc(&w->arena, (size_t)size);

                    if (!copy)
                    {
                        out_of_memory(w);
                        return nullptr;
                    }
                }

                memcpy(copy + done, data, now);
            }
        }

        w->reader->consume(w->reader->context, now);
        done += now;
    }

    w->pos += size;

    if (!keep)
        return empty;

    return direct ? direct : copy;
}

static bool read_string(walker_t* w, uint64_t* length, uint32_t* text)
{
    uint64_t total = 0;

    *text = w->record ? w->text.count : PCWALK_NONE;

    for (;;)
    {
        const uint8_t* data = nullptr;
        size_t available = 0;

        if (!w->reader->chunk(w->reader->context, &data, &available) || !available)
        {
            if (!reader_failed(w, w->pos + total))
                fail(w, "string at stream offset 0x%llx has no terminator", (unsigned long long)w->pos);

            return false;
        }

        const uint8_t* const end = (const uint8_t*)memchr(data, 0, available);
        const size_t now = end ? (size_t)(end - data) + 1 : available;

        if (w->record)
            for (size_t i = 0; i < now; ++i)
                if (!add(&w->text, (char)data[i]))
                    return out_of_memory(w);

        w->reader->consume(w->reader->context, now);
        total += now;

        if (end)
            break;
    }

    if (total > STRING_LIMIT)
        return fail(w, "string of %llu bytes at stream offset 0x%llx", (unsigned long long)total, (unsigned long long)w->pos);

    w->pos += total;
    *length = total;

    return true;
}

static bool record_span(walker_t* w, uint8_t kind, uint64_t file, uint64_t size, int8_t block, uint64_t offset, int32_t asset)
{
    if (!w->record)
        return true;

    return add(&w->spans, pcwalk_span_t { file, size, offset, asset, block, kind }) || out_of_memory(w);
}

static bool record_pointer(walker_t* w, uint64_t field, uint8_t kind, int8_t block, uint64_t target)
{
    if (!w->record)
        return true;

    return add(&w->pointers, pcwalk_pointer_t { field, target, kind, block }) || out_of_memory(w);
}

static uint8_t inline_kind(uint64_t value)
{
    return value == INLINE_ALIAS ? PCWALK_POINTER_INLINE_ALIAS : PCWALK_POINTER_INLINE;
}

static bool record_packed(walker_t* w, uint64_t field, uint64_t value, bool alias)
{
    const uint64_t packed = value - 1;

    return record_pointer(w, field, alias ? PCWALK_POINTER_PACKED_ALIAS : PCWALK_POINTER_PACKED, (int8_t)(packed >> 60), packed & OFFSET_MASK);
}

static int load_stream(walker_t* w, uint64_t size, bool keep, const uint8_t** data, uint64_t* file)
{
    size &= SIZE_MASK;
    *data = nullptr;
    *file = w->pos;

    if (!size)
        return STREAM_EMPTY;

    const uint8_t block = w->current;

    switch (block)
    {
    case 0:
    case 5:
    case 6:
    {
        const uint8_t* const read = fetch(w, size, keep);

        if (!read)
            return STREAM_FAILED;

        if (!record_span(w, PCWALK_SPAN_READ, *file, size, (int8_t)block, w->cursor, w->asset_index))
            return STREAM_FAILED;

        vm_advance(w, size);
        *data = keep ? read : nullptr;

        return STREAM_READ;
    }
    case 1:
    case 2:
        vm_advance(w, size);
        return STREAM_HIDDEN;
    case 3:
    case 4:
        if (!add(&w->delay, queued_t { size, w->cursor, w->asset_index, (int8_t)block }))
        {
            out_of_memory(w);
            return STREAM_FAILED;
        }

        vm_advance(w, size);
        return STREAM_HIDDEN;
    case 7:
        return STREAM_HIDDEN;
    case 8:
        if (!w->ps4)
            vm_advance(w, size);

        return STREAM_HIDDEN;
    default:
        vm_advance(w, size);
        return STREAM_EMPTY;
    }
}

static const frame_t* lookup(walker_t* w, int16_t base)
{
    if (!w->frame_count)
    {
        fail(w, "no enclosing %s instance for a field reference", base < 0 ? "self" : w->tables->types[base].name);
        return nullptr;
    }

    if (base < 0)
        return &w->frames[w->frame_count - 1];

    for (int i = w->frame_count - 1; i >= 0; --i)
        if (w->frames[i].type == base)
            return &w->frames[i];

    fail(w, "no enclosing %s instance for a field reference", w->tables->types[base].name);

    return nullptr;
}

static bool read_field(walker_t* w, const frame_t* frame, uint64_t offset, uint32_t width, uint64_t* value)
{
    if (!frame->data || offset + width > frame->size)
        return fail(w, "field read at +0x%llx (%u bytes) outside a %u-byte struct", (unsigned long long)offset, width, frame->size);

    *value = read_width(frame->data + offset, width);

    return true;
}

static bool eval(walker_t* w, uint32_t index, uint64_t* value, uint32_t* width)
{
    if (index == PCWALK_NONE || index >= w->tables->expr_count)
        return fail(w, "missing expression");

    const pcwalk_expr_t& x = w->tables->exprs[index];

    switch (x.op)
    {
    case PCWALK_OP_CONST:
        *value = x.value;
        *width = 8;
        return true;
    case PCWALK_OP_FIELD:
    {
        const frame_t* const frame = lookup(w, x.base);

        if (!frame || !read_field(w, frame, x.value, x.width, value))
            return false;

        *width = x.width;
        return true;
    }
    case PCWALK_OP_PARAM:
        for (int i = w->frame_count - 1; i >= 0; --i)
        {
            if (w->frames[i].has_count && x.value == 1)
            {
                *value = w->frames[i].count;
                *width = 8;
                return true;
            }
        }

        return fail(w, "parameter %llu is not available", (unsigned long long)x.value);
    case PCWALK_OP_UNSUPPORTED:
    {
        const frame_t* const top = w->frame_count > 0 ? &w->frames[w->frame_count - 1] : nullptr;
        const char* const type = top && top->type >= 0 ? w->tables->types[top->type].name : "?";

        return fail(w, "unsupported expression %u in %s (asset %d, type %d)", index, type, (int)w->asset_index, (int)w->asset_type);
    }
    default:
        break;
    }

    uint64_t a;
    uint64_t b;
    uint32_t ignored;

    if (!eval(w, x.a, &a, &ignored) || !eval(w, x.b, &b, &ignored))
        return false;

    switch (x.op)
    {
    case PCWALK_OP_ADD:
        *value = a + b;
        break;
    case PCWALK_OP_SUB:
        *value = a - b;
        break;
    case PCWALK_OP_MUL:
        *value = a * b;
        break;
    case PCWALK_OP_SHL:
        *value = a << (b & 63);
        break;
    case PCWALK_OP_SHR:
        *value = a >> (b & 63);
        break;
    case PCWALK_OP_AND:
        *value = a & b;
        break;
    case PCWALK_OP_OR:
        *value = a | b;
        break;
    case PCWALK_OP_XOR:
        *value = a ^ b;
        break;
    case PCWALK_OP_DIV:
        *value = b ? a / b : 0;
        break;
    default:
        return fail(w, "unknown operator %u", x.op);
    }

    *width = 8;

    return true;
}

static int64_t sign(uint64_t value, uint32_t width)
{
    if (width >= 8)
        return (int64_t)value;

    const uint32_t bits = 8 * width;
    const uint64_t mask = (1ull << bits) - 1;

    value &= mask;

    if (value >> (bits - 1))
        return (int64_t)(value | ~mask);

    return (int64_t)value;
}

static bool test(walker_t* w, uint32_t index, bool* result);

static bool test_all(walker_t* w, uint32_t first, uint32_t count, bool want, bool* result)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        bool hit;

        if (!test(w, w->tables->lists[first + i], &hit))
            return false;

        if (hit == want)
        {
            *result = want;
            return true;
        }
    }

    *result = !want;

    return true;
}

static bool test(walker_t* w, uint32_t index, bool* result)
{
    if (index >= w->tables->test_count)
        return fail(w, "unsupported condition %u", index);

    const pcwalk_test_t& c = w->tables->tests[index];

    switch (c.op)
    {
    case PCWALK_TEST_ALL:
        return test_all(w, c.a, c.b, false, result);
    case PCWALK_TEST_ANY:
        return test_all(w, c.a, c.b, true, result);
    case PCWALK_TEST_NOT:
    {
        bool inner;

        if (!test(w, c.a, &inner))
            return false;

        *result = !inner;
        return true;
    }
    default:
        break;
    }

    uint64_t a;
    uint64_t b;
    uint32_t wa;
    uint32_t wb;

    if (!eval(w, c.a, &a, &wa) || !eval(w, c.b, &b, &wb))
        return false;

    switch (c.op)
    {
    case PCWALK_TEST_EQ:
    case PCWALK_TEST_NE:
    {
        const uint32_t width = wa < wb ? wa : wb;
        const uint64_t mask = width >= 8 ? ~0ull : (1ull << (8 * width)) - 1;
        const bool same = (a & mask) == (b & mask);

        *result = c.op == PCWALK_TEST_EQ ? same : !same;
        return true;
    }
    case PCWALK_TEST_LT:
        *result = a < b;
        return true;
    case PCWALK_TEST_LE:
        *result = a <= b;
        return true;
    case PCWALK_TEST_GT:
        *result = a > b;
        return true;
    case PCWALK_TEST_GE:
        *result = a >= b;
        return true;
    case PCWALK_TEST_LT_SIGNED:
        *result = sign(a, wa) < sign(b, wb);
        return true;
    case PCWALK_TEST_LE_SIGNED:
        *result = sign(a, wa) <= sign(b, wb);
        return true;
    case PCWALK_TEST_GT_SIGNED:
        *result = sign(a, wa) > sign(b, wb);
        return true;
    case PCWALK_TEST_GE_SIGNED:
        *result = sign(a, wa) >= sign(b, wb);
        return true;
    default:
        return fail(w, "unsupported condition %u", index);
    }
}

static bool holds(walker_t* w, uint32_t first, uint32_t count, bool* result)
{
    for (uint32_t i = 0; i < count; ++i)
    {
        bool hit;

        if (!test(w, w->tables->lists[first + i], &hit))
            return false;

        if (!hit)
        {
            *result = false;
            return true;
        }
    }

    *result = true;

    return true;
}

static action_t slot_action(uint8_t rule, uint64_t value)
{
    if (rule == PCWALK_RULE_READ)
        return ACTION_INLINE;

    if (!value)
        return ACTION_NONE;

    switch (rule)
    {
    case PCWALK_RULE_ASSET:
        return value == INLINE || value == INLINE_ALIAS ? ACTION_INLINE : ACTION_ALIAS;
    case PCWALK_RULE_INLINE_OR_OFFSET:
        return value == INLINE ? ACTION_INLINE : ACTION_OFFSET;
    case PCWALK_RULE_INLINE_OR_ALIAS:
        return value == INLINE ? ACTION_INLINE : ACTION_ALIAS;
    case PCWALK_RULE_INLINE_ONLY:
        return value == INLINE ? ACTION_INLINE : ACTION_IGNORED;
    case PCWALK_RULE_NONZERO_INLINE:
    case PCWALK_RULE_ALWAYS:
        return ACTION_INLINE;
    default:
        return ACTION_OFFSET;
    }
}

static bool check_offset(walker_t* w, uint64_t value, uint8_t kind)
{
    const uint64_t v = value - 1;
    const uint64_t block = v >> 60;
    const uint64_t offset = v & OFFSET_MASK;
    const uint64_t limit = block < PCWALK_BLOCKS ? w->header->block_size[block] : 0;

    if (block >= PCWALK_BLOCKS || offset >= limit)
    {
        ++w->out->misses;

        return fail(w, "slot value 0x%llx is not a valid packed offset (block %llu, offset 0x%llx, block size 0x%llx)", (unsigned long long)value,
            (unsigned long long)block, (unsigned long long)offset, (unsigned long long)limit);
    }

    return add(&w->refs, ref_t { offset, kind, (uint8_t)block, offset >= vm_position(w, (uint8_t)block) }) || out_of_memory(w);
}

static uint32_t register_asset(walker_t* w, int32_t type, int8_t block, uint64_t offset, const capture_t* capture)
{
    if (!w->record)
        return 0;

    pcwalk_registration_t item;

    memset(&item, 0, sizeof(item));
    item.offset = offset;
    item.file = w->pos;
    item.name = capture ? capture->text : PCWALK_NONE;
    item.name_offset = capture ? capture->offset : 0;
    item.name_block = capture ? capture->block : -1;
    item.asset = w->asset_index;
    item.type = type;
    item.block = block;

    if (!add(&w->registrations, item))
    {
        out_of_memory(w);
        return PCWALK_NONE;
    }

    return w->registrations.count - 1 - w->asset_registration;
}

static bool record_alias(walker_t* w, list_t<pcwalk_alias_t>* list, uint64_t slot, int8_t block, uint64_t header, uint32_t registration)
{
    if (!w->record)
        return true;

    return add(list, pcwalk_alias_t { slot, header, w->asset_index, registration == PCWALK_NONE ? -1 : (int32_t)registration, (int8_t)BLOCK_VIRTUAL, block }) ||
           out_of_memory(w);
}

static bool load_struct(walker_t* w, int16_t type, bool at, const uint8_t* data, uint64_t size, uint64_t file, int8_t block, uint64_t offset, bool has_count,
    uint64_t count, capture_t* capture);

static bool with_push(walker_t* w, int8_t push)
{
    return push < 0 || vm_push(w, (uint8_t)push);
}

static bool end_push(walker_t* w, int8_t push, bool ok)
{
    if (push < 0)
        return ok;

    const bool popped = vm_pop(w);

    return ok && popped;
}

static bool count_of(walker_t* w, const pcwalk_slot_t& spec, uint64_t* count)
{
    if (spec.count == PCWALK_NONE)
        return fail(w, "array without a count");

    uint32_t width;

    if (!eval(w, spec.count, count, &width))
        return false;

    *count &= SIZE_MASK;

    if (*count > COUNT_LIMIT)
        return fail(w, "element count %llu is not plausible", (unsigned long long)*count);

    return true;
}

static bool walk_xstring(walker_t* w, int8_t* block, uint64_t* offset, uint32_t* text)
{
    vm_alloc(w, 1, block, offset);

    const uint64_t file = w->pos;
    uint64_t length;

    if (!read_string(w, &length, text))
        return false;

    if (!add(&w->string_starts, slot_key((uint64_t)*block, *offset)))
        return out_of_memory(w);

    if (!vm_place(w, *block, *offset, length))
        return false;

    if (!w->ps4 || w->current != BLOCK_STREAMER)
        vm_advance(w, length);

    if (!record_span(w, PCWALK_SPAN_STRING, file, length, *block, *offset, w->asset_index))
        return false;

    if (w->record && !add(&w->texts, pcwalk_text_t { file, *offset, *text, (uint32_t)(length - 1), *block }))
        return out_of_memory(w);

    return true;
}

static bool walk_pointer(walker_t* w, const pcwalk_slot_t& spec, uint64_t value, uint64_t field)
{
    int8_t block;
    uint64_t offset;

    vm_alloc(w, spec.align, &block, &offset);

    if (!record_pointer(w, field, inline_kind(value), block, offset))
        return false;

    uint64_t slot = 0;
    const bool inserted = value == INLINE_ALIAS && spec.alias;

    if (inserted && !vm_insert_pointer(w, &slot))
        return false;

    capture_t capture = { 0, PCWALK_NONE, PCWALK_NONE, -1 };
    const bool asset = spec.asset >= 0;

    if (asset && spec.asset < PCWALK_ASSET_TYPES && w->tables->names[spec.asset] >= 0)
        capture.name_at = (uint32_t)w->tables->names[spec.asset];

    uint64_t size = 0;

    if (spec.bytes != PCWALK_NONE)
    {
        uint32_t width;

        if (!eval(w, spec.bytes, &size, &width))
            return false;

        size &= SIZE_MASK;
    }

    if (!load_struct(w, spec.target, true, nullptr, size, 0, -1, 0, false, 0, asset ? &capture : nullptr))
        return false;

    if (!asset)
        return !inserted || record_alias(w, &w->data_aliases, slot, block, offset, PCWALK_NONE);

    const uint32_t registration = register_asset(w, spec.asset, block, offset, &capture);

    if (w->failed)
        return false;

    if (inserted && !record_alias(w, &w->aliases, slot, block, offset, registration))
        return false;

    if (w->record && !add(&w->inlines, pcwalk_inline_t { field, w->asset_index, (int32_t)registration }))
        return out_of_memory(w);

    return true;
}

static bool walk_inline_array(walker_t* w, const pcwalk_slot_t& spec, uint64_t value, uint64_t field, uint64_t count)
{
    const pcwalk_type_t& element = w->tables->types[spec.target];
    const uint64_t stride = spec.element_size;
    int8_t block;
    uint64_t offset;

    vm_alloc(w, spec.align, &block, &offset);

    if (!record_pointer(w, field, inline_kind(value), block, offset))
        return false;

    uint64_t size = count * stride;

    if (spec.bytes != PCWALK_NONE)
    {
        uint32_t width;

        if (!eval(w, spec.bytes, &size, &width))
            return false;
    }

    const arena_mark_t mark = arena_mark(&w->arena);
    const uint8_t* blob;
    uint64_t file;
    const int read = load_stream(w, size, w->needs[spec.target] != 0, &blob, &file);

    if (!vm_place(w, block, offset, size) || read == STREAM_FAILED)
    {
        arena_release(&w->arena, mark);
        return false;
    }

    bool ok = true;

    if (read != STREAM_HIDDEN)
    {
        if (!element.field_count)
        {
            ok = true;
        }
        else if (read == STREAM_EMPTY)
        {
            if ((size & SIZE_MASK) || count)
                ok = fail(w, "array of %s in block %u is not visible", element.name, w->current);
        }
        else if (count * stride > (size & SIZE_MASK))
        {
            ok = fail(w, "array of %llu x %llu bytes does not fit its %llu-byte read", (unsigned long long)count, (unsigned long long)stride,
                (unsigned long long)(size & SIZE_MASK));
        }
        else
        {
            for (uint64_t i = 0; ok && i < count; ++i)
                ok = load_struct(w, spec.target, false, blob ? blob + i * stride : nullptr, stride, file + i * stride, block, offset + i * stride, true, count,
                    nullptr);
        }
    }

    arena_release(&w->arena, mark);

    return ok;
}

static bool walk_blob(walker_t* w, const pcwalk_slot_t& spec, uint64_t value, uint64_t field)
{
    int8_t block;
    uint64_t offset;

    vm_alloc(w, spec.align, &block, &offset);

    if (!record_pointer(w, field, inline_kind(value), block, offset))
        return false;

    uint64_t size;
    uint32_t width;

    if (!eval(w, spec.bytes, &size, &width))
        return false;

    size &= SIZE_MASK;

    const uint8_t* data;
    uint64_t file;
    const int read = load_stream(w, size, false, &data, &file);

    return vm_place(w, block, offset, size) && read != STREAM_FAILED;
}

static bool walk_field(walker_t* w, int16_t owner, const pcwalk_slot_t& spec)
{
    const int frame_index = w->frame_count - 1;
    const frame_t frame = w->frames[frame_index];
    const uint64_t off = spec.offset;

    if (spec.kind == PCWALK_EMBEDDED)
    {
        if (off + spec.size > frame.size)
            return fail(w, "embedded %s does not fit", w->tables->types[spec.target].name);

        if (!with_push(w, spec.push))
            return false;

        const bool ok = load_struct(w, spec.target, false, frame.data + off, spec.size, frame.file + off, frame.block, frame.offset + off, false, 0, nullptr);

        return end_push(w, spec.push, ok);
    }

    if (spec.kind == PCWALK_ARRAY)
    {
        uint64_t count;

        if (!count_of(w, spec, &count))
            return false;

        const uint64_t stride = spec.element_size;

        if (off + count * stride > frame.size)
            return fail(w, "embedded array of %llu x %llu bytes at +0x%llx overflows %s", (unsigned long long)count, (unsigned long long)stride,
                (unsigned long long)off, w->tables->types[owner].name);

        if (!with_push(w, spec.push))
            return false;

        bool ok = true;

        for (uint64_t i = 0; ok && i < count; ++i)
            ok = load_struct(w, spec.target, false, frame.data + off + i * stride, stride, frame.file + off + i * stride, frame.block,
                frame.offset + off + i * stride, true, count, nullptr);

        return end_push(w, spec.push, ok);
    }

    uint64_t value;

    if (!read_field(w, &frame, off, 8, &value))
        return false;

    const action_t action = slot_action(spec.rule, value);
    const uint64_t slot_file = frame.file + off;

    if (action == ACTION_NONE || action == ACTION_IGNORED)
        return true;

    if (action == ACTION_OFFSET || action == ACTION_ALIAS)
    {
        const uint8_t kind = spec.kind == PCWALK_XSTRING ? PCWALK_OFFSET_STRING : action == ACTION_ALIAS ? PCWALK_OFFSET_ALIAS : PCWALK_OFFSET_DATA;

        if (!check_offset(w, value, kind))
            return false;

        if (!record_packed(w, slot_file, value, action == ACTION_ALIAS))
            return false;

        if (spec.kind == PCWALK_XSTRING && frame.capture && frame.capture->name_at == spec.offset)
        {
            frame.capture->block = (int8_t)((value - 1) >> 60);
            frame.capture->offset = (value - 1) & OFFSET_MASK;
        }

        return spec.asset < 0 || add_alias_slot(w, frame.block, frame.offset + off);
    }

    switch (spec.kind)
    {
    case PCWALK_XSTRING:
    {
        if (!with_push(w, spec.push))
            return false;

        int8_t block = -1;
        uint64_t offset = 0;
        uint32_t text = PCWALK_NONE;

        if (!end_push(w, spec.push, walk_xstring(w, &block, &offset, &text)))
            return false;

        if (frame.capture && frame.capture->name_at == spec.offset)
            frame.capture->text = text;

        return record_pointer(w, slot_file, inline_kind(value), block, offset);
    }
    case PCWALK_POINTER:
    {
        if (spec.target < 0)
            return fail(w, "inline value in an offset-only pointer");

        if (!with_push(w, spec.push))
            return false;

        if (!end_push(w, spec.push, walk_pointer(w, spec, value, slot_file)))
            return false;

        return spec.asset < 0 || add_alias_slot(w, frame.block, frame.offset + off);
    }
    case PCWALK_INLINE_ARRAY:
    {
        uint64_t count;

        if (!count_of(w, spec, &count))
            return false;

        if (spec.target < 0)
            return fail(w, "element type %d is missing", spec.target);

        if (!with_push(w, spec.push))
            return false;

        return end_push(w, spec.push, walk_inline_array(w, spec, value, slot_file, count));
    }
    case PCWALK_BLOB:
        if (!with_push(w, spec.push))
            return false;

        return end_push(w, spec.push, walk_blob(w, spec, value, slot_file));
    default:
        return fail(w, "unsupported field kind %s", spec.kind < sizeof(KIND_NAMES) / sizeof(KIND_NAMES[0]) ? KIND_NAMES[spec.kind] : "?");
    }
}

static bool walk_fields(walker_t* w, int16_t type)
{
    const pcwalk_tables_t* const t = w->tables;
    const pcwalk_type_t& s = t->types[type];

    for (uint32_t i = 0; i < s.field_count; ++i)
    {
        const pcwalk_slot_t& f = t->fields[s.field + i];

        if (f.kind == PCWALK_SIDE_EFFECT)
            continue;

        if (f.kind == PCWALK_SCRIPT_STRING)
        {
            bool hit;

            if (!holds(w, f.cond, f.cond_count, &hit))
                return false;

            const frame_t& frame = w->frames[w->frame_count - 1];

            if (hit && w->record && frame.data && f.offset + 4 <= frame.size &&
                !add(&w->scripts, pcwalk_script_t { frame.file + f.offset, read_u32(frame.data + f.offset), w->asset_index }))
                return out_of_memory(w);

            continue;
        }

        const pcwalk_slot_t* spec = &f;
        bool hit;

        if (f.variant_count)
        {
            spec = nullptr;

            for (uint32_t v = 0; v < f.variant_count; ++v)
            {
                const pcwalk_slot_t& variant = t->variants[f.variant + v];

                if (!holds(w, variant.cond, variant.cond_count, &hit))
                    return false;

                if (hit)
                {
                    spec = &variant;
                    break;
                }
            }

            if (!spec)
                continue;
        }
        else
        {
            if (!holds(w, f.cond, f.cond_count, &hit))
                return false;

            if (!hit)
                continue;
        }

        if (w->context_count >= CONTEXT_MAX)
            return fail(w, "%s nests deeper than %d fields", s.name, CONTEXT_MAX);

        w->context[w->context_count++] = { -1, f.offset, type, f.kind };

        if (!walk_field(w, type, *spec))
            return false;

        --w->context_count;
    }

    return true;
}

static bool load_struct(walker_t* w, int16_t type, bool at, const uint8_t* data, uint64_t size, uint64_t file, int8_t block, uint64_t offset, bool has_count,
    uint64_t count, capture_t* capture)
{
    if (type < 0 || (uint32_t)type >= w->tables->type_count)
        return fail(w, "struct type %d is missing from the catalog", type);

    const pcwalk_type_t& s = w->tables->types[type];
    const arena_mark_t mark = arena_mark(&w->arena);

    if (at)
    {
        block = (int8_t)w->current;
        offset = w->cursor;
        size = size ? size : s.size;

        const int read = load_stream(w, size, w->needs[type] != 0, &data, &file);

        if (!vm_place(w, block, offset, size) || read == STREAM_FAILED)
        {
            arena_release(&w->arena, mark);
            return false;
        }

        if (read == STREAM_HIDDEN)
        {
            arena_release(&w->arena, mark);
            return true;
        }

        if (read == STREAM_EMPTY)
        {
            arena_release(&w->arena, mark);
            return fail(w, "%s was placed in block %u, whose bytes this walker cannot see", s.name, w->current);
        }
    }

    if (w->frame_count >= FRAMES_MAX)
    {
        arena_release(&w->arena, mark);
        return fail(w, "%s nests deeper than %d structs", s.name, FRAMES_MAX);
    }

    w->frames[w->frame_count++] = { data, file, offset, count, capture, (uint32_t)size, type, block, has_count };

    bool ok = s.push < 0 || vm_push(w, (uint8_t)s.push);

    if (ok)
        ok = walk_fields(w, type);

    if (ok && s.push >= 0)
        ok = vm_pop(w);

    --w->frame_count;
    arena_release(&w->arena, mark);

    return ok;
}

static bool string_cells(walker_t* w, uint32_t count, uint32_t align, uint64_t pointer_field, uint64_t pointer_value, list_t<uint32_t>* list)
{
    int8_t block;
    uint64_t offset;

    vm_alloc(w, align, &block, &offset);

    if (!record_pointer(w, pointer_field, inline_kind(pointer_value), block, offset))
        return false;

    const arena_mark_t mark = arena_mark(&w->arena);
    const uint8_t* cells;
    uint64_t file;
    const int read = load_stream(w, STRING_CELL * count, true, &cells, &file);
    bool ok = vm_place(w, block, offset, STRING_CELL * count) && read != STREAM_FAILED;

    for (uint32_t i = 0; ok && cells && i < count; ++i)
    {
        const uint64_t value = read_u64(cells + STRING_CELL * i);
        uint32_t text = PCWALK_NONE;

        if (value == INLINE)
        {
            int8_t string_block;
            uint64_t string_offset;

            ok = walk_xstring(w, &string_block, &string_offset, &text) && record_pointer(w, file + STRING_CELL * i, PCWALK_POINTER_INLINE, string_block, string_offset);
        }
        else if (value)
        {
            ok = check_offset(w, value, PCWALK_OFFSET_STRING) && record_packed(w, file + STRING_CELL * i, value, false);
        }

        if (ok && w->record && !add(list, text))
            ok = out_of_memory(w);
    }

    arena_release(&w->arena, mark);

    return ok;
}

static bool walk_asset(walker_t* w, uint32_t index, uint32_t type, uint64_t value, uint64_t cell)
{
    const pcwalk_root_t* const root = type < (uint32_t)PCWALK_ASSET_TYPES ? &w->tables->roots[type] : nullptr;

    if (!root || !root->name || root->target < 0)
        return fail(w, "asset %u has type %u, which the catalog does not cover", index, type);

    w->context_count = 1;
    w->context[0] = { (int32_t)index, 0, (int16_t)type, ROOT_ASSET };

    const action_t action = slot_action(root->rule, value);
    const bool pushed = root->push >= 0;

    if (pushed && !vm_push(w, (uint8_t)root->push))
        return false;

    bool ok = true;

    if (action == ACTION_INLINE)
    {
        int8_t block;
        uint64_t offset;
        uint64_t slot = 0;
        const bool inserted = value == INLINE_ALIAS && root->alias;
        capture_t capture = { 0, PCWALK_NONE, PCWALK_NONE, -1 };

        if (w->tables->names[type] >= 0)
            capture.name_at = (uint32_t)w->tables->names[type];

        vm_alloc(w, root->align, &block, &offset);

        if (inserted)
            ok = vm_insert_pointer(w, &slot);

        if (ok)
            ok = load_struct(w, root->target, true, nullptr, 0, 0, -1, 0, false, 0, &capture);

        if (ok)
        {
            const uint32_t registration = register_asset(w, (int32_t)type, block, offset, &capture);

            ok = !w->failed && (!inserted || record_alias(w, &w->aliases, slot, block, offset, registration)) &&
                 record_pointer(w, cell, inline_kind(value), block, offset);
        }
    }
    else if (action == ACTION_ALIAS || action == ACTION_OFFSET)
    {
        ok = check_offset(w, value, action == ACTION_ALIAS ? PCWALK_OFFSET_ALIAS : PCWALK_OFFSET_DATA) && record_packed(w, cell, value, action == ACTION_ALIAS);
    }

    if (pushed)
        ok = vm_pop(w) && ok;

    if (!ok)
        return false;

    w->context_count = 0;

    return true;
}

static bool begin_asset(walker_t* w, uint32_t type)
{
    if (!w->record)
        return true;

    pcwalk_asset_t item;

    memset(&item, 0, sizeof(item));
    item.start = w->pos;
    item.type = (int32_t)type;
    item.span = w->spans.count;
    item.deferred = PCWALK_NONE;
    item.registration = w->registrations.count;
    item.alias = w->aliases.count;

    return add(&w->assets, item) || out_of_memory(w);
}

static void end_asset(walker_t* w)
{
    if (!w->record || !w->assets.count)
        return;

    pcwalk_asset_t& item = w->assets.items[w->assets.count - 1];

    item.end = w->pos;
    item.span_count = w->spans.count - item.span;
    item.registration_count = w->registrations.count - item.registration;
    item.alias_count = w->aliases.count - item.alias;
}

static bool walk_zone(walker_t* w)
{
    pcwalk_t* const out = w->out;
    const uint64_t list_file = w->pos;
    const arena_mark_t mark = arena_mark(&w->arena);
    const uint8_t* const header = fetch(w, LIST_HEADER, true);

    if (!header)
        return false;

    const uint32_t string_count = read_u32(header);
    const uint64_t strings = read_u64(header + LIST_STRINGS);
    const uint32_t depend_count = read_u32(header + LIST_DEPEND_COUNT);
    const uint64_t depends = read_u64(header + LIST_DEPENDS);
    const uint32_t asset_count = read_u32(header + LIST_ASSET_COUNT);
    const uint64_t assets = read_u64(header + LIST_ASSETS);

    arena_release(&w->arena, mark);

    if (!record_span(w, PCWALK_SPAN_READ, list_file, LIST_HEADER, -1, 0, -1))
        return false;

    out->listed_strings = string_count;
    out->listed_depends = depend_count;
    out->listed_assets = asset_count;

    if (!vm_push(w, BLOCK_VIRTUAL) || !vm_push(w, BLOCK_VIRTUAL))
        return false;

    if (strings)
    {
        w->context_count = 1;
        w->context[0] = { -1, 0, -1, ROOT_STRINGS };

        if (!string_cells(w, string_count, SCRIPT_ALIGN, list_file + LIST_STRINGS, strings, &w->script_list))
            return false;
    }

    if (!vm_pop(w))
        return false;

    if (depends)
    {
        w->context_count = 1;
        w->context[0] = { -1, 0, -1, ROOT_DEPENDS };

        if (!string_cells(w, depend_count, DEPEND_ALIGN, list_file + LIST_DEPENDS, depends, &w->depend_list))
            return false;
    }

    w->context_count = 0;

    if (assets)
    {
        int8_t block;
        uint64_t offset;

        vm_alloc(w, TABLE_ALIGN, &block, &offset);

        if (!record_pointer(w, list_file + LIST_ASSETS, inline_kind(assets), block, offset))
            return false;

        const arena_mark_t table_mark = arena_mark(&w->arena);
        const uint8_t* entries;
        uint64_t table_file;
        const int read = load_stream(w, ASSET_ENTRY * asset_count, true, &entries, &table_file);

        if (!vm_place(w, block, offset, ASSET_ENTRY * asset_count) || read == STREAM_FAILED)
            return false;

        out->asset_table = table_file;

        for (uint32_t i = 0; entries && i < asset_count; ++i)
        {
            const uint32_t type = read_u32(entries + ASSET_ENTRY * i);
            const uint64_t value = read_u64(entries + ASSET_ENTRY * i + 8);

            w->asset_index = (int32_t)i;
            w->asset_type = (int32_t)type;
            w->asset_start = w->pos;
            w->asset_registration = w->registrations.count;

            if (!begin_asset(w, type) || !walk_asset(w, i, type, value, table_file + ASSET_ENTRY * i + 8))
                return false;

            if (!add_alias_slot(w, block, offset + ASSET_ENTRY * i + 8))
                return false;

            end_asset(w);
        }

        arena_release(&w->arena, table_mark);
    }

    if (!vm_pop(w))
        return false;

    w->asset_index = -1;

    for (uint32_t i = 0; i < w->delay.count; ++i)
    {
        const queued_t& item = w->delay.items[i];
        const uint64_t file = w->pos;

        if (!fetch(w, item.size, false))
            return false;

        if (!record_span(w, PCWALK_SPAN_DEFER_READ, file, item.size, item.block, item.offset, item.asset))
            return false;

        if (w->record && item.asset >= 0 && (uint32_t)item.asset < w->assets.count)
        {
            pcwalk_asset_t& owner = w->assets.items[item.asset];

            if (owner.deferred == PCWALK_NONE)
                owner.deferred = w->spans.count - 1;

            ++owner.deferred_count;
        }
    }

    return true;
}

static int compare_keys(const void* a, const void* b)
{
    const uint64_t x = *(const uint64_t*)a;
    const uint64_t y = *(const uint64_t*)b;

    return x < y ? -1 : x > y ? 1 : 0;
}

static int compare_ranges(const void* a, const void* b)
{
    const range_t* const x = (const range_t*)a;
    const range_t* const y = (const range_t*)b;

    if (x->start != y->start)
        return x->start < y->start ? -1 : 1;

    return x->end < y->end ? -1 : x->end > y->end ? 1 : 0;
}

static bool has_key(const list_t<uint64_t>& list, uint64_t key)
{
    uint32_t low = 0;
    uint32_t high = list.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (list.items[middle] < key)
            low = middle + 1;
        else
            high = middle;
    }

    return low < list.count && list.items[low] == key;
}

static bool in_range(const list_t<range_t>& list, uint64_t offset)
{
    uint32_t low = 0;
    uint32_t high = list.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (list.items[middle].start <= offset)
            low = middle + 1;
        else
            high = middle;
    }

    if (!low)
        return false;

    const range_t& found = list.items[low - 1];

    return (found.start <= offset && offset < found.end) || found.start == offset;
}

static void validate(walker_t* w)
{
    pcwalk_t* const out = w->out;

    if (w->alias_slots.count)
        qsort(w->alias_slots.items, w->alias_slots.count, sizeof(uint64_t), compare_keys);

    if (w->string_starts.count)
        qsort(w->string_starts.items, w->string_starts.count, sizeof(uint64_t), compare_keys);

    for (int b = 0; b < PCWALK_BLOCKS; ++b)
        if (w->ranges[b].count)
            qsort(w->ranges[b].items, w->ranges[b].count, sizeof(range_t), compare_ranges);

    for (uint32_t i = 0; i < w->refs.count; ++i)
    {
        const ref_t& ref = w->refs.items[i];
        bool hit;

        if (ref.kind == PCWALK_OFFSET_ALIAS)
            hit = has_key(w->alias_slots, slot_key(ref.block, ref.offset));
        else if (ref.kind == PCWALK_OFFSET_STRING)
            hit = has_key(w->string_starts, slot_key(ref.block, ref.offset)) || in_range(w->ranges[ref.block], ref.offset);
        else
            hit = in_range(w->ranges[ref.block], ref.offset);

        const int tag = ref.forward ? (hit ? TAG_FORWARD_HIT : TAG_FORWARD_MISS) : (hit ? TAG_HIT : TAG_MISS);

        ++out->offsets[ref.kind][tag];

        if (!hit)
            ++out->misses;
    }
}

static uint64_t drain(walker_t* w)
{
    uint64_t left = 0;

    for (;;)
    {
        const uint8_t* data = nullptr;
        size_t available = 0;

        if (!w->reader->chunk(w->reader->context, &data, &available) || !available)
            break;

        w->reader->consume(w->reader->context, available);
        left += available;
    }

    return left;
}

static void resolve_names(walker_t* w)
{
    for (uint32_t i = 0; i < w->registrations.count; ++i)
    {
        pcwalk_registration_t& item = w->registrations.items[i];

        if (item.name != PCWALK_NONE || item.name_block < 0)
            continue;

        for (uint32_t j = w->texts.count; j--;)
        {
            const pcwalk_text_t& text = w->texts.items[j];

            if (text.block == item.name_block && text.offset == item.name_offset && (text.block != BLOCK_TEMP || text.file < item.file))
            {
                item.name = text.text;
                break;
            }
        }
    }
}

static void finish(walker_t* w, bool ok)
{
    pcwalk_t* const out = w->out;
    bool same = true;
    bool targeted[PCWALK_BLOCKS] = {};

    for (uint32_t i = 0; i < w->refs.count; ++i)
        if (w->refs.items[i].block < PCWALK_BLOCKS)
            targeted[w->refs.items[i].block] = true;

    for (int b = 0; b < PCWALK_BLOCKS; ++b)
    {
        out->cursor[b] = vm_position(w, (uint8_t)b);
        out->high[b] = b == BLOCK_TEMP ? out->temp_high : out->cursor[b];

        if ((b == BLOCK_RUNTIME_VIRTUAL || b == BLOCK_RUNTIME_PHYSICAL) && !targeted[b] && !w->ps4)
            continue;

        if (b == BLOCK_TEMP)
            same = same && (out->temp_high + LIST_HEADER <= out->block_size[b] || (!out->temp_high && !out->block_size[b]));
        else if (w->ps4 && b == BLOCK_STREAMER)
            same = same && out->cursor[b] == ~0ull;
        else
            same = same && (w->ps4 ? out->cursor[b] == out->block_size[b] : out->cursor[b] <= out->block_size[b]);
    }

    out->blocks_ok = same;

    out->ok = ok;
    out->pos = w->pos;
    out->failed_asset = w->asset_index;
    out->failed_type = w->asset_type;
    out->failed_start = w->asset_start;

    if (ok)
    {
        validate(w);
        out->left = drain(w);
    }

    out->exact = ok && !out->left;
    out->clean = out->exact && out->blocks_ok && !out->misses;
    out->final_pos = w->pos;

    if (!w->record)
        return;

    resolve_names(w);
    out->recorded = true;
    out->assets = take(&w->assets, &out->asset_count);
    out->spans = take(&w->spans, &out->span_count);
    out->registrations = take(&w->registrations, &out->registration_count);
    out->pointers = take(&w->pointers, &out->pointer_count);
    out->aliases = take(&w->aliases, &out->alias_count);
    out->data_aliases = take(&w->data_aliases, &out->data_alias_count);
    out->inlines = take(&w->inlines, &out->inline_count);
    out->scripts = take(&w->scripts, &out->script_count);
    out->texts = take(&w->texts, &out->text_count);
    out->text = take(&w->text, &out->text_size);

    uint32_t ignored;

    out->script_list = take(&w->script_list, &ignored);
    out->depend_list = take(&w->depend_list, &ignored);
}

static void release_walker(walker_t* w)
{
    arena_free(&w->arena);
    codx_free(w->needs);
    drop(&w->alias_slots);
    drop(&w->string_starts);

    for (int b = 0; b < PCWALK_BLOCKS; ++b)
        drop(&w->ranges[b]);

    drop(&w->refs);
    drop(&w->delay);
    drop(&w->assets);
    drop(&w->spans);
    drop(&w->registrations);
    drop(&w->pointers);
    drop(&w->aliases);
    drop(&w->data_aliases);
    drop(&w->inlines);
    drop(&w->scripts);
    drop(&w->texts);
    drop(&w->text);
    drop(&w->script_list);
    drop(&w->depend_list);
}

bool t7_pcwalk_header(const uint8_t* data, size_t size, pcwalk_header_t* out, char* error, size_t error_size)
{
    memset(out, 0, sizeof(*out));

    if (size < PCWALK_HEADER_SIZE || memcmp(data, ZONE_MAGIC, sizeof(ZONE_MAGIC) - 1))
    {
        snprintf(error, error_size, "not a TAff0000 fastfile");
        return false;
    }

    out->version = read_u32(data + HEADER_VERSION);
    out->server = data[HEADER_SERVER];
    out->compression = data[HEADER_COMPRESSION];
    out->platform = data[HEADER_PLATFORM];
    out->encrypted = data[HEADER_ENCRYPTED];
    out->size = read_u64(data + HEADER_ZONE_SIZE);
    out->external_size = read_u64(data + HEADER_EXTERNAL_SIZE);

    for (int b = 0; b < PCWALK_BLOCKS; ++b)
        out->block_size[b] = read_u64(data + HEADER_BLOCK_SIZES + 8 * (size_t)b);

    memcpy(out->name, data + HEADER_NAME, sizeof(out->name) - 1);
    out->name[sizeof(out->name) - 1] = 0;

    if (out->encrypted)
    {
        snprintf(error, error_size, "encrypted fastfile");
        return false;
    }

    if (out->compression > COMPRESSION_MAX)
    {
        snprintf(error, error_size, "unsupported compression %u", out->compression);
        return false;
    }

    return true;
}

static bool memory_chunk(void* context, const uint8_t** data, size_t* size)
{
    pcwalk_memory_t* const memory = (pcwalk_memory_t*)context;

    if (memory->used >= memory->size)
        return false;

    *data = memory->data + memory->used;
    *size = memory->size - memory->used;

    return true;
}

static void memory_consume(void* context, size_t size)
{
    pcwalk_memory_t* const memory = (pcwalk_memory_t*)context;
    const size_t left = memory->size - memory->used;

    memory->used += size < left ? size : left;
}

void t7_pcwalk_memory_reader(pcwalk_reader_t* reader, pcwalk_memory_t* memory, const uint8_t* data, size_t size)
{
    memory->data = data;
    memory->size = size;
    memory->used = 0;
    reader->context = memory;
    reader->chunk = memory_chunk;
    reader->consume = memory_consume;
    reader->error = nullptr;
    reader->size = size;
    reader->stable = true;
}

bool t7_pcwalk_run(const pcwalk_tables_t* tables, const pcwalk_header_t* header, pcwalk_reader_t* reader, bool record, pcwalk_t* out)
{
    memset(out, 0, sizeof(*out));
    out->failed_asset = -1;
    out->failed_type = -1;
    out->size = reader->size;
    memcpy(out->block_size, header->block_size, sizeof(out->block_size));

    walker_t* const w = (walker_t*)codx_calloc(1, sizeof(walker_t));

    if (!w)
    {
        snprintf(out->error, sizeof(out->error), "out of memory for the walker");
        return false;
    }

    w->tables = tables;
    w->header = header;
    w->reader = reader;
    w->out = out;
    w->record = record;
    w->ps4 = tables->platform == PCWALK_PLATFORM_PS4;

    if (w->ps4)
        w->saved[BLOCK_STREAMER] = ~0ull;

    w->asset_index = -1;
    w->asset_type = -1;
    w->needs = (uint8_t*)codx_calloc(tables->type_count ? tables->type_count : 1, 1);

    bool ok = w->needs != nullptr;

    if (!ok)
        snprintf(out->error, sizeof(out->error), "out of memory for the walker");

    for (uint32_t i = 0; ok && i < tables->type_count; ++i)
    {
        const pcwalk_type_t& s = tables->types[i];

        for (uint32_t f = 0; f < s.field_count; ++f)
            if (tables->fields[s.field + f].kind != PCWALK_SIDE_EFFECT)
                w->needs[i] = 1;
    }

    if (ok)
        ok = walk_zone(w);

    if (w->needs)
        finish(w, ok);

    release_walker(w);
    codx_free(w);

    return out->clean;
}

void t7_pcwalk_free(pcwalk_t* walk)
{
    codx_free(walk->assets);
    codx_free(walk->spans);
    codx_free(walk->registrations);
    codx_free(walk->pointers);
    codx_free(walk->aliases);
    codx_free(walk->data_aliases);
    codx_free(walk->inlines);
    codx_free(walk->scripts);
    codx_free(walk->texts);
    codx_free(walk->text);
    codx_free(walk->script_list);
    codx_free(walk->depend_list);
    memset(walk, 0, sizeof(*walk));
}

const char* t7_pcwalk_text(const pcwalk_t* walk, uint32_t text)
{
    if (!walk->text || text == PCWALK_NONE || text >= walk->text_size)
        return nullptr;

    return walk->text + text;
}

static void emit(pcwalk_line_t line, void* context, const char* format, ...) __attribute__((format(printf, 3, 4)));

static void emit(pcwalk_line_t line, void* context, const char* format, ...)
{
    char text[LINE_SIZE];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    line(context, text);
}

static const char* table_root_name(const pcwalk_tables_t* tables, int32_t type)
{
    if (type < 0 || type >= PCWALK_ASSET_TYPES || !tables->roots[type].name)
        return "None";

    return tables->roots[type].name;
}

void t7_pcwalk_failure(const pcwalk_t* walk, const pcwalk_tables_t* tables, pcwalk_line_t line, void* context)
{
    if (walk->ok)
        return;

    emit(line, context, "WALK FAILED: %s", walk->error);

    if (walk->failed_asset >= 0)
        emit(line, context, "  asset %d of %u, type %d (%s), asset began at stream offset 0x%llx", walk->failed_asset, walk->listed_assets, walk->failed_type,
            table_root_name(tables, walk->failed_type), (unsigned long long)walk->failed_start);

    emit(line, context, "  path: %s", walk->path);
    emit(line, context, "  stream offset 0x%llx of 0x%llx", (unsigned long long)walk->pos, (unsigned long long)walk->size);
}

