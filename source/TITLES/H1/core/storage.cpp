#include "TITLES/H1/includes.hpp"

using stats_slot_t = void (*)(uint32_t controller, uint32_t slot);
using stats_group_t = void (*)(uint32_t controller, uint32_t group, uint32_t slot);

static constexpr size_t STATS_CONTROLLER = 113800;
static constexpr size_t STATS_SLOT = 37948;
static constexpr size_t STATS_DATA = 37888;
static constexpr size_t STATS_VALID = 37894;
static constexpr uint32_t SLOTS = 3;
static constexpr uint32_t ONLINE_SLOT = 0;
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

static uint8_t g_file[sizeof(iw_stats_header_t) + BODY_SIZE];
static void* LiveStats_ResetToDefault_s = nullptr;
static void* LiveStorage_ReadStatsFromSaveData_s = nullptr;
static void* LiveStorage_WriteStatsToSaveData_s = nullptr;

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

static bool controller_loaded(uint32_t controller)
{
    return slot_loaded(controller, ONLINE_SLOT);
}

static uint32_t live_hash(uint32_t controller)
{
    uint32_t hash = IW_STATS_HASH;

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        hash = iw_stats_hash(hash, slot_block(controller, slot), STATS_DATA);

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

static bool body_sealed(const uint8_t* body)
{
    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        if (!groups_sealed(body + STATS_DATA * slot))
            return false;

    return true;
}

static void restore(uint32_t controller, const uint8_t* body)
{
    for (uint32_t slot = 0; slot < SLOTS; ++slot)
    {
        if (slot_loaded(controller, slot))
            memset(slot_block(controller, slot), 0, STATS_SLOT);

        memcpy(slot_block(controller, slot), body + STATS_DATA * slot, STATS_DATA);
        mark_loaded(controller, slot);
    }
}

static void capture(uint32_t controller, uint8_t* body)
{
    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        copy_plain(controller, slot, body + STATS_DATA * slot);
}

static const iw_stats_store_t STORE = { FILE_MAGIC, FILE_VERSION, g_file, BODY_SIZE, live_hash, controller_loaded, body_sealed, restore, capture, h1_stats_ensure };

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
    if (!iw_stats_needed(controller))
        return;

    const bool someone_else = controller_loaded(controller);

    if (iw_stats_load(controller))
        return;

    iw_stats_keep_backup(controller);

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        if (someone_else || !slot_loaded(controller, slot))
            reset_slot(controller, slot);

    iw_stats_started_new(controller);
}

static void LiveStats_ResetToDefault_d(uint32_t controller, uint32_t slot)
{
    if (!iw_stats_reset_blocked(controller, slot))
        ((stats_slot_t)LiveStats_ResetToDefault_s)(controller, slot);
}

bool h1_storage_fresh_start()
{
    if (!iw_stats_ready())
        return false;

    for (uint32_t slot = 0; slot < SLOTS; ++slot)
        reset_slot((uint32_t)iw_player_controller(0), slot);

    iw_stats_drop_backup();
    iw_clan_set(0, "");

    const bool saved = iw_stats_save();

    if (saved)
        log_info("stats", "Fresh start, stats reset to the default stats");

    return saved;
}

static uint64_t LiveStorage_ReadStatsFromSaveData_d(uint32_t)
{
    return 0;
}

static uint64_t LiveStorage_WriteStatsToSaveData_d(uint32_t)
{
    return 0;
}

bool h1_storage_install()
{
    iw_stats_use(&STORE);

    if (!HOOK(LiveStorage_ReadStatsFromSaveData, base() + h1_addr::stats::LiveStorage_ReadStatsFromSaveData) || !HOOK(LiveStorage_WriteStatsToSaveData, base() + h1_addr::stats::LiveStorage_WriteStatsToSaveData))
        log_warning("stats", "the game's own save data can replace the saved stats");

    const bool guarded = HOOK(LiveStats_ResetToDefault, base() + h1_addr::stats::LiveStats_ResetToDefault);

    if (!guarded)
        log_warning("stats", "the game can reset the saved stats");

    return guarded;
}
