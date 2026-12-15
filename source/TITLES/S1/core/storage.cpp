#include "TITLES/S1/includes.hpp"

using stats_slot_t = void (*)(uint32_t controller, uint32_t slot);

struct stats_region_t
{
    size_t offset;
    size_t size;
};

struct stats_header_t
{
    uint32_t magic;
    uint32_t version;
    uint32_t size;
    uint32_t hash;
};

static constexpr size_t STATS_CONTROLLER = 270456;
static constexpr size_t STATS_SLOT = 40972;
static constexpr size_t STATS_VALID = 40965;
static constexpr size_t STATS_MIRROR = 122928;
static constexpr size_t STATS_EXTENDED = 245856;
static constexpr size_t STATS_EXTENDED_SIZE = 12288;
static constexpr size_t STATS_EXTENDED_PRESENT = 0x3F060;
static constexpr uint32_t ONLINE_SLOT = 0;
static constexpr uint32_t CONTROLLERS = 4;
static constexpr uint32_t PLAYER = 0;
static constexpr size_t SLOT_STATE_STRIDE = 20;
static constexpr size_t SLOT_OVERRIDE_ACTIVE = 8;

static constexpr stats_region_t REGIONS[] = {
    { 0, STATS_SLOT },
    { STATS_MIRROR, STATS_SLOT },
    { STATS_EXTENDED, STATS_EXTENDED_SIZE },
};

static constexpr size_t BODY_SIZE = STATS_SLOT * 2 + STATS_EXTENDED_SIZE;
static constexpr uint32_t FILE_MAGIC = 0x54533153;
static constexpr uint32_t FILE_VERSION = 1;
static constexpr size_t PATH_BUFFER = 256;
static constexpr char STATS_FILE[] = "stats_profile";
static constexpr char STATS_BACKUP[] = "stats_profile.bak";
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr int AUTOSAVE_FRAMES = 256;
static constexpr int AUTOSAVE_SETTLE = 4;
static constexpr uint32_t IN_GAME_SAVE_FRAMES = 1800;
static uint32_t g_in_game_frames = 0;

static uint8_t g_file[sizeof(stats_header_t) + BODY_SIZE];
static bool g_ready = false;
static uint32_t g_frames = 0;
static uint32_t g_last_sample = 0;
static uint32_t g_last_saved = 0;
static int g_since_save = 0;
static bool g_primed = false;
static bool g_was_in_game = false;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static uint8_t* controller_block(uint32_t controller)
{
    return (uint8_t*)(base() + s1_addr::stats::playerStats + STATS_CONTROLLER * controller);
}

static bool slot_loaded(uint32_t controller)
{
    return controller_block(controller)[STATS_SLOT * ONLINE_SLOT + STATS_VALID] != 0;
}

uint32_t s1_user_id()
{
    SceUserServiceUserId user = 0;

    if (sceUserServiceGetInitialUser(&user) >= 0 && user > 0)
        return (uint32_t)user;

    SceUserServiceLoginUserIdList list;

    memset(&list, 0, sizeof(list));

    if (sceUserServiceGetLoginUserIdList(&list) < 0)
        return 0;

    for (int i = 0; i < SCE_USER_SERVICE_MAX_LOGIN_USERS; ++i)
        if (list.userId[i] > 0)
            return (uint32_t)list.userId[i];

    return 0;
}

bool s1_user_ready()
{
    return s1_user_id() != 0;
}

bool s1_user_file(const char* leaf, char* out, size_t size)
{
    char folder[PATH_BUFFER];

    return leaf && data_user_folder(s1_user_id(), folder, sizeof(folder)) && data_user_sorted(folder, leaf, out, size);
}

static bool stats_path(char* out, size_t size)
{
    return s1_user_file(STATS_FILE, out, size);
}

static uint32_t hash_bytes(const uint8_t* data, size_t size)
{
    uint32_t hash = 2166136261u;

    for (size_t i = 0; i < size; ++i)
        hash = (hash ^ data[i]) * 16777619u;

    return hash;
}

static uint32_t live_hash(uint32_t controller)
{
    const uint8_t* const block = controller_block(controller);
    uint32_t hash = 2166136261u;

    for (const stats_region_t& region : REGIONS)
        for (size_t i = 0; i < region.size; ++i)
            hash = (hash ^ block[region.offset + i]) * 16777619u;

    return hash;
}

static void mark_loaded(uint32_t controller)
{
    ((stats_slot_t)(base() + s1_addr::stats::LiveStats_MarkLoaded))(controller, ONLINE_SLOT);
    controller_block(controller)[STATS_EXTENDED_PRESENT] = 1;
}

static bool load(uint32_t controller)
{
    char path[PATH_BUFFER];
    size_t read = 0;

    if (!stats_path(path, sizeof(path)))
    {
        printf("[storage] no stats path for user %08x, the game's defaults are used\n", s1_user_id());
        return false;
    }

    if (!file_exists(path))
    {
        printf("[storage] %s does not exist yet\n", path);
        return false;
    }

    if (!file_read(path, g_file, sizeof(g_file), &read))
    {
        printf("[storage] %s could not be read (%zu bytes read)\n", path, read);
        return false;
    }

    const stats_header_t* const header = (const stats_header_t*)g_file;
    const uint8_t* const body = g_file + sizeof(stats_header_t);

    if (read != sizeof(g_file) || header->magic != FILE_MAGIC || header->version != FILE_VERSION || header->size != BODY_SIZE || header->hash != hash_bytes(body, BODY_SIZE))
    {
        printf("[storage] %s is not a CoD-x AW stats file (%zu bytes), it is ignored and the game's defaults are used\n", path, read);
        return false;
    }

    uint8_t* const block = controller_block(controller);
    size_t at = 0;

    for (const stats_region_t& region : REGIONS)
    {
        memcpy(block + region.offset, body + at, region.size);
        at += region.size;
    }

    mark_loaded(controller);
    printf("[storage] stats restored from %s\n", path);

    return true;
}

static bool save(uint32_t controller, bool background = false)
{
    char path[PATH_BUFFER];

    if (!slot_loaded(controller) || !stats_path(path, sizeof(path)))
        return false;

    const uint8_t* const block = controller_block(controller);
    stats_header_t* const header = (stats_header_t*)g_file;
    uint8_t* const body = g_file + sizeof(stats_header_t);
    size_t at = 0;

    for (const stats_region_t& region : REGIONS)
    {
        memcpy(body + at, block + region.offset, region.size);
        at += region.size;
    }

    header->magic = FILE_MAGIC;
    header->version = FILE_VERSION;
    header->size = BODY_SIZE;
    header->hash = hash_bytes(body, BODY_SIZE);

    if (background)
        return file_write_atomic_async(path, g_file, sizeof(g_file));

    const bool saved = file_write_atomic(path, g_file, sizeof(g_file));

    if (!saved)
        printf("[storage] stats could not be saved to %s\n", path);

    return saved;
}

void s1_stats_ensure(uint32_t controller)
{
    if (controller >= CONTROLLERS || slot_loaded(controller))
        return;

    mark_loaded(controller);

    if (controller == PLAYER && load(controller))
    {
        g_ready = true;
        return;
    }

    char path[PATH_BUFFER];
    char backup[PATH_BUFFER];

    if (controller == PLAYER && stats_path(path, sizeof(path)) && file_exists(path) && s1_user_file(STATS_BACKUP, backup, sizeof(backup)) && file_copy(path, backup))
        printf("[storage] %s could not be loaded, it is kept as %s before the defaults replace it\n", path, backup);

    ((stats_slot_t)(base() + s1_addr::stats::LiveStats_ResetToDefault))(controller, ONLINE_SLOT);
    mark_loaded(controller);

    if (controller == PLAYER)
    {
        g_ready = true;
        printf("[storage] no saved stats, Play Online starts from the game's default stats\n");
    }
}

static void save_in_game()
{
    if (++g_in_game_frames < IN_GAME_SAVE_FRAMES)
        return;

    g_in_game_frames = 0;

    const uint32_t now = live_hash(PLAYER);

    if (now != g_last_saved && save(PLAYER, true))
        g_last_saved = now;
}

static void autosave(bool in_game)
{
    ++g_frames;

    if (in_game)
    {
        save_in_game();
        return;
    }

    g_in_game_frames = 0;

    if (g_frames % AUTOSAVE_FRAMES)
        return;

    const uint32_t now = live_hash(PLAYER);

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

    if (!settled || now == g_last_saved || g_since_save < AUTOSAVE_SETTLE || !save(PLAYER))
        return;

    g_last_saved = now;
    g_since_save = 0;
}

void s1_storage_save_now()
{
    if (!g_ready || !slot_loaded(PLAYER))
        return;

    const uint32_t now = live_hash(PLAYER);

    if (now != g_last_saved && save(PLAYER))
        g_last_saved = now;
}

using active_slot_t = uint32_t (*)(uint32_t controller);

static void* LiveStorage_GetActiveStatsSlot_s = nullptr;
static void* LiveStats_ResetToDefault_s = nullptr;
static uint32_t g_resets_blocked = 0;

static bool slot_overridden(uint32_t controller)
{
    return ((const uint8_t*)(base() + s1_addr::stats::liveStorage_statsSlot))[SLOT_STATE_STRIDE * controller + SLOT_OVERRIDE_ACTIVE] != 0;
}

static void LiveStats_ResetToDefault_d(uint32_t controller, uint32_t slot)
{
    if (g_ready && controller == PLAYER && slot == ONLINE_SLOT)
    {
        if (++g_resets_blocked == 1)
            printf("[storage] the game tried to reset the saved stats to defaults, CoD-x kept them\n");

        return;
    }

    ((stats_slot_t)LiveStats_ResetToDefault_s)(controller, slot);
}

static uint32_t LiveStorage_GetActiveStatsSlot_d(uint32_t controller)
{
    const uint32_t slot = ((active_slot_t)LiveStorage_GetActiveStatsSlot_s)(controller);

    if (slot == ONLINE_SLOT || controller >= CONTROLLERS || !slot_loaded(controller))
        return slot;

    if (slot_overridden(controller))
        return slot;

    return ONLINE_SLOT;
}

bool s1_storage_install()
{
    const bool hooked = HOOK(LiveStorage_GetActiveStatsSlot, base() + s1_addr::stats::LiveStorage_GetActiveStatsSlot);
    const bool guarded = HOOK(LiveStats_ResetToDefault, base() + s1_addr::stats::LiveStats_ResetToDefault);

    if (!guarded)
        printf("[storage] game stat resets are NOT blocked, the saved stats can be wiped\n");

    if (!hooked)
        printf("[storage] matches may earn into stats CoD-x does NOT save\n");

    return hooked;
}

void s1_storage_frame()
{
    if (!g_ready || !slot_loaded(PLAYER))
        return;

    const bool in_game = iw_dvar_on(IN_GAME_DVAR, false);

    if (g_was_in_game && !in_game && save(PLAYER))
        g_last_saved = live_hash(PLAYER);

    g_was_in_game = in_game;
    autosave(in_game);
}
