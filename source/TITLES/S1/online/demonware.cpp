#include "TITLES/S1/includes.hpp"
#include "SHARED/game/signin.hpp"

static constexpr int USERS = 4;
static constexpr size_t LIVE_STRIDE = 120;
static constexpr uint32_t ONLINE_DATA_TESTED = 0x27B7C;
static void* Live_GetOnlineDataMissing_s = nullptr;

static uint64_t Live_GetOnlineDataMissing_d(HOOK_ARGS)
{
    const uint32_t missing = (uint32_t)((hook_passthrough_t)Live_GetOnlineDataMissing_s)(HOOK_FORWARD);

    if ((uint32_t)a1 != 0 && iw_controller_player((int)a1) < 0)
        return missing;

    return missing & ~ONLINE_DATA_TESTED;
}

static void* OnlineData_IsReady_s = nullptr;

static uint64_t OnlineData_IsReady_d(HOOK_ARGS)
{
    s1_stats_ensure((uint32_t)a1);

    return ((hook_passthrough_t)OnlineData_IsReady_s)(HOOK_FORWARD);
}

static constexpr size_t LIVE_XUID = 40;
static constexpr size_t LIVE_OFFLINE_XUID = 48;
static constexpr size_t LIVE_XUID_TEXT = 60;
static constexpr size_t LIVE_OFFLINE_XUID_TEXT = 77;
static constexpr size_t XUID_TEXT = 17;
static constexpr char XUID_SALT[] = "CoD-x S1 player";

static uint64_t g_xuid = 0;

static void fill_xuid(uint8_t* live, size_t value, size_t text, uint64_t xuid)
{
    uint64_t* const held = (uint64_t*)(live + value);
    char* const shown = (char*)(live + text);

    if (!*held || (xuid != g_xuid && *held == g_xuid))
        *held = xuid;

    char expected[XUID_TEXT + 1];

    snprintf(expected, sizeof(expected), "%08x%08x", (uint32_t)(*held >> 32), (uint32_t)*held);

    if (strncmp(shown, expected, XUID_TEXT - 1))
    {
        memcpy(shown, expected, XUID_TEXT - 1);
        shown[XUID_TEXT - 1] = 0;
    }
}

static void fill_slot(int slot, uint64_t xuid)
{
    uint8_t* const live = (uint8_t*)((uintptr_t)get_base_address() + s1_addr::online::liveUsers + LIVE_STRIDE * (uintptr_t)slot);

    fill_xuid(live, LIVE_XUID, LIVE_XUID_TEXT, xuid);
    fill_xuid(live, LIVE_OFFLINE_XUID, LIVE_OFFLINE_XUID_TEXT, xuid);
}

static void ensure_player_xuid()
{
    const int32_t primary = *(const int32_t*)((uintptr_t)get_base_address() + s1_addr::online::primaryController);
    const int main = primary > 0 && primary < USERS ? primary : iw_player_controller(0);

    if (!g_xuid && !(g_xuid = iw_user_xuid(iw_user_id(), XUID_SALT)))
        return;

    for (int slot = 0; slot < USERS; ++slot)
    {
        const uint32_t user = slot != main && iw_controller_ready(slot) ? iw_controller_user(slot) : 0;

        if (user)
            fill_slot(slot, iw_user_xuid(user, XUID_SALT));
        else if (slot == 0 || slot == main)
            fill_slot(slot, g_xuid);
    }
}

bool s1_demonware_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool hooked = HOOK(Live_GetOnlineDataMissing, base + s1_addr::online::Live_GetOnlineDataMissing);
    const bool stats = HOOK(OnlineData_IsReady, base + s1_addr::online::OnlineData_IsReady);

    if (!hooked)
        log_warning("demonware", "Play Online may wait for online data that never comes");

    if (!stats)
        log_warning("demonware", "Play Online may have no stats");

    return hooked && stats;
}

static constexpr iw_signin_t SIGNIN = {
    .npAvailabilityState = s1_addr::online::npAvailabilityState,
    .npPlusState = s1_addr::online::npPlusState,
    .npExtraState = s1_addr::online::npExtraState,
    .liveUsers = s1_addr::online::liveUsers,
    .dwDisabledA = s1_addr::online::dwDisabledA,
    .dwDisabledB = s1_addr::online::dwDisabledB,
    .dwSuppressed = s1_addr::online::dwSuppressed,
    .plus_stride = 56,
    .live_stride = LIVE_STRIDE,
    .live_blocked = 114,
};

void s1_demonware_tick()
{
    if (iw_console_ready())
        ensure_player_xuid();

    iw_signin_tick(SIGNIN);
}
