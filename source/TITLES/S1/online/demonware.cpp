#include "TITLES/S1/includes.hpp"

static constexpr int USERS = 4;
static constexpr size_t AVAILABILITY_STRIDE = 24;
static constexpr size_t PLUS_STRIDE = 56;
static constexpr size_t EXTRA_STRIDE = 16;
static constexpr size_t LIVE_STRIDE = 120;
static constexpr int32_t REQUEST_DONE = 3;
static constexpr int REFILL_TICKS = 1200;

static int g_ticks = 0;
static bool g_filled = false;
static constexpr uint32_t ONLINE_DATA_TESTED = 0x27B7C;
static void* Live_GetOnlineDataMissing_s = nullptr;

static uint64_t Live_GetOnlineDataMissing_d(HOOK_ARGS)
{
    const uint32_t missing = (uint32_t)((hook_passthrough_t)Live_GetOnlineDataMissing_s)(HOOK_FORWARD);

    if ((uint32_t)a1 != 0)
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
static constexpr uint64_t XUID_SEED = 0xCBF29CE484222325ull;
static constexpr uint64_t XUID_PRIME = 0x100000001B3ull;
static constexpr char XUID_SALT[] = "CoD-x S1 player";

static uint64_t g_xuid = 0;

static uint64_t make_xuid()
{
    const uint32_t user = s1_user_id();

    if (!user)
        return 0;

    uint64_t hash = XUID_SEED;

    for (const char* at = XUID_SALT; *at; ++at)
        hash = (hash ^ (uint8_t)*at) * XUID_PRIME;

    for (size_t i = 0; i < sizeof(user); ++i)
        hash = (hash ^ (uint8_t)((uint32_t)user >> (8 * i))) * XUID_PRIME;

    return hash ? hash : XUID_PRIME;
}

static void fill_xuid(uint8_t* live, size_t value, size_t text, uint64_t xuid)
{
    uint64_t* const held = (uint64_t*)(live + value);
    char* const shown = (char*)(live + text);

    if (!*held)
        *held = xuid;

    char expected[XUID_TEXT + 1];

    snprintf(expected, sizeof(expected), "%08x%08x", (uint32_t)(*held >> 32), (uint32_t)*held);

    if (strncmp(shown, expected, XUID_TEXT - 1))
    {
        memcpy(shown, expected, XUID_TEXT - 1);
        shown[XUID_TEXT - 1] = 0;
    }
}

static void fill_slot(int slot)
{
    uint8_t* const live = (uint8_t*)((uintptr_t)get_base_address() + s1_addr::online::liveUsers + LIVE_STRIDE * (uintptr_t)slot);

    fill_xuid(live, LIVE_XUID, LIVE_XUID_TEXT, g_xuid);
    fill_xuid(live, LIVE_OFFLINE_XUID, LIVE_OFFLINE_XUID_TEXT, g_xuid);
}

static void ensure_player_xuid()
{
    const int32_t primary = *(const int32_t*)((uintptr_t)get_base_address() + s1_addr::online::primaryController);

    if (!g_xuid && !(g_xuid = make_xuid()))
        return;

    fill_slot(0);

    if (primary > 0 && primary < USERS)
        fill_slot(primary);
}

bool s1_demonware_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const bool hooked = HOOK(Live_GetOnlineDataMissing, base + s1_addr::online::Live_GetOnlineDataMissing);
    const bool stats = HOOK(OnlineData_IsReady, base + s1_addr::online::OnlineData_IsReady);

    if (!hooked)
        printf("[demonware] the online data check could not be hooked, Play Online waits for Demonware data\n");

    if (!stats)
        printf("[demonware] the online data ready check could not be hooked, Play Online has no stats\n");

    return hooked && stats;
}

static void fill_np_results()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (int user = 0; user < USERS; ++user)
    {
        uint8_t* const availability = (uint8_t*)(base + s1_addr::online::npAvailabilityState + AVAILABILITY_STRIDE * (uintptr_t)user);
        uint8_t* const plus = (uint8_t*)(base + s1_addr::online::npPlusState + PLUS_STRIDE * (uintptr_t)user);
        uint8_t* const extra = (uint8_t*)(base + s1_addr::online::npExtraState + EXTRA_STRIDE * (uintptr_t)user);

        *(int32_t*)(availability + 12) = 0;
        availability[8] = 1;
        availability[20] = 1;
        *(int32_t*)(availability + 4) = 0;
        *(int32_t*)(availability + 0) = REQUEST_DONE;

        plus[8] = 1;
        plus[48] = 1;
        plus[49] = 1;
        *(int32_t*)(plus + 4) = 0;
        *(int32_t*)(plus + 0) = REQUEST_DONE;

        extra[12] = 1;

        *(uint8_t*)(base + s1_addr::online::liveUsers + LIVE_STRIDE * (uintptr_t)user + 114) = 0;
    }

    *(uint8_t*)(base + s1_addr::online::dwDisabledA) = 0;
    *(uint8_t*)(base + s1_addr::online::dwDisabledB) = 0;
    *(uint8_t*)(base + s1_addr::online::dwSuppressed) = 0;

    if (!g_filled)
        boot_mark("Demonware gates opened");
}

static bool results_done()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (int user = 0; user < USERS; ++user)
        if (*(const int32_t*)(base + s1_addr::online::npAvailabilityState + AVAILABILITY_STRIDE * (uintptr_t)user) != REQUEST_DONE
            || *(const int32_t*)(base + s1_addr::online::npPlusState + PLUS_STRIDE * (uintptr_t)user) != REQUEST_DONE)
            return false;

    return true;
}

void s1_demonware_tick()
{
    if (!iw_console_ready())
        return;

    ensure_player_xuid();

    if (!g_filled)
    {
        fill_np_results();
        g_filled = true;
        return;
    }

    if (g_ticks >= REFILL_TICKS)
        return;

    if (++g_ticks == REFILL_TICKS)
        return;

    if (!results_done())
        fill_np_results();
}
