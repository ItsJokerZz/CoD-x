#include "TITLES/IW6/includes.hpp"

static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_SLOT = 16;
static constexpr int HEATMAP_SIZE = 256;
static constexpr int HEATMAP_COLUMN_SHIFT = 7;

using namespace iw6_addr::population;

static constexpr uint64_t REBUILD_SPACING_US = 2 * 1000 * 1000;
static constexpr char ONLINE_COUNT[] = "online";
static constexpr int DOT_RADIUS = 1;
static constexpr int SELF_COUNT = 1;

static uintptr_t g_base = 0;
static uint8_t* g_grid = nullptr;
static volatile bool g_ready = false;
static volatile int g_humans = 0;
static uint32_t g_list_revision = 0;
static uint32_t g_geo_revision = 0;
static uint64_t g_last_build = 0;
static int g_logged_servers = -1;
static int g_logged_humans = -1;
static int g_logged_placed = -1;
static int g_logged_mode = -1;
static int g_mode = -1;

static void* Heatmap_IsReady_s = nullptr;
static void* Heatmap_StartDownload_s = nullptr;
static void* Population_GetCount_s = nullptr;
static void* Lua_GetTotalPopulation_s = nullptr;

static bool Heatmap_IsReady_d()
{
    return g_ready;
}

static void Heatmap_StartDownload_d(uint32_t)
{
}

static uint32_t Population_GetCount_d(const char* name)
{
    if (g_ready && name && str_equals_nocase(name, ONLINE_COUNT))
        return (uint32_t)g_humans;

    return ((uint32_t (*)(const char*))Population_GetCount_s)(name);
}

static uint64_t Lua_GetTotalPopulation_d(uintptr_t state, uintptr_t a2, uintptr_t a3, uintptr_t a4, uintptr_t a5, uintptr_t a6)
{
    const uint64_t result = ((uint64_t (*)(uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t, uintptr_t))Lua_GetTotalPopulation_s)(state, a2, a3, a4, a5, a6);

    if (g_ready && state && result == 1)
        *(float*)(*(const uintptr_t*)(state + LUA_TOP) - LUA_SLOT + 8) = (float)g_humans;

    return result;
}

static bool is_extinction(const server_entry_t& entry)
{
    return str_starts_with_nocase(entry.game_type, "alien") || str_starts_with_nocase(entry.map_name, "mp_alien");
}

static int clamp_cell(float value)
{
    const int cell = (int)value;

    return cell < 0 ? 0 : cell >= HEATMAP_SIZE ? HEATMAP_SIZE - 1 : cell;
}

static void add_cell(int x, int y, int weight)
{
    if (y < 0 || y >= HEATMAP_SIZE)
        return;

    uint8_t& cell = g_grid[y * HEATMAP_SIZE + (x + HEATMAP_SIZE + HEATMAP_COLUMN_SHIFT) % HEATMAP_SIZE];
    const int value = cell + weight;

    cell = (uint8_t)(value > 255 ? 255 : value);
}

static void place(float latitude, float longitude, int weight)
{
    const int x = clamp_cell((longitude + 180.0f) / 360.0f * HEATMAP_SIZE);
    const int y = clamp_cell((latitude + 90.0f) / 180.0f * HEATMAP_SIZE);

    for (int dy = -DOT_RADIUS; dy <= DOT_RADIUS; ++dy)
        for (int dx = -DOT_RADIUS; dx <= DOT_RADIUS; ++dx)
            add_cell(x + dx, y + dy, dx || dy ? 1 : weight);
}

static bool in_extinction()
{
    return *(const volatile uint8_t*)(g_base + iw6_addr::net::aliensMode) != 0;
}

static void rebuild(server_list_t* list, bool aliens)
{
    server_entry_t* const entries = (server_entry_t*)pool_alloc(sizeof(server_entry_t) * SERVER_LIST_MAX);

    if (!entries)
        return;

    const int count = serverlist_snapshot(list, entries, SERVER_LIST_MAX);
    int servers = 0;
    int humans = 0;
    int placed = 0;

    memset(g_grid, 0, HEATMAP_SIZE * HEATMAP_SIZE);

    for (int i = 0; i < count; ++i)
    {
        const server_entry_t& entry = entries[i];

        if (is_extinction(entry) != aliens)
            continue;

        const int people = entry.clients > entry.bots ? entry.clients - entry.bots : 0;
        float latitude = 0.0f;
        float longitude = 0.0f;

        ++servers;
        humans += people;

        if (geoip_find(entry.address.ip, &latitude, &longitude))
        {
            place(latitude, longitude, 1 + people);
            ++placed;
        }
    }

    pool_free(entries);

    humans += SELF_COUNT;
    g_humans = humans;
    *(uint8_t**)(g_base + heatmapGrid) = g_grid;
    *(uint8_t*)(g_base + heatmapDrawn) = 0;
    g_ready = true;

    if (servers != g_logged_servers || humans != g_logged_humans || placed != g_logged_placed || (int)aliens != g_logged_mode)
    {
        g_logged_mode = (int)aliens;
        g_logged_servers = servers;
        g_logged_humans = humans;
        g_logged_placed = placed;
        printf("[population] %d %s server(s), %d player(s) without bots counting you, %d on the map\n", servers, aliens ? "Extinction" : "MP", humans, placed);
    }
}

void iw6_population_frame()
{
    if (!g_grid)
        return;

    server_list_t* const list = serverlist_find(server_profile(game::IW6));

    if (!list)
        return;

    const uint32_t list_revision = serverlist_revision(list);
    const uint32_t geo_revision = geoip_revision();
    const uint64_t now = sceKernelGetProcessTime();
    const bool aliens = in_extinction();
    const bool mode_changed = (int)aliens != g_mode;

    if (g_ready && *(uint8_t**)(g_base + heatmapGrid) != g_grid)
        *(uint8_t**)(g_base + heatmapGrid) = g_grid;

    if (g_ready && !mode_changed && list_revision == g_list_revision && geo_revision == g_geo_revision)
        return;

    if (g_ready && !mode_changed && now - g_last_build < REBUILD_SPACING_US)
        return;

    g_list_revision = list_revision;
    g_geo_revision = geo_revision;
    g_last_build = now;
    g_mode = (int)aliens;

    rebuild(list, aliens);
}

bool iw6_population_install()
{
    g_base = (uintptr_t)get_base_address();
    g_grid = (uint8_t*)pool_alloc(HEATMAP_SIZE * HEATMAP_SIZE);

    if (!g_grid)
    {
        printf("[population] no memory for the server map, Players Online stays stock\n");
        return false;
    }

    memset(g_grid, 0, HEATMAP_SIZE * HEATMAP_SIZE);

    const bool ready = HOOK(Heatmap_IsReady, g_base + Heatmap_IsReady);
    const bool download = HOOK(Heatmap_StartDownload, g_base + Heatmap_StartDownload);
    const bool count = HOOK(Population_GetCount, g_base + Population_GetCount) && HOOK(Lua_GetTotalPopulation, g_base + Lua_GetTotalPopulation);

    static const uint8_t TIME_SYNCED[] = { 0xB0, 0x01, 0x90, 0x90, 0x90 };
    const bool clock = patch_code(g_base + Heatmap_Draw_timeSyncedCall, TIME_SYNCED, sizeof(TIME_SYNCED));

    if (!clock)
        printf("[population] the map's time check could not be patched, the map only draws after a Demonware time sync\n");

    printf("[population] server map and Players Online from CoD-x's server list (map %s, download block %s, count %s)\n", ready ? "on" : "FAILED", download ? "on" : "FAILED", count ? "on" : "FAILED");

    return ready && download && count;
}
