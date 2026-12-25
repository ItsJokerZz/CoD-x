#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr char ROUNDS_FILE[] = "stats_custom_rounds";
static constexpr char MAP_DVAR[] = "mapname";
static constexpr char ZOMBIES_PREFIX[] = "zm_";
static constexpr int ROUND_MAPS_MAX = 256;
static constexpr int ROUND_MAX = 10000;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;
static constexpr size_t ROUND_MAP_NAME = 64;
static constexpr size_t ROUNDS_FILE_MAX = 64 * 1024;

struct round_best_t
{
    char name[ROUND_MAP_NAME];
    int  round;
};

static round_best_t g_best[ROUND_MAPS_MAX] = {};
static int g_best_count = 0;
static uint32_t g_loaded_user = 0;
static bool g_loaded = false;
static int g_frames = 0;

static round_best_t* find_best(const char* name)
{
    for (int i = 0; i < g_best_count; ++i)
        if (!strcasecmp(g_best[i].name, name))
            return &g_best[i];

    return nullptr;
}

static void load_best(uint32_t user)
{
    g_best_count = 0;
    g_loaded = true;
    g_loaded_user = user;

    char path[256];

    if (!t7_user_file(0, ROUNDS_FILE, path, sizeof(path)))
        return;

    size_t size = 0;
    uint8_t* const data = file_read_all(path, ROUNDS_FILE_MAX, &size);

    if (!data)
        return;

    char* text = (char*)data;
    text[size] = 0;

    for (char* line = strtok(text, "\r\n"); line && g_best_count < ROUND_MAPS_MAX; line = strtok(nullptr, "\r\n"))
    {
        char name[ROUND_MAP_NAME];
        int round = 0;

        if (sscanf(line, "%63s %d", name, &round) != 2 || round <= 0 || round > ROUND_MAX)
            continue;

        round_best_t& entry = g_best[g_best_count++];

        str_copy(entry.name, sizeof(entry.name), name);
        entry.round = round;
    }

    codx_free(data);
}

static void save_best()
{
    char path[256];

    if (!t7_user_file(0, ROUNDS_FILE, path, sizeof(path)))
        return;

    char text[ROUND_MAPS_MAX * (ROUND_MAP_NAME + 16)];
    size_t used = 0;

    for (int i = 0; i < g_best_count && used < sizeof(text); ++i)
    {
        const int wrote = snprintf(text + used, sizeof(text) - used, "%s %d\n", g_best[i].name, g_best[i].round);

        if (wrote <= 0)
            break;

        used += (size_t)wrote;
    }

    if (used > sizeof(text))
        used = sizeof(text);

    if (!file_write_atomic(path, text, used))
        log_warning("rounds", "Couldn't write %s.", path);
}

int t7_rounds_best(const char* map)
{
    if (!map || !*map || !g_loaded)
        return 0;

    const round_best_t* const entry = find_best(map);

    return entry ? entry->round : 0;
}

void t7_rounds_frame()
{
    if (++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    const uint32_t user = t7_user_id(0);

    if (!user)
        return;

    if (!g_loaded || g_loaded_user != user)
        load_best(user);

    if (!t7_cmd::server_running() || t7_cmd::cheated_match())
        return;

    const uintptr_t dvar = t7_dvar_find(MAP_DVAR);
    const char* const map = dvar ? t7_dvar_string(dvar) : nullptr;

    if (!map || strncmp(map, ZOMBIES_PREFIX, sizeof(ZOMBIES_PREFIX) - 1) || strlen(map) >= ROUND_MAP_NAME || !t7_usermaps_known(map))
        return;

    const int32_t round = *(const int32_t*)((uintptr_t)get_base_address() + t7_addr::server::levelRoundsPlayed);

    if (round <= 0 || round > ROUND_MAX)
        return;

    round_best_t* entry = find_best(map);

    if (entry && entry->round >= round)
        return;

    if (!entry)
    {
        if (g_best_count >= ROUND_MAPS_MAX)
            return;

        entry = &g_best[g_best_count++];
        str_copy(entry->name, sizeof(entry->name), map);
        entry->round = 0;
    }

    entry->round = round;
    save_best();
    t7_usermaps_republish();
    log_info("rounds", "New highest round on %s: %d", map, round);
}
