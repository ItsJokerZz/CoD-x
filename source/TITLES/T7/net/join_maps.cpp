#include "TITLES/T7/includes.hpp"

static constexpr size_t MAP_TABLE_HASH = 656;
static constexpr size_t MAP_TABLE_ENTRY = 648;
static constexpr size_t MAP_TABLE_STRIDE = 16;
static constexpr size_t MAP_ENTRY_CONTENT = 240;
static constexpr int32_t MAP_CONTENT_MAX = 989999;
static constexpr int ZONE_FOLDERS_DLC = 7;
static constexpr int INSTALLED_CACHE = 160;

static void* MapAvailable_s = nullptr;
static bool g_missing_logged = false;

static bool map_in_table(const char* name, int32_t* content)
{
    if (!name || !*name)
        return false;

    uint32_t hash = 5381;

    for (const char* c = name; *c; ++c)
        hash = (uint32_t)(*c >= 'A' && *c <= 'Z' ? *c + 32 : *c) + 33 * hash;

    const uintptr_t table = game_offset(t7_addr::maps::mapTable);
    int32_t low = 0;
    int32_t high = *(const int32_t*)game_offset(t7_addr::maps::mapTableCount);

    while (low < high)
    {
        const int32_t middle = (low + high) / 2;
        const uint32_t found = *(const uint32_t*)(table + MAP_TABLE_HASH + (size_t)middle * MAP_TABLE_STRIDE);

        if (found > hash)
        {
            high = middle;
        }
        else if (found < hash)
        {
            low = middle + 1;
        }
        else
        {
            const uintptr_t entry = *(const uintptr_t*)(table + MAP_TABLE_ENTRY + (size_t)middle * MAP_TABLE_STRIDE);

            if (!entry)
                return false;

            *content = *(const int32_t*)(entry + MAP_ENTRY_CONTENT);

            return *content <= MAP_CONTENT_MAX;
        }
    }

    return false;
}

struct installed_t
{
    uint32_t hash;
    bool     installed;
};

static installed_t g_installed[INSTALLED_CACHE] = {};
static int g_installed_count = 0;

static bool zone_installed(const char* name)
{
    uint32_t hash = 5381;

    for (const char* c = name; *c; ++c)
        hash = (uint32_t)(uint8_t)*c + 33 * hash;

    for (int i = 0; i < g_installed_count; ++i)
        if (g_installed[i].hash == hash)
            return g_installed[i].installed;

    char path[256];
    bool installed = false;

    snprintf(path, sizeof(path), "/app0/zone/%s.ff", name);
    installed = file_exists(path);

    for (int d = 0; !installed && d < ZONE_FOLDERS_DLC; ++d)
    {
        snprintf(path, sizeof(path), "/app0/dlc%02d/zone/%s.ff", d, name);
        installed = file_exists(path);
    }

    if (g_installed_count < INSTALLED_CACHE)
        g_installed[g_installed_count++] = { hash, installed };

    return installed;
}

bool t7_join_map_listed(const char* name)
{
    int32_t content = 0;

    return map_in_table(name, &content);
}

bool t7_join_map_installed(const char* name)
{
    int32_t content = 0;

    return name && map_in_table(name, &content) && zone_installed(name);
}

static uint64_t MapAvailable_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)MapAvailable_s)(HOOK_FORWARD);

    if (result & 0xFF)
        return result;

    const char* const name = (const char*)a1;

    if (name && readable((uintptr_t)name, 1) && t7_usermaps_available(name))
        return 1;

    int32_t content = 0;
    const bool known = name && readable((uintptr_t)name, 1) && map_in_table(name, &content);

    if (known && zone_installed(name))
        return 1;

    if (!t7_join_loading_map())
        return result;

    if (known)
        return 1;

    if (!g_missing_logged && name && readable((uintptr_t)name, 1))
    {
        g_missing_logged = true;
        t7_download_map_changed(name);
        log_error("join", "Missing map '%.64s', it is not on this console.", name);
    }

    return result;
}

bool t7_join_map_owned(const char* map_name)
{
    if (!MapAvailable_s || !map_name || !*map_name)
        return true;

    int32_t content = 0;

    if (map_in_table(map_name, &content))
        return zone_installed(map_name);

    return (((hook_passthrough_t)MapAvailable_s)((uint64_t)map_name, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0) & 0xFF) != 0;
}

void t7_join_maps_reset()
{
    g_missing_logged = false;
}

bool t7_join_maps_install()
{
    return HOOK(MapAvailable, game_offset(t7_addr::maps::Map_IsAvailable));
}
