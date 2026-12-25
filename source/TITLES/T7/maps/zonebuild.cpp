#include "TITLES/T7/maps/zonebuild.hpp"
#include "SHARED/core/bytes.hpp"
#include "SHARED/memory/arena.hpp"

#include <stdarg.h>
#include <stdio.h>

static constexpr int FORWARD_MISS_TAG = 1;
static constexpr uint64_t LIST_HEADER = 48;
static constexpr uint64_t ASSET_ENTRY = 16;
static constexpr uint64_t LAYOUT_BLOCK_SIZE = 0x0FFFFFFFFFFFFFFFull;
static constexpr uint32_t TECHSET_PLATFORM_DELTA = 0x01473F41u;
static constexpr int TYPE_TECHSET = 8;
static constexpr int TYPE_MATERIAL = 6;
static constexpr int TYPE_COMPUTE_SHADER_SET = 7;

static constexpr size_t HEADER_SERVER = 12;
static constexpr size_t HEADER_COMPRESSION = 13;
static constexpr size_t HEADER_PLATFORM = 14;
static constexpr size_t HEADER_ENCRYPTED = 15;
static constexpr size_t HEADER_CHECKSUM = 0x1C;
static constexpr size_t HEADER_ZONE_SIZE = 0x90;
static constexpr size_t HEADER_BLOCK_SIZES = 0xA8;
static constexpr size_t HEADER_SIGNATURE = 0x138;
static constexpr size_t SIGNATURE_SIZE = 256;

uint64_t zb_read64(const uint8_t* p)
{
    uint64_t v;

    memcpy(&v, p, sizeof(v));

    return v;
}

uint32_t zb_read32(const uint8_t* p)
{
    uint32_t v;

    memcpy(&v, p, sizeof(v));

    return v;
}

uint16_t zb_read16(const uint8_t* p)
{
    uint16_t v;

    memcpy(&v, p, sizeof(v));

    return v;
}

void zb_write64(uint8_t* p, uint64_t v)
{
    memcpy(p, &v, sizeof(v));
}

void zb_write32(uint8_t* p, uint32_t v)
{
    memcpy(p, &v, sizeof(v));
}

void zb_write16(uint8_t* p, uint16_t v)
{
    memcpy(p, &v, sizeof(v));
}

static uint64_t packed_address(int block, uint64_t offset)
{
    return (((uint64_t)(uint32_t)block << 60) | offset) + 1;
}

static bool packed_kind(uint8_t kind)
{
    return kind == PCWALK_POINTER_PACKED || kind == PCWALK_POINTER_PACKED_ALIAS;
}

bool zb_init(zb_builder_t* b, const uint8_t* zone, uint64_t size, const pcwalk_t* walk, const pcwalk_index_t* index)
{
    memset(b, 0, sizeof(*b));
    b->zone = zone;
    b->zone_size = size;
    b->walk = walk;
    b->index = index;
    b->asset_count = walk->asset_count;
    b->asset_map = (int32_t*)codx_malloc(((size_t)walk->asset_count + 1) * sizeof(int32_t));

    if (!b->asset_map)
        return false;

    for (uint32_t i = 0; i < walk->asset_count; ++i)
        b->asset_map[i] = -1;

    return true;
}

void zb_asset_init(zb_asset_t* asset, int32_t type, const char* name, int32_t source)
{
    memset(asset, 0, sizeof(*asset));
    asset->type = type;
    asset->name = name;
    asset->source = source;
    asset->header_marker = ZB_MARKER_INLINE;
}

void zb_asset_clear(zb_asset_t* asset)
{
    asset->main.count = 0;
    asset->deferred.count = 0;
}

void zb_asset_free(zb_asset_t* asset)
{
    zb_vec_free(&asset->main);
    zb_vec_free(&asset->deferred);
}

void zb_free(zb_builder_t* b)
{
    for (uint32_t i = 0; i < b->assets.count; ++i)
        zb_asset_free(&b->assets.items[i]);

    for (uint32_t i = 0; i < b->pieces.count; ++i)
        codx_free(b->pieces.items[i].data);

    for (uint32_t i = 0; i < b->generators.count; ++i)
        codx_free(b->generators.items[i]);

    zb_vec_free(&b->generators);

    if (b->generated)
    {
        codx_free(b->generated->data);
        codx_free(b->generated);
        b->generated = nullptr;
    }

    for (uint32_t i = 0; i < b->pool_keys.count; ++i)
        codx_free(b->pool_keys.items[i]);

    for (uint32_t i = 0; i < b->owned.count; ++i)
        codx_free(b->owned.items[i]);

    zb_vec_free(&b->assets);
    zb_vec_free(&b->pieces);
    zb_vec_free(&b->piece_fixups);
    zb_vec_free(&b->piece_spans);
    zb_vec_free(&b->piece_pools);
    zb_vec_free(&b->strings);
    zb_vec_free(&b->null_fields);
    zb_vec_free(&b->pool_keys);
    zb_hash_free(&b->pool_hash);
    zb_vec_free(&b->owned);
    zb_vec_free(&b->fixups);
    zb_vec_free(&b->spans);
    codx_free(b->script_map);
    codx_free(b->asset_map);
    codx_free(b->head);
    zb_vec_free(&b->segments);
    codx_free(b->values);
    codx_free(b->order);
    codx_free(b->pool_offsets);
    memset(b, 0, sizeof(*b));
}

void zb_problem(zb_builder_t* b, const char* format, ...)
{
    ++b->problems;

    if (!b->line || b->problems > ZB_PROBLEMS_MAX)
        return;

    char text[ZB_LINE_SIZE];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);
    b->line(b->line_context, text);
}

int32_t zb_add_script_string(zb_builder_t* b, const char* text)
{
    if (text)
        for (uint32_t i = 0; i < b->strings.count; ++i)
            if (b->strings.items[i] && !strcmp(b->strings.items[i], text))
                return (int32_t)i;

    if (!zb_push(&b->strings, text))
        return -1;

    return (int32_t)b->strings.count - 1;
}

bool zb_map_script_strings(zb_builder_t* b)
{
    const uint32_t count = b->walk->listed_strings;

    codx_free(b->script_map);
    b->script_map = (int32_t*)codx_malloc(((size_t)count + 1) * sizeof(int32_t));
    b->script_count = count;

    if (!b->script_map)
        return false;

    const uint64_t cells = LIST_HEADER;
    uint64_t text = cells + 8ull * count;

    for (uint32_t s = 0; s < count; ++s)
    {
        const char* value = nullptr;

        if (zb_read64(b->zone + cells + 8ull * s) == ~0ull)
        {
            value = (const char*)b->zone + text;
            text += strlen(value) + 1;
        }

        b->script_map[s] = zb_add_script_string(b, value);

        if (b->script_map[s] < 0)
            return false;
    }

    return true;
}

static constexpr uint32_t HASH_EMPTY = 0xFFFFFFFFu;
static constexpr uint32_t HASH_MIN = 64;
static constexpr uint32_t HASH_MAX = 0x80000000u;
static constexpr uint64_t HASH_MIX = 0x9E3779B97F4A7C15ull;
static constexpr int HASH_SHIFT = 32;
static constexpr uint64_t TEXT_HASH_BASIS = 0xCBF29CE484222325ull;
static constexpr uint64_t TEXT_HASH_PRIME = 0x100000001B3ull;
static constexpr uint8_t TEXT_FOLD = 0x20;

static uint32_t hash_slot(uint64_t hash, uint32_t mask)
{
    return (uint32_t)((hash * HASH_MIX) >> HASH_SHIFT) & mask;
}

static void hash_place(zb_hash_slot_t* slots, uint32_t mask, uint64_t hash, uint32_t value)
{
    uint32_t slot = hash_slot(hash, mask);

    while (slots[slot].value != HASH_EMPTY)
        slot = (slot + 1) & mask;

    slots[slot].hash = hash;
    slots[slot].value = value;
}

bool zb_hash_insert(zb_hash_t* h, uint64_t hash, uint32_t value)
{
    const uint32_t capacity = h->slots ? h->mask + 1 : 0;

    if ((uint64_t)(h->used + 1) * 2 > capacity)
    {
        if (capacity >= HASH_MAX)
            return false;

        const uint32_t grown = capacity ? capacity * 2 : HASH_MIN;
        zb_hash_slot_t* const slots = (zb_hash_slot_t*)codx_malloc(sizeof(zb_hash_slot_t) * (size_t)grown);

        if (!slots)
            return false;

        for (uint32_t i = 0; i < grown; ++i)
            slots[i].value = HASH_EMPTY;

        for (uint32_t i = 0; i < capacity; ++i)
            if (h->slots[i].value != HASH_EMPTY)
                hash_place(slots, grown - 1, h->slots[i].hash, h->slots[i].value);

        codx_free(h->slots);
        h->slots = slots;
        h->mask = grown - 1;
    }

    hash_place(h->slots, h->mask, hash, value);
    ++h->used;

    return true;
}

bool zb_hash_next(const zb_hash_t* h, uint64_t hash, uint32_t* cursor, uint32_t* value)
{
    if (!h->slots)
        return false;

    for (uint32_t slot = *cursor == ZB_HASH_START ? hash_slot(hash, h->mask) : ((*cursor + 1) & h->mask);; slot = (slot + 1) & h->mask)
    {
        if (h->slots[slot].value == HASH_EMPTY)
            return false;

        if (h->slots[slot].hash == hash)
        {
            *cursor = slot;
            *value = h->slots[slot].value;
            return true;
        }
    }
}

void zb_hash_free(zb_hash_t* h)
{
    codx_free(h->slots);
    h->slots = nullptr;
    h->mask = 0;
    h->used = 0;
}

uint64_t zb_hash_text(const char* text)
{
    uint64_t hash = TEXT_HASH_BASIS;

    for (; *text; ++text)
    {
        hash ^= (uint8_t)*text;
        hash *= TEXT_HASH_PRIME;
    }

    return hash;
}

uint64_t zb_hash_text_folded(const char* text)
{
    uint64_t hash = TEXT_HASH_BASIS;

    for (; *text; ++text)
    {
        hash ^= (uint8_t)*text | TEXT_FOLD;
        hash *= TEXT_HASH_PRIME;
    }

    return hash;
}

uint32_t zb_pool_key(zb_builder_t* b, const char* key)
{
    const uint64_t hash = zb_hash_text(key);
    uint32_t cursor = ZB_HASH_START;
    uint32_t at = 0;

    while (zb_hash_next(&b->pool_hash, hash, &cursor, &at))
        if (at < b->pool_keys.count && !strcmp(b->pool_keys.items[at], key))
            return at;

    const size_t length = strlen(key);
    char* const copy = (char*)codx_malloc(length + 1);

    if (!copy)
        return ZB_NONE;

    memcpy(copy, key, length + 1);

    if (!zb_push(&b->pool_keys, copy))
    {
        codx_free(copy);
        return ZB_NONE;
    }

    if (!zb_hash_insert(&b->pool_hash, hash, b->pool_keys.count - 1))
        return ZB_NONE;

    return b->pool_keys.count - 1;
}

bool zb_null_field(zb_builder_t* b, uint64_t field)
{
    b->null_sorted = false;

    return zb_push(&b->null_fields, field);
}

static bool is_null_field(zb_builder_t* b, uint64_t field)
{
    if (!b->null_fields.count)
        return false;

    if (!b->null_sorted)
    {
        qsort(b->null_fields.items, b->null_fields.count, sizeof(uint64_t), compare_u64);
        b->null_sorted = true;
    }

    uint32_t low = 0;
    uint32_t high = b->null_fields.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (b->null_fields.items[middle] < field)
            low = middle + 1;
        else
            high = middle;
    }

    return low < b->null_fields.count && b->null_fields.items[low] == field;
}

static constexpr uint32_t PC_NAMES_MAX = 1024;
static constexpr uint32_t COMPILED_SETS_MAX = 4096;
static constexpr size_t PC_NAME_SIZE = 128;

static char g_pc_names[PC_NAMES_MAX][PC_NAME_SIZE];
static uint32_t g_pc_name_count = 0;
static uint64_t g_compiled_sets[COMPILED_SETS_MAX];
static constexpr uint64_t TECHNIQUE_KEY_STEP = 0x9E3779B97F4A7C15ull;
static uint32_t g_compiled_set_count = 0;
static bool g_pc_names_provider = false;
static constexpr char PC_SKIP[] = "vd/,vdd/,mcs/,mc/,wc/,fontcache_blend#,sw4_2d_font_cached_distfield#,ec/,ei/,el/,teleportation#,out_of_bounds#,sw4_2d_,2d_,lit_weapon_impact";

static bool pc_name_skipped(const char* name)
{
    const char* at = PC_SKIP;

    while (*at)
    {
        while (*at == ',' || *at == ' ')
            ++at;

        size_t length = 0;

        while (at[length] && at[length] != ',' && at[length] != ' ')
            ++length;

        if (length)
        {
            char word[PC_NAME_SIZE];

            snprintf(word, sizeof(word), "%.*s", (int)(length < PC_NAME_SIZE - 1 ? length : PC_NAME_SIZE - 1), at);

            if (strstr(name, word))
                return true;
        }

        at += length;
    }

    return false;
}

static bool pc_name_known(const char* name)
{
    for (uint32_t i = 0; i < g_pc_name_count; ++i)
        if (!strcmp(g_pc_names[i], name))
            return true;

    return false;
}

void zb_pc_names_provider(bool on)
{
    g_pc_names_provider = on;
}

void zb_pc_names_reset()
{
    g_pc_name_count = 0;
    g_compiled_set_count = 0;
}

static constexpr uint32_t DUP_NAMES_MAX = 8192;
static constexpr char DUP_SUFFIX[] = "|dup";
static constexpr size_t DUP_SUFFIX_LENGTH = sizeof(DUP_SUFFIX) - 1;
static constexpr uint64_t FNV_OFFSET = 0xcbf29ce484222325ull;
static constexpr uint64_t FNV_PRIME = 0x100000001b3ull;

static uint64_t g_dup_names[DUP_NAMES_MAX];
static uint32_t g_dup_name_count = 0;

static uint64_t name_hash(const char* name)
{
    uint64_t hash = FNV_OFFSET;

    for (const unsigned char* c = (const unsigned char*)name; *c; ++c)
        hash = (hash ^ *c) * FNV_PRIME;

    return hash;
}

static bool dup_named(const char* name)
{
    const size_t length = strlen(name);

    return length > DUP_SUFFIX_LENGTH && !strcmp(name + length - DUP_SUFFIX_LENGTH, DUP_SUFFIX);
}

static bool dup_defined(const char* bare)
{
    const uint64_t hash = name_hash(bare);

    for (uint32_t i = 0; i < g_dup_name_count; ++i)
        if (g_dup_names[i] == hash)
            return true;

    return false;
}

bool zb_compiled_set(const char* name)
{
    while (name && *name == ',')
        ++name;

    if (!name || !name[0])
        return false;

    const uint64_t hash = name_hash(name);

    for (uint32_t i = 0; i < g_compiled_set_count; ++i)
        if (g_compiled_sets[i] == hash)
            return true;

    return false;
}

void zb_compiled_set_add(const char* name)
{
    while (name && *name == ',')
        ++name;

    if (!name || !name[0] || zb_compiled_set(name) || g_compiled_set_count >= COMPILED_SETS_MAX)
        return;

    g_compiled_sets[g_compiled_set_count++] = name_hash(name);
}

static uint64_t technique_key(const char* name, int technique)
{
    while (name && *name == ',')
        ++name;

    return name && name[0] ? name_hash(name) ^ (TECHNIQUE_KEY_STEP * (uint64_t)(technique + 1)) : 0;
}

bool zb_compiled_technique(const char* name, int technique)
{
    const uint64_t key = technique_key(name, technique);

    if (!key)
        return false;

    for (uint32_t i = 0; i < g_compiled_set_count; ++i)
        if (g_compiled_sets[i] == key)
            return true;

    return false;
}

void zb_compiled_technique_add(const char* name, int technique)
{
    const uint64_t key = technique_key(name, technique);

    if (!key || zb_compiled_technique(name, technique) || g_compiled_set_count >= COMPILED_SETS_MAX)
        return;

    g_compiled_sets[g_compiled_set_count++] = key;
}

void zb_pc_state_reset()
{
    g_pc_name_count = 0;
    g_compiled_set_count = 0;
    g_dup_name_count = 0;
}

size_t zb_pc_state_size()
{
    return sizeof(uint32_t) * 3 + PC_NAME_SIZE * (size_t)g_pc_name_count + sizeof(uint64_t) * ((size_t)g_compiled_set_count + g_dup_name_count);
}

void zb_pc_state_save(uint8_t* out)
{
    const uint32_t counts[3] = { g_pc_name_count, g_compiled_set_count, g_dup_name_count };

    memcpy(out, counts, sizeof(counts));
    out += sizeof(counts);

    for (uint32_t i = 0; i < g_pc_name_count; ++i)
    {
        memset(out, 0, PC_NAME_SIZE);
        memcpy(out, g_pc_names[i], strnlen(g_pc_names[i], PC_NAME_SIZE - 1));
        out += PC_NAME_SIZE;
    }

    memcpy(out, g_compiled_sets, sizeof(uint64_t) * g_compiled_set_count);
    out += sizeof(uint64_t) * g_compiled_set_count;
    memcpy(out, g_dup_names, sizeof(uint64_t) * g_dup_name_count);
}

bool zb_pc_state_load(const uint8_t* in, size_t size)
{
    uint32_t counts[3];

    if (size < sizeof(counts))
        return false;

    memcpy(counts, in, sizeof(counts));

    if (counts[0] > PC_NAMES_MAX || counts[1] > COMPILED_SETS_MAX || counts[2] > DUP_NAMES_MAX ||
        size != sizeof(counts) + PC_NAME_SIZE * (size_t)counts[0] + sizeof(uint64_t) * ((size_t)counts[1] + counts[2]))
        return false;

    in += sizeof(counts);

    for (uint32_t i = 0; i < counts[0]; ++i)
    {
        memcpy(g_pc_names[i], in, PC_NAME_SIZE);
        g_pc_names[i][PC_NAME_SIZE - 1] = 0;
        in += PC_NAME_SIZE;
    }

    memcpy(g_compiled_sets, in, sizeof(uint64_t) * counts[1]);
    in += sizeof(uint64_t) * counts[1];
    memcpy(g_dup_names, in, sizeof(uint64_t) * counts[2]);
    g_pc_name_count = counts[0];
    g_compiled_set_count = counts[1];
    g_dup_name_count = counts[2];

    return true;
}

void zb_dup_define(const char* name)
{
    if (!name || name[0] == ',' || !dup_named(name) || dup_defined(name) || g_dup_name_count >= DUP_NAMES_MAX)
        return;

    g_dup_names[g_dup_name_count++] = name_hash(name);
}

static constexpr uint32_t GAME_SETS_SLOTS = 32768;
static constexpr uint32_t CONSOLE_SETS_MAX = 4096;
static constexpr size_t TECHSET_HASH_DIGITS = 8;

static constexpr int GAME_SET_TABLES = 4;
static constexpr char GAME_SET_MODES[GAME_SET_TABLES - 1][3] = { "zm", "mp", "cp" };

static uint64_t g_game_sets[GAME_SET_TABLES][GAME_SETS_SLOTS];
static int g_game_mode = -1;
static uint64_t g_console_sets[CONSOLE_SETS_MAX];
static uint32_t g_console_set_count = 0;

static bool hash_slot_find(const uint64_t* table, uint32_t slots, uint64_t hash, bool insert)
{
    const uint64_t key = hash ? hash : 1;

    for (uint32_t i = 0; i < slots; ++i)
    {
        uint64_t* const slot = (uint64_t*)&table[(uint32_t)((key + i) % slots)];

        if (*slot == key)
            return true;

        if (!*slot)
        {
            if (insert)
                *slot = key;

            return false;
        }
    }

    return false;
}

uint64_t zb_name_hash(const char* name)
{
    return name_hash(name ? name : "");
}

static int zone_mode(const char* zone)
{
    if (!zone)
        return -1;

    const size_t length = strlen(zone);

    if (length > 6 && zone[2] == '_' && zone[5] == '_')
        zone += 3;

    for (int m = 0; m < GAME_SET_TABLES - 1; ++m)
        if (!strncasecmp(zone, GAME_SET_MODES[m], 2) && zone[2] == '_')
            return m;

    return -1;
}

static int zone_table(const char* zone)
{
    if (!zone || !zone[0])
        return -1;

    if (!strncasecmp(zone, "core_", 5))
        return strncasecmp(zone, "core_frontend", 13) ? 0 : -1;

    const int mode = zone_mode(zone);

    if (mode < 0 || (strcasecmp(zone + 2, "_common") && strcasecmp(zone + 2, "_patch")))
        return -1;

    return mode + 1;
}

void zb_game_techset_seen(const char* name, const char* zone)
{
    const int table = zone_table(zone);

    if (table >= 0 && name && name[0] && name[0] != ',')
        hash_slot_find(g_game_sets[table], GAME_SETS_SLOTS, name_hash(name), true);
}

void zb_game_mode_for(const char* zone)
{
    g_game_mode = zone_mode(zone);
}

bool zb_game_techset_known(const char* name)
{
    if (!name || !name[0])
        return false;

    const uint64_t hash = name_hash(name);

    return hash_slot_find(g_game_sets[0], GAME_SETS_SLOTS, hash, false) ||
           (g_game_mode >= 0 && hash_slot_find(g_game_sets[g_game_mode + 1], GAME_SETS_SLOTS, hash, false));
}

bool zb_techset_console_name(const char* pc_name, char* out, size_t size)
{
    const char* const bare = pc_name && pc_name[0] == ',' ? pc_name + 1 : pc_name;
    const char* const hash = bare ? strrchr(bare, '#') : nullptr;

    if (!hash || hash == bare || strlen(hash + 1) != TECHSET_HASH_DIGITS)
        return false;

    uint32_t value = 0;

    for (const char* c = hash + 1; *c; ++c)
    {
        uint32_t digit;

        if (*c >= '0' && *c <= '9')
            digit = (uint32_t)(*c - '0');
        else if (*c >= 'a' && *c <= 'f')
            digit = (uint32_t)(*c - 'a' + 10);
        else if (*c >= 'A' && *c <= 'F')
            digit = (uint32_t)(*c - 'A' + 10);
        else
            return false;

        value = value << 4 | digit;
    }

    const int stem = (int)(hash - bare);

    return snprintf(out, size, "%.*s#%08x", stem, bare, value - TECHSET_PLATFORM_DELTA) < (int)size;
}

bool zb_pc_name_skipped(const char* name)
{
    return name && pc_name_skipped(name[0] == ',' ? name + 1 : name);
}

void zb_techset_to_console(const char* pc_name)
{
    const char* const bare = pc_name && pc_name[0] == ',' ? pc_name + 1 : pc_name;

    if (!bare || !bare[0] || zb_techset_is_console(bare) || g_console_set_count >= CONSOLE_SETS_MAX)
        return;

    g_console_sets[g_console_set_count++] = name_hash(bare);
}

uint32_t zb_console_set_count()
{
    return g_console_set_count;
}

uint64_t zb_console_set_at(uint32_t index)
{
    return index < g_console_set_count ? g_console_sets[index] : 0;
}

void zb_console_set_add(uint64_t hash)
{
    if (!hash || g_console_set_count >= CONSOLE_SETS_MAX)
        return;

    for (uint32_t i = 0; i < g_console_set_count; ++i)
        if (g_console_sets[i] == hash)
            return;

    g_console_sets[g_console_set_count++] = hash;
}

bool zb_techset_is_console(const char* pc_name)
{
    const char* const bare = pc_name && pc_name[0] == ',' ? pc_name + 1 : pc_name;

    if (!bare || !bare[0])
        return false;

    const uint64_t hash = name_hash(bare);

    for (uint32_t i = 0; i < g_console_set_count; ++i)
        if (g_console_sets[i] == hash)
            return true;

    return false;
}

static bool console_has_set(const char* bare)
{
    char console[PC_NAME_SIZE];

    return zb_techset_console_name(bare, console, sizeof(console)) && (zb_game_techset_known(console) || zb_compiled_set(console));
}

static void console_hash(char* out, size_t size)
{
    const char* const hash = strrchr(out, '#');

    if (!hash || hash == out || strlen(hash) != 9)
        return;

    uint32_t value = 0;

    for (const char* c = hash + 1; *c; ++c)
    {
        uint32_t digit;

        if (*c >= '0' && *c <= '9')
            digit = (uint32_t)(*c - '0');
        else if (*c >= 'a' && *c <= 'f')
            digit = (uint32_t)(*c - 'a' + 10);
        else if (*c >= 'A' && *c <= 'F')
            digit = (uint32_t)(*c - 'A' + 10);
        else
            return;

        value = value << 4 | digit;
    }

    const size_t stem = (size_t)(hash - out);

    if (stem + 10 > size)
        return;

    snprintf(out + stem, size - stem, "#%08x", value - TECHSET_PLATFORM_DELTA);
}

void zb_ps4_name(int32_t type, const char* name, char* out, size_t size)
{
    snprintf(out, size, "%s", name ? name : "");

    if (type == TYPE_TECHSET && out[0] == ',' && zb_techset_is_console(out))
    {
        char console[PC_NAME_SIZE];

        if (zb_techset_console_name(out, console, sizeof(console)) && zb_game_techset_known(console))
            snprintf(out, size, ",%s", console);

        return;
    }

    if (type == TYPE_MATERIAL)
    {
        if (out[0] == ',' && dup_named(out) && !dup_defined(out + 1))
            out[strlen(out) - DUP_SUFFIX_LENGTH] = 0;

        return;
    }

    if (type != TYPE_TECHSET && type != TYPE_COMPUTE_SHADER_SET)
        return;

    const char* const bare = out[0] == ',' ? out + 1 : out;

    if (g_pc_names_provider)
    {
        if (bare[0] && strlen(bare) < PC_NAME_SIZE && g_pc_name_count < PC_NAMES_MAX && !pc_name_known(bare) && !pc_name_skipped(bare))
            snprintf(g_pc_names[g_pc_name_count++], PC_NAME_SIZE, "%s", bare);

        return;
    }

    if (pc_name_known(bare) && (out[0] != ',' || zb_compiled_set(bare) || !console_has_set(bare)))
        return;

    if (out[0] != ',')
    {
        if (bare[0] && strlen(bare) < PC_NAME_SIZE && g_pc_name_count < PC_NAMES_MAX)
            snprintf(g_pc_names[g_pc_name_count++], PC_NAME_SIZE, "%s", bare);

        return;
    }

    console_hash(out, size);
}

zb_target_t zb_source_target(int8_t block, uint64_t offset, uint64_t field)
{
    zb_target_t t;

    memset(&t, 0, sizeof(t));
    t.kind = ZB_TARGET_SOURCE;
    t.block = block;
    t.offset = offset;
    t.field = field;

    return t;
}

zb_target_t zb_pool_target(uint32_t key)
{
    zb_target_t t;

    memset(&t, 0, sizeof(t));
    t.kind = ZB_TARGET_POOL;
    t.index = key;

    return t;
}

uint32_t zb_copy_piece(zb_builder_t* b, uint64_t file, uint64_t size)
{
    zb_piece_t piece;

    memset(&piece, 0, sizeof(piece));
    piece.kind = ZB_PIECE_COPY;
    piece.file = file;
    piece.size = size;

    if (file > b->zone_size || size > b->zone_size - file || !zb_push(&b->pieces, piece))
        return ZB_NONE;

    return b->pieces.count - 1;
}

uint32_t zb_pending_piece(zb_builder_t* b)
{
    zb_piece_t piece;

    memset(&piece, 0, sizeof(piece));
    piece.kind = ZB_PIECE_PENDING;

    if (!zb_push(&b->pieces, piece))
        return ZB_NONE;

    return b->pieces.count - 1;
}

bool zb_fill_piece(zb_builder_t* b, uint32_t index, uint8_t* data, uint64_t size, const zb_fixup_t* fixups, uint32_t fixup_count, const zb_span_t* spans,
    uint32_t span_count, const zb_pool_t* pools, uint32_t pool_count)
{
    if (index >= b->pieces.count)
        return false;

    zb_piece_t& piece = b->pieces.items[index];

    piece.kind = ZB_PIECE_DATA;
    piece.data = data;
    piece.size = size;
    piece.fixup = b->piece_fixups.count;
    piece.fixup_count = fixup_count;
    piece.span = b->piece_spans.count;
    piece.span_count = span_count;
    piece.pool = b->piece_pools.count;
    piece.pool_count = pool_count;

    if (!zb_reserve(&b->piece_fixups, b->piece_fixups.count + fixup_count) || !zb_reserve(&b->piece_spans, b->piece_spans.count + span_count) ||
        !zb_reserve(&b->piece_pools, b->piece_pools.count + pool_count))
        return false;

    if (fixup_count)
        memcpy(b->piece_fixups.items + b->piece_fixups.count, fixups, (size_t)fixup_count * sizeof(zb_fixup_t));

    if (span_count)
        memcpy(b->piece_spans.items + b->piece_spans.count, spans, (size_t)span_count * sizeof(zb_span_t));

    if (pool_count)
        memcpy(b->piece_pools.items + b->piece_pools.count, pools, (size_t)pool_count * sizeof(zb_pool_t));

    b->piece_fixups.count += fixup_count;
    b->piece_spans.count += span_count;
    b->piece_pools.count += pool_count;

    return true;
}

uint32_t zb_data_piece(zb_builder_t* b, uint8_t* data, uint64_t size, const zb_fixup_t* fixups, uint32_t fixup_count, const zb_span_t* spans, uint32_t span_count,
    const zb_pool_t* pools, uint32_t pool_count)
{
    const uint32_t index = zb_pending_piece(b);

    if (index == ZB_NONE)
    {
        codx_free(data);
        return ZB_NONE;
    }

    if (!zb_fill_piece(b, index, data, size, fixups, fixup_count, spans, span_count, pools, pool_count))
        return ZB_NONE;

    return index;
}

const pcwalk_span_t* zb_reads(const zb_builder_t* b, uint32_t pc_asset, uint32_t* count)
{
    const pcwalk_asset_t& asset = b->walk->assets[pc_asset];

    *count = asset.span_count;

    return b->walk->spans + asset.span;
}

const pcwalk_span_t* zb_deferred(const zb_builder_t* b, uint32_t pc_asset, uint32_t* count)
{
    const pcwalk_asset_t& asset = b->walk->assets[pc_asset];

    if (asset.deferred == PCWALK_NONE)
    {
        *count = 0;
        return b->walk->spans;
    }

    *count = asset.deferred_count;

    return b->walk->spans + asset.deferred;
}

const char* zb_pc_name(const zb_builder_t* b, uint32_t pc_asset)
{
    const pcwalk_asset_t& asset = b->walk->assets[pc_asset];

    if (!asset.registration_count)
        return nullptr;

    return t7_pcwalk_name(b->walk, &b->walk->registrations[asset.registration + asset.registration_count - 1]);
}

bool zb_asset_main(zb_builder_t* b, zb_asset_t* asset, uint32_t piece)
{
    return piece != ZB_NONE && zb_push(&asset->main, piece);
}

bool zb_asset_deferred(zb_builder_t* b, zb_asset_t* asset, uint32_t piece)
{
    return piece != ZB_NONE && zb_push(&asset->deferred, piece);
}

void zb_set_header(zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset)
{
    const uint64_t cell = b->walk->asset_table + ASSET_ENTRY * pc_asset + 8;
    const pcwalk_pointer_t* const pointer = t7_pcwalk_pointer(b->index, cell);

    if (pointer && packed_kind(pointer->kind))
    {
        asset->header = zb_source_target(pointer->block, pointer->target, cell);
        return;
    }

    memset(&asset->header, 0, sizeof(asset->header));
    asset->header_marker = zb_read64(b->zone + cell);
}

bool zb_copy_whole(zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset)
{
    const pcwalk_asset_t& source = b->walk->assets[pc_asset];

    if (source.end > source.start && !zb_asset_main(b, asset, zb_copy_piece(b, source.start, source.end - source.start)))
        return false;

    uint32_t count;
    const pcwalk_span_t* const deferred = zb_deferred(b, pc_asset, &count);

    for (uint32_t i = 0; i < count; ++i)
        if (!zb_asset_deferred(b, asset, zb_copy_piece(b, deferred[i].file, deferred[i].size)))
            return false;

    return true;
}

bool zb_add_asset(zb_builder_t* b, zb_asset_t* asset, uint32_t pc_asset)
{
    if (!zb_push(&b->assets, *asset))
        return false;

    if (pc_asset < b->asset_count)
        b->asset_map[pc_asset] = (int32_t)b->assets.count - 1;

    memset(asset, 0, sizeof(*asset));

    return true;
}

static bool map_span(zb_builder_t* b, uint64_t source, uint64_t size, uint64_t output)
{
    return !size || zb_push(&b->spans, zb_span_t { source, size, output });
}

static bool add_fixup(zb_builder_t* b, uint64_t at, const zb_target_t& target)
{
    return zb_push(&b->fixups, zb_fixup_t { at, target });
}

static bool add_segment(zb_builder_t* b, uint64_t at, uint64_t size, const uint8_t* data, const zb_generator_t* generator = nullptr)
{
    return !size || zb_push(&b->segments, zb_segment_t { at, size, data, generator });
}

static bool emit_piece(zb_builder_t* b, const zb_piece_t& piece, uint64_t* at)
{
    const uint64_t start = *at;

    if (piece.kind == ZB_PIECE_COPY)
    {
        if (!add_segment(b, start, piece.size, b->zone + piece.file) || !map_span(b, piece.file, piece.size, start))
            return false;

        uint32_t first;
        const uint32_t count = t7_pcwalk_pointers_in(b->index, piece.file, piece.size, &first);

        for (uint32_t i = 0; i < count; ++i)
        {
            const pcwalk_pointer_t& p = b->index->pointers[first + i];

            if (packed_kind(p.kind) && !add_fixup(b, start + (p.field - piece.file), zb_source_target(p.block, p.target, p.field)))
                return false;
        }
    }
    else if (piece.kind == ZB_PIECE_DATA)
    {
        if (!add_segment(b, start, piece.size, piece.data, piece.generator))
            return false;

        for (uint32_t i = 0; i < piece.span_count; ++i)
        {
            const zb_span_t& s = b->piece_spans.items[piece.span + i];

            if (!map_span(b, s.source, s.size, start + s.output))
                return false;
        }

        for (uint32_t i = 0; i < piece.pool_count; ++i)
        {
            const zb_pool_t& p = b->piece_pools.items[piece.pool + i];

            if (p.key < b->pool_keys.count && b->pool_offsets[p.key] == ZB_NO_FILE)
                b->pool_offsets[p.key] = start + p.offset;
        }

        for (uint32_t i = 0; i < piece.fixup_count; ++i)
        {
            const zb_fixup_t& f = b->piece_fixups.items[piece.fixup + i];

            if (!add_fixup(b, start + f.offset, f.target))
                return false;
        }
    }
    else
    {
        zb_problem(b, "a rebuilt read was never committed");
        return false;
    }

    *at = start + piece.size;

    return true;
}

static bool layout_size(zb_builder_t* b, uint64_t* total)
{
    uint64_t size = LIST_HEADER + 8ull * b->strings.count;

    for (uint32_t i = 0; i < b->strings.count; ++i)
        if (b->strings.items[i])
            size += strlen(b->strings.items[i]) + 1;

    size += ASSET_ENTRY * b->assets.count;

    for (uint32_t a = 0; a < b->assets.count; ++a)
    {
        const zb_asset_t& asset = b->assets.items[a];

        for (uint32_t i = 0; i < asset.main.count; ++i)
            size += b->pieces.items[asset.main.items[i]].size;

        for (uint32_t i = 0; i < asset.deferred.count; ++i)
            size += b->pieces.items[asset.deferred.items[i]].size;
    }

    *total = size;

    return true;
}

static void sort_order(const zb_fixup_t* fixups, uint32_t* order, uint32_t count, uint32_t* scratch)
{
    for (uint32_t width = 1; width < count; width *= 2)
    {
        for (uint32_t left = 0; left < count; left += 2 * width)
        {
            const uint32_t middle = left + width < count ? left + width : count;
            const uint32_t right = left + 2 * width < count ? left + 2 * width : count;
            uint32_t i = left;
            uint32_t j = middle;
            uint32_t k = left;

            while (i < middle && j < right)
                scratch[k++] = fixups[order[j]].offset < fixups[order[i]].offset ? order[j++] : order[i++];

            while (i < middle)
                scratch[k++] = order[i++];

            while (j < right)
                scratch[k++] = order[j++];
        }

        memcpy(order, scratch, (size_t)count * sizeof(uint32_t));
    }
}

static bool order_fixups(zb_builder_t* b)
{
    const uint32_t count = b->fixups.count;

    b->values = (uint64_t*)codx_malloc(((size_t)count + 1) * sizeof(uint64_t));
    b->order = (uint32_t*)codx_malloc(((size_t)count + 1) * sizeof(uint32_t));

    if (!b->values || !b->order)
        return false;

    bool sorted = true;

    for (uint32_t i = 0; i < count; ++i)
    {
        b->values[i] = ZB_PLACEHOLDER;
        b->order[i] = i;
        sorted = sorted && (!i || b->fixups.items[i - 1].offset <= b->fixups.items[i].offset);
    }

    if (sorted || count < 2)
        return true;

    uint32_t* const scratch = (uint32_t*)codx_malloc((size_t)count * sizeof(uint32_t));

    if (!scratch)
        return false;

    sort_order(b->fixups.items, b->order, count, scratch);
    codx_free(scratch);

    return true;
}

bool zb_layout(zb_builder_t* b)
{
    codx_free(b->head);
    codx_free(b->values);
    codx_free(b->order);
    codx_free(b->pool_offsets);
    b->head = nullptr;
    b->values = nullptr;
    b->order = nullptr;
    b->head_size = 0;
    b->segments.count = 0;
    b->fixups.count = 0;
    b->spans.count = 0;

    uint64_t total;

    if (!layout_size(b, &total))
        return false;

    uint64_t head_size = LIST_HEADER + 8ull * b->strings.count + ASSET_ENTRY * b->assets.count;

    for (uint32_t i = 0; i < b->strings.count; ++i)
        if (b->strings.items[i])
            head_size += strlen(b->strings.items[i]) + 1;

    b->head = (uint8_t*)codx_malloc(head_size ? (size_t)head_size : 1);
    b->head_size = head_size;
    b->pool_offsets = (uint64_t*)codx_malloc(((size_t)b->pool_keys.count + 1) * sizeof(uint64_t));

    if (!b->head || !b->pool_offsets)
        return false;

    for (uint32_t i = 0; i < b->pool_keys.count; ++i)
        b->pool_offsets[i] = ZB_NO_FILE;

    b->out_size = total;

    uint8_t* const out = b->head;
    const uint32_t strings = b->strings.count;
    const uint32_t assets = b->assets.count;

    memset(out, 0, LIST_HEADER);
    zb_write32(out, strings);
    zb_write64(out + 8, strings ? ~0ull : 0);
    zb_write32(out + 0x20, assets);
    zb_write64(out + 0x28, assets ? ~0ull : 0);

    const uint64_t cells = LIST_HEADER;
    uint64_t at = cells + 8ull * strings;

    for (uint32_t i = 0; i < strings; ++i)
        zb_write64(out + cells + 8ull * i, b->strings.items[i] ? ~0ull : 0);

    const uint32_t listed = b->walk->listed_strings;
    uint64_t pc_text = LIST_HEADER + 8ull * listed;
    uint64_t* const text_at = (uint64_t*)codx_malloc(((size_t)strings + 1) * sizeof(uint64_t));

    if (!text_at)
        return false;

    for (uint32_t i = 0; i < strings; ++i)
    {
        const char* const text = b->strings.items[i];

        text_at[i] = ZB_NO_FILE;

        if (!text)
            continue;

        const size_t length = strlen(text) + 1;

        text_at[i] = at;
        memcpy(out + at, text, length);
        at += length;
    }

    bool ok = true;

    for (uint32_t s = 0; ok && b->script_map && s < b->script_count && s < listed; ++s)
    {
        const int32_t o = b->script_map[s];
        const bool present = zb_read64(b->zone + LIST_HEADER + 8ull * s) == ~0ull;
        const uint64_t text = present ? pc_text : ZB_NO_FILE;

        if (present)
            pc_text += strlen((const char*)b->zone + pc_text) + 1;

        if (o < 0)
            continue;

        ok = map_span(b, LIST_HEADER + 8ull * s, 8, cells + 8ull * (uint64_t)o);

        if (ok && text != ZB_NO_FILE && text_at[o] != ZB_NO_FILE)
            ok = map_span(b, text, strlen(b->strings.items[o]) + 1, text_at[o]);
    }

    codx_free(text_at);

    if (!ok)
        return false;

    const uint64_t table = at;

    for (uint32_t i = 0; i < b->asset_count; ++i)
        if (b->asset_map[i] >= 0 && !map_span(b, b->walk->asset_table + ASSET_ENTRY * i, ASSET_ENTRY, table + ASSET_ENTRY * (uint64_t)b->asset_map[i]))
            return false;

    for (uint32_t a = 0; a < assets; ++a)
    {
        const zb_asset_t& asset = b->assets.items[a];

        zb_write32(out + at, (uint32_t)asset.type);
        zb_write32(out + at + 4, 0);

        if (asset.header.kind != ZB_TARGET_NONE)
        {
            if (!add_fixup(b, at + 8, asset.header))
                return false;
        }
        else
        {
            zb_write64(out + at + 8, asset.header_marker);
        }

        at += ASSET_ENTRY;
    }

    if (at != head_size || !add_segment(b, 0, head_size, b->head))
        return false;

    for (uint32_t a = 0; a < assets; ++a)
        for (uint32_t i = 0; i < b->assets.items[a].main.count; ++i)
            if (!emit_piece(b, b->pieces.items[b->assets.items[a].main.items[i]], &at))
                return false;

    for (uint32_t a = 0; a < assets; ++a)
        for (uint32_t i = 0; i < b->assets.items[a].deferred.count; ++i)
            if (!emit_piece(b, b->pieces.items[b->assets.items[a].deferred.items[i]], &at))
                return false;

    return at == total && order_fixups(b);
}

static void sort_spans(zb_span_t* items, uint32_t count)
{
    if (count < 2)
        return;

    zb_span_t* const scratch = (zb_span_t*)codx_malloc((size_t)count * sizeof(zb_span_t));

    if (!scratch)
    {
        for (uint32_t i = 1; i < count; ++i)
        {
            const zb_span_t item = items[i];
            uint32_t j = i;

            while (j && items[j - 1].source > item.source)
            {
                items[j] = items[j - 1];
                --j;
            }

            items[j] = item;
        }

        return;
    }

    for (uint32_t width = 1; width < count; width *= 2)
    {
        for (uint32_t left = 0; left < count; left += 2 * width)
        {
            const uint32_t middle = left + width < count ? left + width : count;
            const uint32_t right = left + 2 * width < count ? left + 2 * width : count;
            uint32_t i = left;
            uint32_t j = middle;
            uint32_t k = left;

            while (i < middle && j < right)
                scratch[k++] = items[j].source < items[i].source ? items[j++] : items[i++];

            while (i < middle)
                scratch[k++] = items[i++];

            while (j < right)
                scratch[k++] = items[j++];
        }

        memcpy(items, scratch, (size_t)count * sizeof(zb_span_t));
    }

    codx_free(scratch);
}

static bool map_offset(const zb_builder_t* b, uint64_t offset, uint64_t* output)
{
    *output = ZB_NO_FILE;

    uint32_t low = 0;
    uint32_t high = b->spans.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (b->spans.items[middle].source <= offset)
            low = middle + 1;
        else
            high = middle;
    }

    for (uint32_t k = 0; k < 8 && k < low; ++k)
    {
        const zb_span_t& s = b->spans.items[low - 1 - k];

        if (offset >= s.source && offset < s.source + s.size)
        {
            *output = s.output + (offset - s.source);
            return true;
        }
    }

    return false;
}

static bool map_offset_before(const zb_builder_t* b, uint64_t offset, uint64_t before, uint64_t* output)
{
    uint32_t low = 0;
    uint32_t high = b->spans.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (b->spans.items[middle].source <= offset)
            low = middle + 1;
        else
            high = middle;
    }

    bool found = false;

    for (uint32_t k = 0; k < 8 && k < low; ++k)
    {
        const zb_span_t& s = b->spans.items[low - 1 - k];

        if (offset < s.source || offset >= s.source + s.size)
            continue;

        const uint64_t mapped = s.output + (offset - s.source);

        if (mapped < before && (!found || mapped > *output))
        {
            *output = mapped;
            found = true;
        }
    }

    return found;
}

struct link_t
{
    zb_builder_t*         b;
    const pcwalk_t*       out;
    const pcwalk_index_t* index;
    uint64_t              at;
    char                  why[ZB_LINE_SIZE];
};

static bool output_block_address(link_t* l, uint64_t file, uint64_t* packed)
{
    int block;
    uint64_t offset;

    if (!t7_pcwalk_block_address(l->index, file, &block, &offset))
        return false;

    *packed = packed_address(block, offset);

    return true;
}

static bool header_cell(link_t* l, int32_t type, const char* name, uint64_t* packed)
{
    char ps4[256];

    zb_ps4_name(type, name, ps4, sizeof(ps4));

    const pcwalk_cell_t* const cell = t7_pcwalk_header_cell(l->index, type, ps4);

    if (!cell)
        return false;

    *packed = packed_address(cell->block, cell->offset);

    return true;
}

static bool resolve_alias(link_t* l, uint32_t asset, uint32_t slot, uint64_t* packed)
{
    if (asset >= l->out->asset_count)
    {
        snprintf(l->why, sizeof(l->why), "output asset %u is not in the output walk", asset);
        return false;
    }

    const pcwalk_asset_t& a = l->out->assets[asset];

    if (slot < a.alias_count)
    {
        const pcwalk_alias_t& alias = l->out->aliases[a.alias + slot];

        *packed = packed_address(alias.slot_block, alias.slot);

        return true;
    }

    snprintf(l->why, sizeof(l->why), "output asset %u has %u alias slots, slot %u wanted", asset, a.alias_count, slot);

    return false;
}

static bool resolve_header_cell(link_t* l, uint64_t cell_file, uint64_t* packed)
{
    const zb_builder_t* const b = l->b;
    const pcwalk_pointer_t* const cell = t7_pcwalk_pointer(b->index, cell_file);

    if (!cell || packed_kind(cell->kind))
        return false;

    const pcwalk_registration_t* r = t7_pcwalk_inline_registration(b->index, cell_file);

    if (!r)
        r = t7_pcwalk_registration_at(b->index, cell->block, cell->target, cell_file);

    if (!r)
        return false;

    const char* const name = t7_pcwalk_name(b->walk, r);

    return name && *name && header_cell(l, r->type, name, packed);
}

static bool resolve(link_t* l, const zb_target_t& t, uint64_t* packed)
{
    zb_builder_t* const b = l->b;

    l->why[0] = 0;

    switch (t.kind)
    {
    case ZB_TARGET_OUTPUT:
        if (output_block_address(l, t.offset, packed))
            return true;

        snprintf(l->why, sizeof(l->why), "output offset 0x%llx was not read by the loader", (unsigned long long)t.offset);
        return false;

    case ZB_TARGET_POOL:
    {
        if (t.index >= b->pool_keys.count || b->pool_offsets[t.index] == ZB_NO_FILE)
        {
            snprintf(l->why, sizeof(l->why), "no piece defines the pooled data '%s'", t.index < b->pool_keys.count ? b->pool_keys.items[t.index] : "?");
            return false;
        }

        if (output_block_address(l, b->pool_offsets[t.index], packed))
            return true;

        snprintf(l->why, sizeof(l->why), "pooled data '%s' at output offset 0x%llx was not read by the loader", b->pool_keys.items[t.index],
            (unsigned long long)b->pool_offsets[t.index]);
        return false;
    }

    case ZB_TARGET_SOURCE_FILE:
    {
        uint64_t mapped;

        if (!map_offset(b, t.offset, &mapped))
        {
            snprintf(l->why, sizeof(l->why), "pc file 0x%llx (asset %d) is not in the output", (unsigned long long)t.offset, t7_pcwalk_asset_at(b->index, t.offset));
            return false;
        }

        if (output_block_address(l, mapped, packed))
            return true;

        snprintf(l->why, sizeof(l->why), "output offset 0x%llx (from pc 0x%llx) was not read by the loader", (unsigned long long)mapped, (unsigned long long)t.offset);
        return false;
    }

    case ZB_TARGET_ALIAS:
        return resolve_alias(l, t.index, (uint32_t)t.offset, packed);

    case ZB_TARGET_SOURCE:
    {
        const int32_t owner = t7_pcwalk_alias_owner(b->index, t.block, t.offset);

        if (owner >= 0)
        {
            const pcwalk_asset_t& a = b->walk->assets[owner];
            uint32_t ordinal = 0;

            for (uint32_t i = 0; i < a.alias_count; ++i)
            {
                const pcwalk_alias_t& alias = b->walk->aliases[a.alias + i];

                if (alias.slot_block == t.block && alias.slot == t.offset)
                {
                    ordinal = i;
                    break;
                }
            }

            const int32_t mapped = (uint32_t)owner < b->asset_count ? b->asset_map[owner] : -1;

            if (mapped >= 0 && resolve_alias(l, (uint32_t)mapped, ordinal, packed))
                return true;

            const pcwalk_registration_t* const registered = t7_pcwalk_alias_registration(b->index, t.block, t.offset);
            const char* const name = registered ? t7_pcwalk_name(b->walk, registered) : nullptr;

            if (name && *name && header_cell(l, registered->type, name, packed))
                return true;

            const pcwalk_alias_t* const alias = t7_pcwalk_alias(b->index, t.block, t.offset);

            if (alias)
            {
                const pcwalk_registration_t* const at = t7_pcwalk_registration_at(b->index, alias->header_block, alias->header, a.start);
                const char* const at_name = at ? t7_pcwalk_name(b->walk, at) : nullptr;

                if (at_name && header_cell(l, at->type, at_name, packed))
                    return true;
            }

            if (!l->why[0])
                snprintf(l->why, sizeof(l->why), "pc asset %d (alias target) has no output asset", owner);

            return false;
        }

        uint64_t source;

        if (!t7_pcwalk_file_offset(b->index, t.block, t.offset, t.field, &source))
        {
            snprintf(l->why, sizeof(l->why), "pc address %d:%llx holds no file data", t.block, (unsigned long long)t.offset);
            return false;
        }

        uint64_t output;
        const pcwalk_pointer_t* const pointer = t7_pcwalk_pointer(b->index, t.field);
        const bool alias = pointer && pointer->kind == PCWALK_POINTER_PACKED_ALIAS;

        if (!(alias && map_offset_before(b, source, l->at, &output)) && !map_offset(b, source, &output))
        {
            if (resolve_header_cell(l, source, packed))
                return true;

            snprintf(l->why, sizeof(l->why), "pc file 0x%llx (asset %d) is not in the output", (unsigned long long)source, t7_pcwalk_asset_at(b->index, source));
            return false;
        }

        if (output_block_address(l, output, packed))
            return true;

        snprintf(l->why, sizeof(l->why), "output offset 0x%llx (from pc 0x%llx) was not read by the loader", (unsigned long long)output, (unsigned long long)source);
        return false;
    }

    default:
        break;
    }

    snprintf(l->why, sizeof(l->why), "unknown target");

    return false;
}

uint32_t zb_link(zb_builder_t* b, const pcwalk_t* output, const pcwalk_index_t* index)
{
    link_t l;

    l.b = b;
    l.out = output;
    l.index = index;
    sort_spans(b->spans.items, b->spans.count);

    uint32_t unresolved = 0;

    for (uint32_t i = 0; i < b->fixups.count; ++i)
    {
        const zb_fixup_t& f = b->fixups.items[i];

        if (f.target.kind == ZB_TARGET_SOURCE && is_null_field(b, f.target.field))
        {
            b->values[i] = 0;
            continue;
        }

        uint64_t packed;

        l.at = f.offset;

        if (!resolve(&l, f.target, &packed))
        {
            ++unresolved;
            zb_problem(b, "field 0x%llx (output asset %d): %s", (unsigned long long)f.offset, t7_pcwalk_asset_at(index, f.offset), l.why);
            continue;
        }

        b->values[i] = packed;
    }

    return unresolved;
}

static constexpr uint64_t PATCH_SIZE = 8;
static constexpr size_t STREAM_WINDOW = 1024 * 1024;

static uint32_t segment_at(const zb_segment_t* segments, uint32_t count, uint64_t pos, uint32_t hint)
{
    if (hint < count && segments[hint].out <= pos && pos < segments[hint].out + segments[hint].size)
        return hint;

    if (hint + 1 < count && segments[hint + 1].out <= pos && pos < segments[hint + 1].out + segments[hint + 1].size)
        return hint + 1;

    uint32_t low = 0;
    uint32_t high = count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (segments[middle].out <= pos)
            low = middle + 1;
        else
            high = middle;
    }

    return low ? low - 1 : 0;
}

static const uint8_t* generated_bytes(zb_generated_t* cache, const zb_generator_t* generator)
{
    if (!cache)
        return nullptr;

    if (cache->generator == generator && cache->data)
        return cache->data;

    if (generator->size > cache->capacity)
    {
        if (!cache->growable)
            return nullptr;

        uint8_t* const grown = (uint8_t*)codx_malloc((size_t)generator->size);

        if (!grown)
            return nullptr;

        codx_free(cache->data);
        cache->data = grown;
        cache->capacity = generator->size;
    }

    cache->generator = nullptr;

    if (!generator->fill(generator, cache->data, generator->size))
        return nullptr;

    cache->generator = generator;

    return cache->data;
}

static bool copy_segments(const zb_segment_t* segments, uint32_t count, uint64_t pos, uint8_t* data, size_t size, uint32_t* hint, zb_generated_t* cache)
{
    if (!size)
        return true;

    if (!count)
        return false;

    uint32_t i = segment_at(segments, count, pos, *hint);
    size_t done = 0;

    while (done < size)
    {
        if (i >= count)
            return false;

        const zb_segment_t& s = segments[i];
        const uint64_t at = pos + done;

        if (at < s.out || at >= s.out + s.size)
            return false;

        const uint64_t left = s.out + s.size - at;
        const size_t now = left < size - done ? (size_t)left : size - done;

        const uint8_t* source = s.data;

        if (s.generator && !cache)
            memset(data + done, 0, now);
        else if (s.generator && !(source = generated_bytes(cache, s.generator)))
            return false;
        else
            memcpy(data + done, source + (at - s.out), now);
        done += now;

        if (done < size)
            ++i;
    }

    *hint = i;

    return true;
}

static void overlay(uint8_t* data, uint64_t pos, size_t size, uint64_t offset, uint64_t value)
{
    const uint64_t low = offset > pos ? offset : pos;
    const uint64_t end = pos + size;
    const uint64_t high = offset + PATCH_SIZE < end ? offset + PATCH_SIZE : end;

    if (low < high)
        memcpy(data + (low - pos), (const uint8_t*)&value + (low - offset), (size_t)(high - low));
}

static uint64_t patch_floor(uint64_t pos)
{
    return pos >= PATCH_SIZE - 1 ? pos - (PATCH_SIZE - 1) : 0;
}

static bool out_read(const zb_builder_t* b, uint64_t pos, void* data, size_t size, bool generate)
{
    if (pos > b->out_size || size > b->out_size - pos)
        return false;

    uint32_t hint = 0;
    uint8_t* const bytes = (uint8_t*)data;

    zb_builder_t* const writable = (zb_builder_t*)b;

    if (generate && !writable->generated)
    {
        writable->generated = (zb_generated_t*)codx_calloc(1, sizeof(zb_generated_t));

        if (!writable->generated)
            return false;

        writable->generated->growable = true;
    }

    if (!copy_segments(b->segments.items, b->segments.count, pos, bytes, size, &hint, generate ? writable->generated : nullptr))
        return false;

    if (!b->order || !b->values)
        return true;

    const uint64_t floor = patch_floor(pos);
    uint32_t low = 0;
    uint32_t high = b->fixups.count;

    while (low < high)
    {
        const uint32_t middle = low + (high - low) / 2;

        if (b->fixups.items[b->order[middle]].offset < floor)
            low = middle + 1;
        else
            high = middle;
    }

    for (uint32_t i = low; i < b->fixups.count; ++i)
    {
        const uint32_t f = b->order[i];
        const uint64_t offset = b->fixups.items[f].offset;

        if (offset >= pos + size)
            break;

        overlay(bytes, pos, size, offset, b->values[f]);
    }

    return true;
}

struct out_stream_t
{
    const zb_builder_t* b;
    uint64_t            pos;
    uint64_t            start;
    uint64_t            length;
    uint8_t*            buffer;
    bool                failed;
};

static bool out_chunk(void* context, const uint8_t** data, size_t* size)
{
    out_stream_t* const s = (out_stream_t*)context;

    if (s->failed || s->pos >= s->b->out_size)
        return false;

    if (s->pos < s->start || s->pos >= s->start + s->length)
    {
        const uint64_t left = s->b->out_size - s->pos;
        const uint64_t length = left < STREAM_WINDOW ? left : STREAM_WINDOW;

        if (!out_read(s->b, s->pos, s->buffer, (size_t)length, false))
        {
            s->failed = true;
            return false;
        }

        s->start = s->pos;
        s->length = length;
    }

    *data = s->buffer + (s->pos - s->start);
    *size = (size_t)(s->start + s->length - s->pos);

    return true;
}

static void out_consume(void* context, size_t size)
{
    out_stream_t* const s = (out_stream_t*)context;
    const uint64_t left = s->b->out_size - s->pos;

    s->pos += size < left ? size : left;
}

static void out_reader_rewind(out_stream_t* stream)
{
    stream->pos = 0;
    stream->start = 0;
    stream->length = 0;
    stream->failed = false;
}

static bool out_reader(pcwalk_reader_t* reader, out_stream_t* stream, const zb_builder_t* b)
{
    memset(stream, 0, sizeof(*stream));
    stream->b = b;
    stream->buffer = (uint8_t*)codx_malloc(STREAM_WINDOW);
    reader->context = stream;
    reader->chunk = out_chunk;
    reader->consume = out_consume;
    reader->error = nullptr;
    reader->size = b->out_size;
    reader->stable = false;

    return stream->buffer != nullptr;
}

bool zb_output_take(zb_builder_t* b, zb_output_t* output)
{
    memset(output, 0, sizeof(*output));

    uint32_t owned = b->head ? 1 : 0;

    uint64_t largest = 0;

    for (uint32_t i = 0; i < b->pieces.count; ++i)
        if (b->pieces.items[i].data)
            ++owned;

    owned += b->generators.count;

    for (uint32_t i = 0; i < b->generators.count; ++i)
        if (b->generators.items[i]->size > largest)
            largest = b->generators.items[i]->size;

    if (largest)
    {
        output->generated.data = (uint8_t*)codx_malloc((size_t)largest);
        output->generated.capacity = output->generated.data ? largest : 0;
    }

    output->owned = (uint8_t**)codx_malloc(((size_t)owned + 1) * sizeof(uint8_t*));
    output->patches = (zb_patch_t*)codx_malloc(((size_t)b->fixups.count + 1) * sizeof(zb_patch_t));

    if (!output->owned || !output->patches || !b->order || !b->values || (largest && !output->generated.data))
    {
        zb_output_free(output);
        return false;
    }

    for (uint32_t i = 0; i < b->fixups.count; ++i)
    {
        const uint32_t f = b->order[i];
        const zb_patch_t patch = { b->fixups.items[f].offset, b->values[f] };

        if (output->patch_count && output->patches[output->patch_count - 1].offset == patch.offset)
            output->patches[output->patch_count - 1] = patch;
        else
            output->patches[output->patch_count++] = patch;
    }

    if (b->head)
        output->owned[output->owned_count++] = b->head;

    for (uint32_t i = 0; i < b->pieces.count; ++i)
    {
        if (b->pieces.items[i].data)
            output->owned[output->owned_count++] = b->pieces.items[i].data;

        b->pieces.items[i].data = nullptr;
    }

    for (uint32_t i = 0; i < b->generators.count; ++i)
        output->owned[output->owned_count++] = (uint8_t*)b->generators.items[i];

    b->generators.count = 0;

    b->head = nullptr;
    output->size = b->out_size;
    output->segments = b->segments.items;
    output->segment_count = b->segments.count;
    b->segments.items = nullptr;
    b->segments.count = 0;
    b->segments.capacity = 0;

    return true;
}

bool zb_output_read(zb_output_t* output, uint64_t pos, void* data, size_t size)
{
    if (pos > output->size || size > output->size - pos)
        return false;

    uint8_t* const bytes = (uint8_t*)data;

    if (!copy_segments(output->segments, output->segment_count, pos, bytes, size, &output->segment_hint, &output->generated))
        return false;

    const uint64_t floor = patch_floor(pos);
    uint32_t i = output->patch_hint;

    if (!(i <= output->patch_count && (i == output->patch_count || output->patches[i].offset >= floor) && (!i || output->patches[i - 1].offset < floor)))
    {
        uint32_t low = 0;
        uint32_t high = output->patch_count;

        while (low < high)
        {
            const uint32_t middle = low + (high - low) / 2;

            if (output->patches[middle].offset < floor)
                low = middle + 1;
            else
                high = middle;
        }

        i = low;
    }

    output->patch_hint = i;

    for (; i < output->patch_count && output->patches[i].offset < pos + size; ++i)
        overlay(bytes, pos, size, output->patches[i].offset, output->patches[i].value);

    return true;
}

void zb_output_free(zb_output_t* output)
{
    for (uint32_t i = 0; i < output->owned_count; ++i)
        codx_free(output->owned[i]);

    codx_free(output->owned);
    codx_free(output->generated.data);
    codx_free(output->patches);
    codx_free(output->segments);
    memset(output, 0, sizeof(*output));
}

static constexpr uint64_t RELEASE_MINIMUM = 64 * 1024;

struct used_range_t
{
    uint64_t start;
    uint64_t end;
};

static void sort_ranges(used_range_t* items, used_range_t* scratch, uint32_t count)
{
    for (uint32_t width = 1; width < count; width *= 2)
    {
        for (uint32_t left = 0; left < count; left += 2 * width)
        {
            const uint32_t middle = left + width < count ? left + width : count;
            const uint32_t right = left + 2 * width < count ? left + 2 * width : count;
            uint32_t i = left;
            uint32_t j = middle;
            uint32_t k = left;

            while (i < middle && j < right)
                scratch[k++] = items[j].start < items[i].start ? items[j++] : items[i++];

            while (i < middle)
                scratch[k++] = items[i++];

            while (j < right)
                scratch[k++] = items[j++];
        }

        memcpy(items, scratch, (size_t)count * sizeof(used_range_t));
    }
}

uint64_t zb_release_zone(zb_builder_t* b)
{
    uint32_t count = 1;

    for (uint32_t i = 0; i < b->pieces.count; ++i)
        if ((b->pieces.items[i].kind == ZB_PIECE_COPY && b->pieces.items[i].size) || b->pieces.items[i].generator)
            ++count;

    used_range_t* const ranges = (used_range_t*)codx_malloc((size_t)count * 2 * sizeof(used_range_t));

    if (!ranges)
        return 0;

    uint32_t used = 0;

    ranges[used++] = { 0, b->walk->asset_table + ASSET_ENTRY * b->walk->asset_count };

    for (uint32_t i = 0; i < b->pieces.count; ++i)
    {
        const zb_piece_t& piece = b->pieces.items[i];

        if (piece.kind == ZB_PIECE_COPY && piece.size)
            ranges[used++] = { piece.file, piece.file + piece.size };
        else if (piece.generator && piece.generator->source_size)
            ranges[used++] = { piece.generator->source, piece.generator->source + piece.generator->source_size };
    }

    sort_ranges(ranges, ranges + count, used);

    uint32_t gaps = 0;
    uint64_t covered = 0;
    used_range_t* const holes = ranges + count;

    for (uint32_t i = 0; i < used; ++i)
    {
        if (ranges[i].start > covered && ranges[i].start - covered >= RELEASE_MINIMUM)
            holes[gaps++] = { covered, ranges[i].start };

        if (ranges[i].end > covered)
            covered = ranges[i].end;
    }

    if (b->zone_size > covered && b->zone_size - covered >= RELEASE_MINIMUM)
        holes[gaps++] = { covered, b->zone_size };

    uint64_t released = 0;

    for (uint32_t i = gaps; i-- > 0;)
        released += codx_release_range((void*)b->zone, (size_t)holes[i].start, (size_t)holes[i].end);

    codx_free(ranges);

    return released;
}

bool zb_build(zb_builder_t* b, const zb_build_options_t* options, zb_result_t* result)
{
    memset(result, 0, sizeof(*result));

    if (options->release_zone)
        zb_release_zone(b);

    if (!zb_layout(b))
    {
        snprintf(result->error, sizeof(result->error), "layout failed (out of memory or an uncommitted rebuilt read)");
        return false;
    }

    pcwalk_header_t layout_header;

    memset(&layout_header, 0, sizeof(layout_header));
    layout_header.size = b->out_size;
    layout_header.platform = PCWALK_PLATFORM_PS4;
    layout_header.compression = 1;

    for (int k = 0; k < PCWALK_BLOCKS; ++k)
        layout_header.block_size[k] = LAYOUT_BLOCK_SIZE;

    out_stream_t stream;
    pcwalk_reader_t reader;
    pcwalk_t* const walk = (pcwalk_t*)codx_calloc(1, sizeof(pcwalk_t));
    pcwalk_index_t index;

    memset(&index, 0, sizeof(index));

    if (!out_reader(&reader, &stream, b) || !walk)
    {
        codx_free(stream.buffer);
        codx_free(walk);
        snprintf(result->error, sizeof(result->error), "out of memory for the layout walk");
        return false;
    }

    t7_pcwalk_run(&t7_pcwalk_ps4, &layout_header, &reader, true, walk);

    if (!walk->exact || walk->final_pos != b->out_size)
    {
        snprintf(result->error, sizeof(result->error), "the PS4 layout walk failed at 0x%llx of 0x%llx: %s", (unsigned long long)walk->pos,
            (unsigned long long)b->out_size, walk->error);

        if (b->line)
            t7_pcwalk_failure(walk, &t7_pcwalk_ps4, b->line, b->line_context);

        t7_pcwalk_free(walk);
        codx_free(walk);
        codx_free(stream.buffer);
        return false;
    }

    if (!t7_pcwalk_index(walk, &index))
    {
        snprintf(result->error, sizeof(result->error), "out of memory for the layout index");
        t7_pcwalk_free(walk);
        codx_free(walk);
        codx_free(stream.buffer);
        return false;
    }

    const uint32_t unresolved = zb_link(b, walk, &index);

    uint8_t* const h = result->header;

    memcpy(h, options->template_header, PCWALK_HEADER_SIZE);
    h[HEADER_PLATFORM] = PCWALK_PLATFORM_PS4;
    h[HEADER_SERVER] = 0;

    if (options->checksum)
        memcpy(h + HEADER_CHECKSUM, options->checksum, ZB_CHECKSUM_SIZE);

    const uint64_t template8 = zb_read64(options->template_header + HEADER_BLOCK_SIZES + 8 * 8);

    for (int k = 0; k < PCWALK_BLOCKS; ++k)
    {
        uint64_t size = walk->high[k];

        if (k == 0)
            size = walk->high[0] + LIST_HEADER;
        else if (k == 7)
            size = 0;
        else if (k == 8)
            size = template8;

        zb_write64(h + HEADER_BLOCK_SIZES + 8 * (size_t)k, size);
    }

    zb_write64(h + HEADER_ZONE_SIZE, b->out_size);
    h[HEADER_COMPRESSION] = 1;
    h[HEADER_ENCRYPTED] = 0;
    memset(h + HEADER_SIGNATURE, 0, SIGNATURE_SIZE);

    t7_pcwalk_index_free(&index);
    t7_pcwalk_free(walk);

    bool ok = unresolved == 0;

    if (options->check)
    {
        pcwalk_header_t final_header;
        char error[PCWALK_ERROR_SIZE];

        if (!t7_pcwalk_header(h, PCWALK_HEADER_SIZE, &final_header, error, sizeof(error)))
        {
            snprintf(result->error, sizeof(result->error), "the built header does not parse: %s", error);
            codx_free(walk);
            codx_free(stream.buffer);
            return false;
        }

        out_reader_rewind(&stream);

        result->final_clean = t7_pcwalk_run(&t7_pcwalk_ps4, &final_header, &reader, false, walk) && walk->final_pos == b->out_size;
        result->final_misses = walk->misses;

        const uint32_t unfilled = walk->offsets[PCWALK_OFFSET_ALIAS][FORWARD_MISS_TAG];

        if (unfilled)
        {
            result->final_clean = false;
            snprintf(result->error, sizeof(result->error), "%u asset references point forward to alias slots no later asset fills", unfilled);
        }

        if (!result->final_clean && b->line)
            t7_pcwalk_failure(walk, &t7_pcwalk_ps4, b->line, b->line_context);

        t7_pcwalk_free(walk);
        ok = ok && result->final_clean;
    }

    codx_free(walk);
    codx_free(stream.buffer);

    if (!ok && !result->error[0])
        snprintf(result->error, sizeof(result->error), "%u fixups did not resolve, final walk %s (%u misses)", unresolved, result->final_clean ? "clean" : "not clean",
            result->final_misses);

    result->ok = ok;

    return ok;
}
