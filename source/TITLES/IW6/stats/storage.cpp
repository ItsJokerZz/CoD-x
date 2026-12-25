#include "TITLES/IW6/includes.hpp"

using profile_call_t = int64_t (*)(uint32_t client, uint32_t slot);
using active_slot_t = uint32_t (*)(uint32_t client);

static constexpr size_t VALID_FLAG = 37888;
static constexpr size_t MASTER_FLAG = 122920;
static constexpr uint32_t SLOT_COUNT = 3;
static constexpr int ENSURE_ATTEMPTS = 8;
static constexpr int ENSURE_GAP_FRAMES = 120;
static constexpr int AUTOSAVE_FRAMES = 256;
static constexpr int AUTOSAVE_SETTLE = 4;
static constexpr uint32_t IN_GAME_SAVE_FRAMES = 1800;
static constexpr uint32_t RETRY_FRAMES = 60;
static constexpr char IN_GAME_DVAR[] = "cl_ingame";

struct profile_state_t
{
    uint32_t owner;
    int      ensure_attempts;
    int      ensure_wait;
    uint32_t in_game_frames;
    uint32_t last_sample;
    uint32_t last_saved;
    int      since_save;
    bool     primed;
};

static uint8_t g_scratch[IW6_PROFILE_SIZE];
static profile_state_t g_states[IW_CONTROLLERS] = {};
static uint32_t g_frames = 0;
static int g_second = -1;
static bool g_was_in_game = false;
static bool g_backed_up = false;
static void* LiveStorage_CompareStatsVsStableBuffer_s = nullptr;

static void LiveStorage_CompareStatsVsStableBuffer_d(uint32_t)
{
}

void iw6_storage_install()
{
    const bool hooked = HOOK(LiveStorage_CompareStatsVsStableBuffer, (uintptr_t)get_base_address() + iw6_addr::profile::LiveStorage_CompareStatsVsStableBuffer);

    if (!hooked)
        log_warning("stats", "stats earned on a server may be lost when you leave it");
}

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static uint8_t* profile_block(uint32_t client)
{
    return (uint8_t*)(base() + iw6_addr::profile::profileBuffers + IW6_PROFILE_SIZE * (uintptr_t)client);
}

bool iw6_profile_loaded(uint32_t client)
{
    const uint8_t* const block = profile_block(client);

    return block[VALID_FLAG] && block[MASTER_FLAG];
}

uint8_t* iw6_profile_body(uint32_t client)
{
    return iw6_profile_loaded(client) ? profile_block(client) : nullptr;
}

static uint32_t body_crc(const uint8_t* body)
{
    const uint32_t* const table = (const uint32_t*)(base() + iw6_addr::profile::crc32Table);
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t i = sizeof(uint32_t); i < IW6_PROFILE_BODY; ++i)
        crc = table[(uint8_t)(body[i] ^ crc)] ^ (crc >> 8);

    return ~crc;
}

static uint32_t main_controller()
{
    return (uint32_t)iw_player_controller(0);
}

static bool stats_path(uint32_t client, const char* leaf, char* out, size_t size)
{
    const uint32_t owner = g_states[client].owner;

    return owner ? iw_user_file_of(owner, leaf, out, size) : client == main_controller() && iw_user_file(leaf, out, size);
}

static void mark_valid(uint32_t client)
{
    ((profile_call_t)(base() + iw6_addr::profile::LiveStorage_MarkProfileValid))(client, 0);
}

bool iw6_profile_backup()
{
    char path[256];
    char backup[256];
    const uint32_t client = main_controller();

    if (g_backed_up || !stats_path(client, IW6_STATS_FILE, path, sizeof(path)) || !stats_path(client, IW6_STATS_BACKUP, backup, sizeof(backup)) || !file_exists(path))
        return g_backed_up;

    g_backed_up = file_copy(path, backup);

    if (!g_backed_up)
        log_warning("stats", "%s could not be backed up", path);

    return g_backed_up;
}

static bool load(uint32_t client)
{
    char path[256];
    size_t read = 0;

    if (!stats_path(client, IW6_STATS_FILE, path, sizeof(path)) || !file_read(path, g_scratch, sizeof(g_scratch), &read))
        return false;

    if (read != IW6_PROFILE_SIZE)
    {
        log_warning("stats", "%s has the wrong size, it is not used", path);
        return false;
    }

    const uint32_t stored = *(const uint32_t*)g_scratch;
    const uint32_t computed = body_crc(g_scratch);

    if (stored != computed)
    {
        log_warning("stats", "%s is damaged, it is not used", path);
        return false;
    }

    uint8_t* const block = profile_block(client);

    memcpy(block, g_scratch, IW6_PROFILE_SIZE);
    block[VALID_FLAG] = 1;
    block[MASTER_FLAG] = 1;
    mark_valid(client);

    const bool loaded = iw6_profile_loaded(client);

    if (loaded)
        log_info("stats", "Stats loaded from %s", path);
    else
        log_warning("stats", "the game did not accept the stats in %s", path);

    return loaded;
}

static bool profile_save(uint32_t client, bool background)
{
    char path[256];

    if (!iw6_profile_loaded(client) || !stats_path(client, IW6_STATS_FILE, path, sizeof(path)))
        return false;

    uint8_t* const block = profile_block(client);
    const uint32_t crc = body_crc(block);

    *(uint32_t*)block = crc;

    if (background)
        return file_write_atomic_async(path, block, IW6_PROFILE_SIZE);

    const bool saved = file_write_atomic(path, block, IW6_PROFILE_SIZE);

    if (!saved)
        log_warning("stats", "your stats could not be saved to %s", path);

    return saved;
}

bool iw6_profile_save(uint32_t client)
{
    return profile_save(client, false);
}

static bool ensure(uint32_t client)
{
    const bool main = client == main_controller();

    uint8_t* const block = profile_block(client);
    const uint32_t active = ((active_slot_t)(base() + iw6_addr::profile::LiveStorage_GetActiveSlot))(client);

    block[VALID_FLAG] = 1;
    block[MASTER_FLAG] = 1;

    if (active > 0 && active < SLOT_COUNT)
        block[IW6_PROFILE_SLOT_STRIDE * active + VALID_FLAG] = 1;

    if (load(client))
    {
        if (main)
            iw6_profile_backup();

        return true;
    }

    block[VALID_FLAG] = 1;
    block[MASTER_FLAG] = 1;
    ((profile_call_t)(base() + iw6_addr::profile::LiveStorage_MakeDefaultProfile))(client, 0);
    mark_valid(client);

    const bool loaded = iw6_profile_loaded(client);

    if (loaded && (main || iw_controller_player((int)client) >= 0))
        log_info("stats", "No saved stats, starting with the default stats");
    else if (!loaded)
        log_warning("stats", "the default stats could not be made");

    return loaded;
}

static uint32_t block_hash(uint32_t client)
{
    const uint8_t* const block = profile_block(client);
    uint32_t hash = 2166136261u;

    for (size_t i = 0; i < IW6_PROFILE_SIZE; ++i)
        hash = (hash ^ block[i]) * 16777619u;

    return hash;
}

static void save_in_game(uint32_t client)
{
    profile_state_t& state = g_states[client];

    if (++state.in_game_frames < IN_GAME_SAVE_FRAMES || !iw6_profile_loaded(client))
        return;

    state.in_game_frames = 0;

    const uint32_t now = block_hash(client);

    if (now == state.last_saved)
        return;

    if (profile_save(client, true))
        state.last_saved = now;
    else
        state.in_game_frames = IN_GAME_SAVE_FRAMES - RETRY_FRAMES;
}

static void autosave(uint32_t client, bool in_game)
{
    profile_state_t& state = g_states[client];

    if (in_game)
    {
        save_in_game(client);
        return;
    }

    state.in_game_frames = 0;

    if (g_frames % AUTOSAVE_FRAMES || !iw6_profile_loaded(client))
        return;

    const uint32_t now = block_hash(client);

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

    if (!settled || now == state.last_saved || state.since_save < AUTOSAVE_SETTLE)
        return;

    if (!iw6_profile_save(client))
        return;

    state.last_saved = block_hash(client);
    state.last_sample = state.last_saved;
    state.since_save = 0;
}

static void ensure_frame(uint32_t client)
{
    profile_state_t& state = g_states[client];

    if (state.ensure_attempts >= ENSURE_ATTEMPTS || state.ensure_wait-- > 0)
        return;

    ++state.ensure_attempts;
    state.ensure_wait = ENSURE_GAP_FRAMES;
    ensure(client);
}

static void ensure_others()
{
    for (int controller = 0; controller < IW_CONTROLLERS; ++controller)
    {
        const uint32_t client = (uint32_t)controller;

        if (client == main_controller() || !iw_controller_ready(controller))
            continue;

        const uint32_t user = iw_controller_user(controller);

        if (!user)
            continue;

        const bool someone_else = g_states[client].owner != user;

        if (someone_else)
        {
            g_states[client] = {};
            g_states[client].owner = user;
        }

        if (someone_else || !iw6_profile_loaded(client))
            ensure_frame(client);
    }
}

static void second_frame(bool in_game, bool match_ended)
{
    const int second = iw_player_controller(1);

    if (g_second >= 0 && g_states[g_second].owner && (second != g_second || match_ended))
        iw6_profile_save((uint32_t)g_second);

    g_second = second;

    if (second >= 0 && g_states[second].owner)
        autosave((uint32_t)second, in_game);
}

void iw6_storage_frame()
{
    if (!iw_console_ready() || !iw_user_ready())
        return;

    const uint32_t client = main_controller();

    if (!iw6_profile_loaded(client))
        ensure_frame(client);

    const bool in_game = iw_dvar_on(IN_GAME_DVAR, false);
    const bool match_ended = g_was_in_game && !in_game;

    ++g_frames;

    if (!in_game)
        ensure_others();

    if (match_ended)
        iw6_profile_save(client);

    g_was_in_game = in_game;
    autosave(client, in_game);
    second_frame(in_game, match_ended);
}
