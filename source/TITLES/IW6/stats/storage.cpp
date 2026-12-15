#include "TITLES/IW6/includes.hpp"

using profile_call_t = int64_t (*)(uint32_t client, uint32_t slot);
using active_slot_t = uint32_t (*)(uint32_t client);

static constexpr size_t VALID_FLAG = 37888;
static constexpr size_t MASTER_FLAG = 122920;
static constexpr uint32_t SLOT_COUNT = 3;
static constexpr uint32_t PLAYER = 0;
static constexpr int ENSURE_ATTEMPTS = 8;
static constexpr int ENSURE_GAP_FRAMES = 120;
static constexpr int AUTOSAVE_FRAMES = 256;
static constexpr int AUTOSAVE_SETTLE = 4;
static constexpr uint32_t IN_GAME_SAVE_FRAMES = 1800;
static uint32_t g_in_game_frames = 0;
static constexpr char IN_GAME_DVAR[] = "cl_ingame";

static uint8_t g_scratch[IW6_PROFILE_SIZE];
static int g_ensure_attempts = 0;
static int g_ensure_wait = 0;
static uint32_t g_frames = 0;
static uint32_t g_last_sample = 0;
static uint32_t g_last_saved = 0;
static int g_since_save = 0;
static bool g_primed = false;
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
        printf("[storage] the stats revert check could not be hooked, stats earned on a server may be LOST after leaving\n");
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

static bool stats_path(const char* leaf, char* out, size_t size)
{
    return iw6_user_file(leaf, out, size);
}

static void mark_valid(uint32_t client)
{
    ((profile_call_t)(base() + iw6_addr::profile::LiveStorage_MarkProfileValid))(client, 0);
}

bool iw6_profile_backup()
{
    char path[256];
    char backup[256];

    if (g_backed_up || !stats_path(IW6_STATS_FILE, path, sizeof(path)) || !stats_path(IW6_STATS_BACKUP, backup, sizeof(backup)) || !file_exists(path))
        return g_backed_up;

    g_backed_up = file_copy(path, backup);

    if (!g_backed_up)
        printf("[storage] could NOT back up %s to %s\n", path, backup);

    return g_backed_up;
}

static bool load(uint32_t client)
{
    char path[256];
    size_t read = 0;

    if (!stats_path(IW6_STATS_FILE, path, sizeof(path)) || !file_read(path, g_scratch, sizeof(g_scratch), &read))
        return false;

    if (read != IW6_PROFILE_SIZE)
    {
        printf("[storage] %s is %zu bytes, a profile is %zu, it is ignored\n", path, read, IW6_PROFILE_SIZE);
        return false;
    }

    const uint32_t stored = *(const uint32_t*)g_scratch;
    const uint32_t computed = body_crc(g_scratch);

    if (stored != computed)
    {
        printf("[storage] %s fails its checksum, it is ignored and the game's defaults are used\n", path);
        return false;
    }

    uint8_t* const block = profile_block(client);

    memcpy(block, g_scratch, IW6_PROFILE_SIZE);
    block[VALID_FLAG] = 1;
    block[MASTER_FLAG] = 1;
    mark_valid(client);

    const bool loaded = iw6_profile_loaded(client);

    printf("[storage] profile restored from %s, the game %s it\n", path, loaded ? "accepted" : "still refused");

    return loaded;
}

static bool profile_save(uint32_t client, bool background)
{
    char path[256];

    if (!iw6_profile_loaded(client) || !stats_path(IW6_STATS_FILE, path, sizeof(path)))
        return false;

    uint8_t* const block = profile_block(client);
    const uint32_t crc = body_crc(block);

    *(uint32_t*)block = crc;

    if (background)
        return file_write_atomic_async(path, block, IW6_PROFILE_SIZE);

    const bool saved = file_write_atomic(path, block, IW6_PROFILE_SIZE);

    if (!saved)
        printf("[storage] the profile could NOT be saved to %s\n", path);

    return saved;
}

bool iw6_profile_save(uint32_t client)
{
    return profile_save(client, false);
}

static bool ensure(uint32_t client)
{
    if (iw6_profile_loaded(client))
        return true;

    uint8_t* const block = profile_block(client);
    const uint32_t active = ((active_slot_t)(base() + iw6_addr::profile::LiveStorage_GetActiveSlot))(client);

    block[VALID_FLAG] = 1;
    block[MASTER_FLAG] = 1;

    if (active > 0 && active < SLOT_COUNT)
        block[IW6_PROFILE_SLOT_STRIDE * active + VALID_FLAG] = 1;

    if (load(client))
    {
        iw6_profile_backup();
        return true;
    }

    block[VALID_FLAG] = 1;
    block[MASTER_FLAG] = 1;
    ((profile_call_t)(base() + iw6_addr::profile::LiveStorage_MakeDefaultProfile))(client, 0);
    mark_valid(client);

    const bool loaded = iw6_profile_loaded(client);

    printf("[storage] no saved profile, the game built a default one (%s)\n", loaded ? "accepted" : "still refused");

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

static void save_in_game()
{
    if (++g_in_game_frames < IN_GAME_SAVE_FRAMES || !iw6_profile_loaded(PLAYER))
        return;

    g_in_game_frames = 0;

    const uint32_t now = block_hash(PLAYER);

    if (now != g_last_saved && profile_save(PLAYER, true))
        g_last_saved = now;
}

static void autosave(bool in_game)
{
    if (in_game)
    {
        save_in_game();
        return;
    }

    g_in_game_frames = 0;

    if (++g_frames % AUTOSAVE_FRAMES || !iw6_profile_loaded(PLAYER))
        return;

    const uint32_t now = block_hash(PLAYER);

    if (!g_primed)
    {
        g_primed = true;
        g_last_sample = now;
        g_last_saved = now;
        return;
    }

    ++g_since_save;

    const bool settled = now == g_last_sample;

    g_last_sample = now;

    if (!settled || now == g_last_saved || g_since_save < AUTOSAVE_SETTLE)
        return;

    if (!iw6_profile_save(PLAYER))
        return;

    g_last_saved = block_hash(PLAYER);
    g_last_sample = g_last_saved;
    g_since_save = 0;
}

void iw6_storage_frame()
{
    if (!iw_console_ready() || !iw6_user_ready())
        return;

    if (!iw6_profile_loaded(PLAYER) && g_ensure_attempts < ENSURE_ATTEMPTS && g_ensure_wait-- <= 0)
    {
        ++g_ensure_attempts;
        g_ensure_wait = ENSURE_GAP_FRAMES;
        ensure(PLAYER);
    }

    const bool in_game = iw_dvar_on(IN_GAME_DVAR, false);

    if (g_was_in_game && !in_game)
        iw6_profile_save(PLAYER);

    g_was_in_game = in_game;
    autosave(in_game);
}
