#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using table_get_t = void (*)(const char* name, uintptr_t* asset);

static constexpr size_t TABLE_HEADER_SIZE = 32;
static constexpr size_t TABLE_CELL_SIZE = 16;

static const char* const KEPT_TABLES[] = { "gamedata/loot/mplootitems.csv", "gamedata/loot/zmlootitems.csv", "gamedata/weapons/mp/mp_attributesTable.csv" };
static constexpr int KEPT_TABLE_COUNT = (int)(sizeof(KEPT_TABLES) / sizeof(KEPT_TABLES[0]));

static void* StringTable_Get_s = nullptr;
static uint8_t* g_kept_tables[KEPT_TABLE_COUNT] = {};

static int kept_table_index(const char* name)
{
    if (!name || !readable((uintptr_t)name, 1))
        return -1;

    for (int i = 0; i < KEPT_TABLE_COUNT; ++i)
        if (!strcasecmp(KEPT_TABLES[i], name))
            return i;

    return -1;
}

static uint8_t* copy_table(uintptr_t asset)
{
    const int32_t columns = *(const int32_t*)(asset + 8);
    const int32_t rows = *(const int32_t*)(asset + 12);
    const uintptr_t cells = *(const uintptr_t*)(asset + 16);

    if (columns <= 0 || rows <= 0 || !cells)
        return nullptr;

    const size_t count = (size_t)columns * (size_t)rows;
    const uintptr_t index = *(const uintptr_t*)(asset + 24);
    const size_t index_size = index ? sizeof(int16_t) * count : 0;
    size_t text = 0;

    for (size_t i = 0; i < count; ++i)
    {
        const char* const value = *(const char* const*)(cells + TABLE_CELL_SIZE * i);
        text += (value ? strlen(value) : 0) + 1;
    }

    uint8_t* const copy = (uint8_t*)codx_malloc(TABLE_HEADER_SIZE + TABLE_CELL_SIZE * count + index_size + text);

    if (!copy)
        return nullptr;

    memcpy(copy, (const void*)asset, TABLE_HEADER_SIZE);
    *(uintptr_t*)(copy + 24) = 0;

    uint8_t* const copied_cells = copy + TABLE_HEADER_SIZE;
    uint8_t* const copied_index = copied_cells + TABLE_CELL_SIZE * count;
    char* strings = (char*)(copied_index + index_size);

    if (index_size)
    {
        memcpy(copied_index, (const void*)index, index_size);
        *(uintptr_t*)(copy + 24) = (uintptr_t)copied_index;
    }

    memcpy(copied_cells, (const void*)cells, TABLE_CELL_SIZE * count);
    *(uintptr_t*)(copy + 16) = (uintptr_t)copied_cells;

    for (size_t i = 0; i < count; ++i)
    {
        const char* const value = *(const char* const*)(cells + TABLE_CELL_SIZE * i);
        const size_t length = value ? strlen(value) : 0;

        memcpy(strings, value ? value : "", length + 1);
        *(char**)(copied_cells + TABLE_CELL_SIZE * i) = strings;
        strings += length + 1;
    }

    return copy;
}

static void keep_table(int index, uintptr_t asset)
{
    if (g_kept_tables[index] || !asset || *(const int32_t*)(asset + 12) <= 0 || !*(const uintptr_t*)(asset + 16))
        return;

    uint8_t* const copy = copy_table(asset);

    if (!copy)
        return;

    *(const char**)copy = KEPT_TABLES[index];
    g_kept_tables[index] = copy;
}

static bool table_usable(const char* name, uintptr_t asset)
{
    if (!asset || !readable(asset, TABLE_HEADER_SIZE) || *(const int32_t*)(asset + 12) <= 0 || !*(const uintptr_t*)(asset + 16))
        return false;

    const char* const own = *(const char* const*)asset;

    return own && readable((uintptr_t)own, 1) && !strcasecmp(own, name);
}

uintptr_t t7_loot_table_fallback(const char* name, uintptr_t found)
{
    const int index = kept_table_index(name);

    if (index < 0)
        return found;

    if (table_usable(name, found))
    {
        keep_table(index, found);
        return found;
    }

    if (!g_kept_tables[index])
        return found;

    return (uintptr_t)g_kept_tables[index];
}

static uint64_t StringTable_Get_d(HOOK_ARGS)
{
    const char* const name = (const char*)a1;
    uintptr_t* const out = (uintptr_t*)a2;
    const uint64_t result = ((hook_passthrough_t)StringTable_Get_s)(HOOK_FORWARD);
    const int index = kept_table_index(name);

    if (index < 0 || !out)
        return result;

    *out = t7_loot_table_fallback(name, *out);

    return result;
}

void t7_loot_tables_prefetch()
{
    if (!t7_cmd::on_frontend())
        return;

    for (int index = 0; index < KEPT_TABLE_COUNT; ++index)
    {
        if (g_kept_tables[index])
            continue;

        uintptr_t asset = 0;

        ((table_get_t)game_offset(t7_addr::assets::StringTable_Get))(KEPT_TABLES[index], &asset);

        if (table_usable(KEPT_TABLES[index], asset))
            keep_table(index, asset);
    }
}

bool t7_loot_tables_install()
{
    return HOOK(StringTable_Get, game_offset(t7_addr::assets::StringTable_Get));
}
