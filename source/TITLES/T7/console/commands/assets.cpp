#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using namespace t7_cmd;

using enum_assets_t = void (*)(uint32_t type, void (*each)(uint64_t header, void* user), void* user, bool overrides);
using asset_name_t = const char* (*)(const uint64_t* header);

static constexpr int ASSET_TYPES = 107;
static constexpr size_t FIND_IMAGE_REGS = 168;
static constexpr size_t FIND_IMAGE_WIDTH = 238;
static constexpr size_t FIND_IMAGE_HEIGHT = 240;
static constexpr size_t FIND_IMAGE_PIXELS = 256;

struct asset_type_name_t
{
    const char* name;
    uint64_t    type;
};

static const asset_type_name_t ASSET_TYPE_NAMES[] = {
    { "xmodel", 4 }, { "material", 6 }, { "techset", 8 }, { "image", 9 }, { "sound", 10 }, { "fx", 38 },
};

static bool asset_type_of(const char* text, uint64_t* type)
{
    for (const asset_type_name_t& entry : ASSET_TYPE_NAMES)
    {
        if (!strcasecmp(text, entry.name))
        {
            *type = entry.type;
            return true;
        }
    }

    char* end = nullptr;
    const unsigned long value = strtoul(text, &end, 10);

    if (!end || end == text || *end)
        return false;

    *type = value;
    return true;
}

struct pool_t
{
    asset_name_t name_of;
    const char*  type;
    const char*  filter;
    int          total;
    int          shown;
};

static const char* type_name(int type)
{
    return ((const char* const*)game_offset(t7_addr::assets::g_assetNames))[type];
}

static void list_asset(uint64_t header, void* user)
{
    pool_t* const pool = (pool_t*)user;
    const char* const name = pool->name_of(&header);
    char line[LINES_LEN];

    ++pool->total;

    if (!name || (pool->filter[0] && !str_contains_nocase(name, pool->filter)))
        return;

    ++pool->shown;
    snprintf(line, sizeof(line), "%s: %s", pool->type, name);
    log_console(line);
}

static void listassetpool_command(const console_args_t& args)
{
    if (args.argc < 2)
    {
        log_info("listassetpool", "listassetpool <poolnumber> [filter]: list all the assets in the specified pool");

        for (int type = 0; type < ASSET_TYPES; ++type)
        {
            char line[LINES_LEN];

            snprintf(line, sizeof(line), "%d %s", type, type_name(type));
            log_console(line);
        }

        return;
    }

    uint64_t type = 0;

    if (!asset_type_of(args.argv[1], &type) || type >= ASSET_TYPES)
    {
        log_error("listassetpool", "Invalid pool passed must be between [%d, %d]", 0, ASSET_TYPES - 1);
        return;
    }

    pool_t pool = { ((const asset_name_t*)game_offset(t7_addr::assets::DB_XAssetGetNameHandler))[type], type_name((int)type), console_arg(args, 2), 0, 0 };

    if (!pool.name_of)
        return;

    log_info("listassetpool", "Listing assets in pool %s", pool.type);
    ((enum_assets_t)game_offset(t7_addr::assets::DB_EnumXAssets))((uint32_t)type, list_asset, &pool, true);
    log_info("listassetpool", "Total %s assets: %d/%d", pool.type, pool.shown, pool.total);
}

static void findasset_command(const console_args_t& args)
{
    uint64_t type = 0;

    if (args.argc < 3 || !asset_type_of(args.argv[1], &type))
    {
        log_info("findasset", "usage: findasset <image|material|techset|fx|xmodel|sound|type number> <name>");
        return;
    }

    const find_asset_t find = (find_asset_t)game_offset(t7_addr::assets::DB_FindXAssetHeader);
    const uintptr_t white = type == 9 ? find(9, "$white", 0, 0) : 0;

    for (int i = 2; i < args.argc; ++i)
    {
        const char* const name = args.argv[i];
        const uintptr_t asset = find(type, name, 0, 0);

        if (!asset)
        {
            log_info("findasset", "%s %s: not loaded", args.argv[1], name);
            continue;
        }

        if (type != 9 || !readable(asset, FIND_IMAGE_PIXELS + sizeof(uint64_t)))
        {
            log_info("findasset", "%s %s: loaded at %p", args.argv[1], name, (void*)asset);
            continue;
        }

        const uint16_t width = *(const uint16_t*)(asset + FIND_IMAGE_WIDTH);
        const uint16_t height = *(const uint16_t*)(asset + FIND_IMAGE_HEIGHT);
        const uint64_t pixels = *(const uint64_t*)(asset + FIND_IMAGE_PIXELS);
        const bool same_white = white && asset != white && readable(white, FIND_IMAGE_PIXELS + sizeof(uint64_t)) &&
                                pixels == *(const uint64_t*)(white + FIND_IMAGE_PIXELS) &&
                                !memcmp((const void*)(asset + FIND_IMAGE_REGS), (const void*)(white + FIND_IMAGE_REGS), 32);

        log_info("findasset", "image %s: %ux%u at %p%s", name, width, height, (void*)asset, same_white ? ", the real image is missing" : "");
    }
}

void t7_assets_commands_register()
{
    t7_command("findasset", findasset_command);
    t7_command("listassetpool", listassetpool_command);
}
