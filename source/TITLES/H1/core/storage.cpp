#include "TITLES/H1/includes.hpp"

using stats_slot_t = void (*)(uint32_t controller, uint32_t slot);
using stats_group_t = void (*)(uint32_t controller, uint32_t group, uint32_t slot);

struct stats_header_t
{
    uint32_t magic;
    uint32_t version;
    uint32_t size;
    uint32_t hash;
};

static constexpr size_t STATS_CONTROLLER = 113800;
static constexpr size_t STATS_SLOT = 37948;
static constexpr size_t STATS_DATA = 37888;
static constexpr size_t STATS_VALID = 37894;
static constexpr uint32_t SLOTS = 3;
static constexpr uint32_t ONLINE_SLOT = 0;
static constexpr uint32_t CONTROLLERS = 4;
static constexpr uint32_t PLAYER = 0;
static constexpr uint32_t DATA_GROUPS = 6;
static constexpr size_t GROUP_STRIDE = 56;
static constexpr size_t GROUP_OFFSET = 36;
static constexpr size_t GROUP_SIZE = 40;
static constexpr size_t GROUP_CHECKSUM = 4;
static constexpr size_t GROUP_KEYS = 37900;
static constexpr size_t GROUP_KEY_STRIDE = 8;
static constexpr uint32_t CRC_POLY = 0xEDB88320u;

static constexpr size_t BODY_SIZE = STATS_DATA * SLOTS;
static constexpr uint32_t FILE_MAGIC = 0x54533148;
static constexpr uint32_t FILE_VERSION = 3;
static constexpr size_t PATH_BUFFER = 256;
static constexpr char STATS_FILE[] = "stats_profile";
static constexpr char STATS_BACKUP[] = "stats_profile.bak";
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr int AUTOSAVE_FRAMES = 256;
static constexpr int AUTOSAVE_SETTLE = 4;
static constexpr uint32_t IN_GAME_SAVE_FRAMES = 1800;

static uint8_t g_file[sizeof(stats_header_t) + BODY_SIZE];
static bool g_ready = false;
static uint32_t g_frames = 0;
static uint32_t g_in_game_frames = 0;
static uint32_t g_last_sample = 0;
static uint32_t g_last_saved = 0;
static int g_since_save = 0;
static bool g_primed = false;
static bool g_was_in_game = false;
static void* LiveStats_ResetToDefault_s = nullptr;
static void* LiveStorage_ReadStatsFromSaveData_s = nullptr;
static void* LiveStorage_WriteStatsToSaveData_s = nullptr;
static uint32_t g_save_data_blocked = 0;
static uint32_t g_resets_blocked = 0;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static uint8_t* slot_block(uint32_t controller, uint32_t slot)
{
    return (uint8_t*)(base() + h1_addr::stats::playerStats + STATS_CONTROLLER * controller + STATS_SLOT * slot);
}

static bool slot_loaded(uint32_t controller, uint32_t slot)
{
    return slot_block(controller, slot)[STATS_VALID] != 0;
}

uint32_t h1_user_id()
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

bool h1_user_ready()
{
    return h1_user_id() != 0;
}

bool h1_user_file(const char* leaf, char* out, size_t size)
{
    char folder[PATH_BUFFER];

    return leaf && data_user_folder(h1_user_id(), folder, sizeof(folder)) && data_user_sorted(folder, leaf, out, size);
}

static bool stats_path(char* out, size_t size)
{
    return h1_user_file(STATS_FILE, out, size);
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
    uint32_t hash = 2166136261u;

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
    {
        const uint8_t* const block = slot_block(controller, slot);

        for (size_t i = 0; i < STATS_DATA; ++i)
            hash = (hash ^ block[i]) * 16777619u;
    }

    return hash;
}

static uint32_t crc32(const uint8_t* data, size_t size)
{
    uint32_t crc = 0xFFFFFFFFu;

    for (size_t i = 0; i < size; ++i)
    {
        crc ^= data[i];

        for (int bit = 0; bit < 8; ++bit)
            crc = crc & 1 ? (crc >> 1) ^ CRC_POLY : crc >> 1;
    }

    return ~crc;
}

static void seal_groups(uint32_t controller, uint32_t slot)
{
    const uint8_t* const groups = (const uint8_t*)(base() + h1_addr::stats::persistentDataGroups);
    uint8_t* const block = slot_block(controller, slot);

    for (uint32_t group = 0; group < DATA_GROUPS; ++group)
    {
        const uint32_t offset = *(const uint32_t*)(groups + GROUP_STRIDE * group + GROUP_OFFSET);
        const uint32_t size = *(const uint32_t*)(groups + GROUP_STRIDE * group + GROUP_SIZE);

        if (size <= GROUP_CHECKSUM || offset + size > STATS_DATA)
            continue;

        const uint32_t crc = crc32(block + offset + GROUP_CHECKSUM, size - GROUP_CHECKSUM);

        memcpy(block + offset, &crc, sizeof(crc));
    }
}

static bool groups_sealed(const uint8_t* block)
{
    const uint8_t* const groups = (const uint8_t*)(base() + h1_addr::stats::persistentDataGroups);

    for (uint32_t group = 0; group < DATA_GROUPS; ++group)
    {
        const uint32_t offset = *(const uint32_t*)(groups + GROUP_STRIDE * group + GROUP_OFFSET);
        const uint32_t size = *(const uint32_t*)(groups + GROUP_STRIDE * group + GROUP_SIZE);

        if (size <= GROUP_CHECKSUM || offset + size > STATS_DATA)
            continue;

        uint32_t stored = 0;

        memcpy(&stored, block + offset, sizeof(stored));

        if (stored != crc32(block + offset + GROUP_CHECKSUM, size - GROUP_CHECKSUM))
            return false;
    }

    return true;
}

static void mark_loaded(uint32_t controller, uint32_t slot)
{
    slot_block(controller, slot)[STATS_VALID] = 1;
    ((stats_slot_t)(base() + h1_addr::stats::LiveStats_MarkLoaded))(controller, slot);
}

static bool group_encrypted(uint32_t controller, uint32_t slot, uint32_t group)
{
    return slot_block(controller, slot)[GROUP_KEYS + GROUP_KEY_STRIDE * group] != 0;
}

static void copy_plain(uint32_t controller, uint32_t slot, uint8_t* out)
{
    bool encrypted[DATA_GROUPS];

    for (uint32_t group = 0; group < DATA_GROUPS; ++group)
    {
        encrypted[group] = group_encrypted(controller, slot, group);

        if (encrypted[group])
            ((stats_slot_t)(base() + h1_addr::stats::LiveStorage_DecryptPersistentData))(controller, slot);
    }

    seal_groups(controller, slot);
    memcpy(out, slot_block(controller, slot), STATS_DATA);

    for (uint32_t group = 0; group < DATA_GROUPS; ++group)
        if (encrypted[group])
            ((stats_group_t)(base() + h1_addr::stats::LiveStorage_EncryptPersistentData))(controller, group, slot);
}

static bool load(uint32_t controller)
{
    char path[PATH_BUFFER];
    size_t read = 0;

    if (!stats_path(path, sizeof(path)))
    {
        printf("[storage] no stats path for user %08x, the game's defaults are used\n", h1_user_id());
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
        printf("[storage] %s is not a CoD-x MWR stats file (%zu bytes), it is ignored and the game's defaults are used\n", path, read);
        return false;
    }

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        if (!groups_sealed(body + STATS_DATA * slot))
        {
            printf("[storage] %s fails the game's checksums, it is ignored and the game's defaults are used\n", path);
            return false;
        }

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
    {
        memcpy(slot_block(controller, slot), body + STATS_DATA * slot, STATS_DATA);
        mark_loaded(controller, slot);
    }

    printf("[storage] stats restored from %s\n", path);

    return true;
}

static bool save(uint32_t controller, bool background = false)
{
    char path[PATH_BUFFER];

    if (!slot_loaded(controller, ONLINE_SLOT) || !stats_path(path, sizeof(path)))
        return false;

    stats_header_t* const header = (stats_header_t*)g_file;
    uint8_t* const body = g_file + sizeof(stats_header_t);

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        copy_plain(controller, slot, body + STATS_DATA * slot);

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

static void reset_slot(uint32_t controller, uint32_t slot)
{
    memset(slot_block(controller, slot), 0, STATS_SLOT);
    slot_block(controller, slot)[STATS_VALID] = 1;
    ((stats_slot_t)(LiveStats_ResetToDefault_s ? LiveStats_ResetToDefault_s : (void*)(base() + h1_addr::stats::LiveStats_ResetToDefault)))(controller, slot);
    seal_groups(controller, slot);
    mark_loaded(controller, slot);
}

void h1_stats_ensure(uint32_t controller)
{
    if (controller >= CONTROLLERS || slot_loaded(controller, ONLINE_SLOT))
        return;

    if (controller == PLAYER && load(controller))
    {
        g_ready = true;
        return;
    }

    char path[PATH_BUFFER];
    char backup[PATH_BUFFER];

    if (controller == PLAYER && stats_path(path, sizeof(path)) && file_exists(path) && h1_user_file(STATS_BACKUP, backup, sizeof(backup)) && file_copy(path, backup))
        printf("[storage] %s could not be loaded, it is kept as %s before the defaults replace it\n", path, backup);

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        if (!slot_loaded(controller, slot))
            reset_slot(controller, slot);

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
        g_last_saved = live_hash(PLAYER);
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
        g_last_saved = live_hash(PLAYER);
        return;
    }

    ++g_since_save;

    const bool settled = now == g_last_sample;

    g_last_sample = now;

    if (!settled || now == g_last_saved || g_since_save < AUTOSAVE_SETTLE || !save(PLAYER))
        return;

    g_last_saved = live_hash(PLAYER);
    g_since_save = 0;
}

void h1_storage_save_now()
{
    if (!g_ready || !slot_loaded(PLAYER, ONLINE_SLOT))
        return;

    const uint32_t now = live_hash(PLAYER);

    if (now != g_last_saved && save(PLAYER))
        g_last_saved = live_hash(PLAYER);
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

bool h1_storage_fresh_start()
{
    char backup[PATH_BUFFER];

    if (!g_ready || !slot_loaded(PLAYER, ONLINE_SLOT))
        return false;

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        reset_slot(PLAYER, slot);

    if (h1_user_file(STATS_BACKUP, backup, sizeof(backup)) && file_exists(backup))
        file_remove(backup);

    const bool saved = save(PLAYER);

    if (saved)
        g_last_saved = live_hash(PLAYER);

    printf("[storage] fresh start: %s\n", saved ? "stats reset to the game's defaults and saved" : "stats reset to the game's defaults, the save failed");

    return saved;
}

static uint64_t LiveStorage_ReadStatsFromSaveData_d(uint32_t controller)
{
    if (++g_save_data_blocked == 1)
        printf("[storage] the game tried to load stats from its own save data, CoD-x's stats file is used instead\n");

    return 0;
}

static uint64_t LiveStorage_WriteStatsToSaveData_d(uint32_t controller)
{
    if (++g_save_data_blocked == 1)
        printf("[storage] the game tried to write stats to its own save data, CoD-x's stats file is used instead\n");

    return 0;
}

bool h1_storage_install()
{
    if (!HOOK(LiveStorage_ReadStatsFromSaveData, base() + h1_addr::stats::LiveStorage_ReadStatsFromSaveData) || !HOOK(LiveStorage_WriteStatsToSaveData, base() + h1_addr::stats::LiveStorage_WriteStatsToSaveData))
        printf("[storage] the game's own stats save data is NOT blocked, it can override CoD-x's stats\n");

    const bool guarded = HOOK(LiveStats_ResetToDefault, base() + h1_addr::stats::LiveStats_ResetToDefault);

    if (!guarded)
        printf("[storage] game stat resets are NOT blocked, the saved stats can be wiped\n");

    return guarded;
}

bool h1_stats_ready()
{
    return g_ready && slot_loaded(PLAYER, ONLINE_SLOT);
}

void h1_storage_frame()
{
    if (!g_ready || !slot_loaded(PLAYER, ONLINE_SLOT))
        return;

    const bool in_game = iw_dvar_on(IN_GAME_DVAR, false);

    if (g_was_in_game && !in_game && save(PLAYER))
        g_last_saved = live_hash(PLAYER);

    g_was_in_game = in_game;
    autosave(in_game);
}
