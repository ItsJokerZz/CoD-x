#include "includes.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/game/stats.hpp"
#include "SHARED/game/players.hpp"
#include "SHARED/game/users.hpp"

static constexpr uint32_t ONLINE_SLOT = 0;
static constexpr uint32_t HASH_PRIME = 16777619u;
static constexpr size_t PATH_BUFFER = 256;
static constexpr char STATS_FILE[] = "stats_profile";
static constexpr char STATS_BACKUP[] = "stats_profile.bak";
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr int AUTOSAVE_FRAMES = 256;
static constexpr int AUTOSAVE_SETTLE = 4;
static constexpr uint32_t IN_GAME_SAVE_FRAMES = 1800;
static constexpr uint32_t RETRY_FRAMES = 60;

struct stats_state_t
{
    bool     ready;
    uint32_t owner;
    uint32_t in_game_frames;
    uint32_t last_sample;
    uint32_t last_saved;
    int      since_save;
    bool     primed;
};

static const iw_stats_store_t* g_store = nullptr;
static stats_state_t g_states[IW_CONTROLLERS] = {};
static uint32_t g_frames = 0;
static uint32_t g_next_ensure[IW_CONTROLLERS] = {};
static int g_second = -1;
static bool g_was_in_game = false;

uint32_t iw_stats_hash(uint32_t hash, const uint8_t* data, size_t size)
{
    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ data[i]) * HASH_PRIME;

    return hash;
}

void iw_stats_use(const iw_stats_store_t* store)
{
    g_store = store;
}

static uint32_t main_controller()
{
    return (uint32_t)iw_player_controller(0);
}

static bool ready(uint32_t controller)
{
    return g_states[controller].ready && g_store->loaded(controller);
}

bool iw_stats_ready()
{
    return ready(main_controller());
}

bool iw_stats_needed(uint32_t controller)
{
    if (controller >= (uint32_t)IW_CONTROLLERS)
        return false;

    stats_state_t& state = g_states[controller];

    if (!g_store->loaded(controller))
    {
        state = {};
        return true;
    }

    const uint32_t user = iw_controller_user((int)controller);

    if (!user || (state.ready && state.owner == user) || (!state.ready && controller == main_controller()))
        return false;

    state = {};
    return true;
}

static bool stats_path(uint32_t controller, const char* leaf, char* out, size_t size)
{
    stats_state_t& state = g_states[controller];

    if (!state.owner)
        state.owner = iw_controller_user((int)controller);

    return iw_user_file_of(state.owner, leaf, out, size);
}

static bool usable(const iw_stats_header_t* header, const uint8_t* body, size_t read)
{
    if (read != sizeof(iw_stats_header_t) + g_store->body_size || header->magic != g_store->magic || header->version != g_store->version || header->size != g_store->body_size)
        return false;

    return header->hash == iw_stats_hash(IW_STATS_HASH, body, g_store->body_size) && (!g_store->valid || g_store->valid(body));
}

bool iw_stats_load(uint32_t controller)
{
    char path[PATH_BUFFER];
    size_t read = 0;

    if (!stats_path(controller, STATS_FILE, path, sizeof(path)) || !file_exists(path))
        return false;

    const uint8_t* const body = g_store->file + sizeof(iw_stats_header_t);

    if (!file_read(path, g_store->file, sizeof(iw_stats_header_t) + g_store->body_size, &read) || !usable((const iw_stats_header_t*)g_store->file, body, read))
    {
        log_warning("stats", "%s is damaged and is not used", path);
        return false;
    }

    g_store->restore(controller, body);
    g_states[controller].ready = true;
    log_info("stats", "Stats loaded from %s", path);

    return true;
}

void iw_stats_keep_backup(uint32_t controller)
{
    char path[PATH_BUFFER];
    char backup[PATH_BUFFER];

    if (stats_path(controller, STATS_FILE, path, sizeof(path)) && file_exists(path) && stats_path(controller, STATS_BACKUP, backup, sizeof(backup)) && file_copy(path, backup))
        log_warning("stats", "the old stats are kept as %s", backup);
}

void iw_stats_drop_backup()
{
    char backup[PATH_BUFFER];

    if (stats_path(main_controller(), STATS_BACKUP, backup, sizeof(backup)) && file_exists(backup))
        file_remove(backup);
}

void iw_stats_started_new(uint32_t controller)
{
    const bool main = controller == main_controller();

    if (!main && !g_states[controller].owner)
        return;

    g_states[controller].ready = true;

    if (main || iw_controller_player((int)controller) >= 0)
        log_info("stats", "No saved stats, starting with the default stats");
}

static bool save(uint32_t controller, bool background)
{
    char path[PATH_BUFFER];

    if (!ready(controller) || !stats_path(controller, STATS_FILE, path, sizeof(path)))
        return false;

    const size_t size = sizeof(iw_stats_header_t) + g_store->body_size;
    iw_stats_header_t* const header = (iw_stats_header_t*)g_store->file;
    uint8_t* const body = g_store->file + sizeof(iw_stats_header_t);

    g_store->capture(controller, body);
    header->magic = g_store->magic;
    header->version = g_store->version;
    header->size = (uint32_t)g_store->body_size;
    header->hash = iw_stats_hash(IW_STATS_HASH, body, g_store->body_size);

    const bool saved = background ? file_write_atomic_async(path, g_store->file, size) : file_write_atomic(path, g_store->file, size);

    if (saved)
        g_states[controller].last_saved = g_store->live_hash(controller);
    else if (!background)
        log_warning("stats", "stats could not be saved to %s", path);

    return saved;
}

bool iw_stats_save()
{
    return save(main_controller(), false);
}

void iw_stats_save_now()
{
    const uint32_t controller = main_controller();

    if (ready(controller) && g_store->live_hash(controller) != g_states[controller].last_saved)
        save(controller, false);
}

bool iw_stats_reset_blocked(uint32_t controller, uint32_t slot)
{
    return controller < (uint32_t)IW_CONTROLLERS && g_states[controller].ready && slot == ONLINE_SLOT;
}

static void save_in_game(uint32_t controller)
{
    stats_state_t& state = g_states[controller];

    if (++state.in_game_frames < IN_GAME_SAVE_FRAMES)
        return;

    state.in_game_frames = 0;

    if (g_store->live_hash(controller) != state.last_saved && !save(controller, true))
        state.in_game_frames = IN_GAME_SAVE_FRAMES - RETRY_FRAMES;
}

static void autosave(uint32_t controller, bool in_game)
{
    stats_state_t& state = g_states[controller];

    if (in_game)
    {
        save_in_game(controller);
        return;
    }

    state.in_game_frames = 0;

    if (g_frames % AUTOSAVE_FRAMES)
        return;

    const uint32_t now = g_store->live_hash(controller);

    if (!state.primed)
    {
        state.primed = true;
        state.last_sample = now;
        state.last_saved = now;
        return;
    }

    ++state.since_save;

    const bool settled = now == state.last_sample;

    state.last_sample = now;

    if (settled && now != state.last_saved && state.since_save >= AUTOSAVE_SETTLE && save(controller, false))
        state.since_save = 0;
}

static void ensure_others()
{
    for (int controller = 0; controller < IW_CONTROLLERS; ++controller)
    {
        if ((uint32_t)controller == main_controller() || !iw_controller_ready(controller) || g_frames < g_next_ensure[controller] || !iw_controller_user(controller))
            continue;

        if (ready((uint32_t)controller) && g_states[controller].owner == iw_controller_user(controller))
            continue;

        g_next_ensure[controller] = g_frames + RETRY_FRAMES;
        g_store->ensure((uint32_t)controller);
    }
}

static void second_frame(bool in_game, bool match_ended)
{
    const int second = iw_player_controller(1);

    if (g_second >= 0 && (second != g_second || match_ended))
        save((uint32_t)g_second, false);

    g_second = second;

    if (second >= 0 && ready((uint32_t)second))
        autosave((uint32_t)second, in_game);
}

void iw_stats_frame()
{
    if (!iw_stats_ready())
        return;

    const bool in_game = iw_dvar_on(IN_GAME_DVAR, false);
    const bool match_ended = g_was_in_game && !in_game;

    ++g_frames;

    if (!in_game)
        ensure_others();

    if (match_ended)
        save(main_controller(), false);

    g_was_in_game = in_game;
    autosave(main_controller(), in_game);
    second_frame(in_game, match_ended);
}
