#include "TITLES/S1/includes.hpp"

using stats_slot_t = void (*)(uint32_t controller, uint32_t slot);
using active_slot_t = uint32_t (*)(uint32_t controller);

struct stats_region_t
{
    size_t offset;
    size_t size;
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

static uint8_t g_file[sizeof(iw_stats_header_t) + BODY_SIZE];
static void* LiveStorage_GetActiveStatsSlot_s = nullptr;
static void* LiveStats_ResetToDefault_s = nullptr;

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

static void mark_loaded(uint32_t controller)
{
    ((stats_slot_t)(base() + s1_addr::stats::LiveStats_MarkLoaded))(controller, ONLINE_SLOT);
    controller_block(controller)[STATS_EXTENDED_PRESENT] = 1;
}

static uint32_t live_hash(uint32_t controller)
{
    const uint8_t* const block = controller_block(controller);
    uint32_t hash = IW_STATS_HASH;

    for (const stats_region_t& region : REGIONS)
        hash = iw_stats_hash(hash, block + region.offset, region.size);

    return hash;
}

static void restore(uint32_t controller, const uint8_t* body)
{
    uint8_t* const block = controller_block(controller);

    for (const stats_region_t& region : REGIONS)
    {
        memcpy(block + region.offset, body, region.size);
        body += region.size;
    }

    mark_loaded(controller);
}

static void capture(uint32_t controller, uint8_t* body)
{
    const uint8_t* const block = controller_block(controller);

    for (const stats_region_t& region : REGIONS)
    {
        memcpy(body, block + region.offset, region.size);
        body += region.size;
    }
}

static const iw_stats_store_t STORE = { FILE_MAGIC, FILE_VERSION, g_file, BODY_SIZE, live_hash, slot_loaded, nullptr, restore, capture, s1_stats_ensure };

void s1_stats_ensure(uint32_t controller)
{
    if (!iw_stats_needed(controller))
        return;

    mark_loaded(controller);

    if (iw_stats_load(controller))
        return;

    iw_stats_keep_backup(controller);
    ((stats_slot_t)(base() + s1_addr::stats::LiveStats_ResetToDefault))(controller, ONLINE_SLOT);
    mark_loaded(controller);
    iw_stats_started_new(controller);
}

static void LiveStats_ResetToDefault_d(uint32_t controller, uint32_t slot)
{
    if (!iw_stats_reset_blocked(controller, slot))
        ((stats_slot_t)LiveStats_ResetToDefault_s)(controller, slot);
}

static bool slot_overridden(uint32_t controller)
{
    return ((const uint8_t*)(base() + s1_addr::stats::liveStorage_statsSlot))[SLOT_STATE_STRIDE * controller + SLOT_OVERRIDE_ACTIVE] != 0;
}

static uint32_t LiveStorage_GetActiveStatsSlot_d(uint32_t controller)
{
    const uint32_t slot = ((active_slot_t)LiveStorage_GetActiveStatsSlot_s)(controller);

    if (slot == ONLINE_SLOT || controller >= CONTROLLERS || !slot_loaded(controller) || slot_overridden(controller))
        return slot;

    return ONLINE_SLOT;
}

bool s1_storage_fresh_start()
{
    if (!iw_stats_ready())
        return false;

    const uint32_t player = (uint32_t)iw_player_controller(0);
    uint8_t* const block = controller_block(player);

    for (const stats_region_t& region : REGIONS)
        memset(block + region.offset, 0, region.size);

    mark_loaded(player);
    ((stats_slot_t)(LiveStats_ResetToDefault_s ? LiveStats_ResetToDefault_s : (void*)(base() + s1_addr::stats::LiveStats_ResetToDefault)))(player, ONLINE_SLOT);
    mark_loaded(player);

    iw_stats_drop_backup();

    const bool saved = iw_stats_save();

    if (saved)
        log_info("stats", "Fresh start, stats reset to the default stats");

    return saved;
}

bool s1_storage_install()
{
    iw_stats_use(&STORE);

    const bool hooked = HOOK(LiveStorage_GetActiveStatsSlot, base() + s1_addr::stats::LiveStorage_GetActiveStatsSlot);
    const bool guarded = HOOK(LiveStats_ResetToDefault, base() + s1_addr::stats::LiveStats_ResetToDefault);

    if (!guarded)
        log_warning("stats", "the game can reset the saved stats");

    if (!hooked)
        log_warning("stats", "stats earned in a match may not be saved");

    return hooked;
}
