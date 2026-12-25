#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/commands/assets.hpp"

using enum_assets_t = void (*)(int type, void (*each)(uintptr_t header, void* user), void* user, bool overrides);
using all_assets_t = int (*)(int type, uintptr_t* out);
using asset_name_t = const char* (*)(const void* asset);

static constexpr int ASSET_ROOM = 1024;

struct asset_t
{
    int       type;
    uintptr_t header;
};

struct pool_t
{
    int         type;
    const char* filter;
    const char* wanted;
    uintptr_t   found;
    int         total;
    int         shown;
};

static const char* type_name(int type)
{
    return ((const char* const*)((uintptr_t)get_base_address() + g_iw->g_assetTypeNames))[type];
}

static bool type_of(const char* text, int* type)
{
    for (int i = 0; i < g_iw->assets.types; ++i)
    {
        if (str_equals_nocase(text, type_name(i)))
        {
            *type = i;
            return true;
        }
    }

    char* end = nullptr;
    const long value = strtol(text, &end, 10);

    if (end == text || *end || value < 0 || value >= g_iw->assets.types)
        return false;

    *type = (int)value;
    return true;
}

static const char* asset_name(int type, uintptr_t header)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (g_iw->assets.DB_XAssetGetNameHandler)
    {
        const asset_name_t name_of = ((const asset_name_t*)(base + g_iw->assets.DB_XAssetGetNameHandler))[type];
        return name_of ? name_of(&header) : nullptr;
    }

    const asset_t asset = { type, header };
    return ((asset_name_t)(base + g_iw->assets.DB_GetXAssetName))(&asset);
}

static void visit(uintptr_t header, void* user)
{
    pool_t* const pool = (pool_t*)user;
    const char* const name = header ? asset_name(pool->type, header) : nullptr;

    ++pool->total;

    if (!name)
        return;

    if (pool->wanted)
    {
        if (!pool->found && str_equals_nocase(name, pool->wanted))
            pool->found = header;

        return;
    }

    if (pool->filter[0] && !str_contains_nocase(name, pool->filter))
        return;

    char line[LINES_LEN];

    ++pool->shown;
    snprintf(line, sizeof(line), "%s: %s", type_name(pool->type), name);
    log_console(line);
}

static void each_asset(pool_t* pool)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (g_iw->assets.DB_EnumXAssets)
    {
        ((enum_assets_t)(base + g_iw->assets.DB_EnumXAssets))(pool->type, visit, pool, true);
        return;
    }

    const all_assets_t all = (all_assets_t)(base + g_iw->assets.DB_GetAllXAssetOfType);
    const int expected = all(pool->type, nullptr);

    if (expected <= 0)
        return;

    uintptr_t* const headers = (uintptr_t*)codx_malloc(sizeof(uintptr_t) * (size_t)(expected + ASSET_ROOM));

    if (!headers)
    {
        log_error("listassetpool", "There is not enough memory for the list.");
        return;
    }

    const int count = all(pool->type, headers);

    for (int i = 0; i < count; ++i)
        visit(headers[i], pool);

    codx_free(headers);
}

static void listassetpool_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        log_info("listassetpool", "listassetpool <poolnumber> [filter]: list all the assets in the specified pool");

        for (int type = 0; type < g_iw->assets.types; ++type)
        {
            char line[LINES_LEN];

            snprintf(line, sizeof(line), "%d %s", type, type_name(type));
            log_console(line);
        }

        return;
    }

    pool_t pool = { 0, console_arg(args, 2), nullptr, 0, 0, 0 };

    if (!type_of(console_arg(args, 1), &pool.type))
    {
        log_error("listassetpool", "Invalid pool passed must be between [%d, %d]", 0, g_iw->assets.types - 1);
        return;
    }

    log_info("listassetpool", "Listing assets in pool %s", type_name(pool.type));
    each_asset(&pool);
    log_info("listassetpool", "Total %s assets: %d/%d", type_name(pool.type), pool.shown, pool.total);
}

static void findasset_command(const console_args_t& args)
{
    int type = 0;

    if (args.argc < 3 || !type_of(console_arg(args, 1), &type))
    {
        log_info("findasset", "usage: findasset <type name|type number> <name>");
        return;
    }

    for (int i = 2; i < args.argc; ++i)
    {
        pool_t pool = { type, "", console_arg(args, i), 0, 0, 0 };

        each_asset(&pool);

        if (pool.found)
            log_info("findasset", "%s %s: loaded at %p", type_name(type), pool.wanted, (void*)pool.found);
        else
            log_info("findasset", "%s %s: not loaded", type_name(type), pool.wanted);
    }
}

void iw_asset_commands_register()
{
    console_command("listassetpool", listassetpool_command);
    console_command("findasset", findasset_command);
}
