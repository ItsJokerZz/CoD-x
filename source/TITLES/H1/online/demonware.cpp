#include "TITLES/H1/includes.hpp"

static constexpr uint32_t PLAYER = 0;
static constexpr size_t PLUS_STRIDE = 60;
static constexpr size_t PLUS_OWNED = 64;
static constexpr size_t PLUS_CHECKED = 65;
static constexpr uint8_t CONTENT_NONE = 0;
static constexpr uint8_t CONTENT_READY = 1;
static constexpr int32_t REASON_NONE = 0;
static constexpr uint32_t WAIT_CHECK_FRAMES = 30;
static constexpr size_t VALUE_SIZE = 32;
static constexpr char WAITING_CONTROLLER[] = "lui_waitingforonlinedatafetch_controller";
static constexpr char WAITING_NETWORK[] = "lui_waitingfornetworktype";
static constexpr char DATA_FETCHED[] = "onOnlineDataFetched";
static constexpr char END_WAIT[] = "lui_waitingfornetworktype 0\nlui_waitingforonlinedatafetch_controller -1\n";

static void* Live_GetOnlineDataMissing_s = nullptr;
static void* OnlineData_IsReady_s = nullptr;
static void* Live_GetControllerUser_s = nullptr;
static int32_t g_last_reason = REASON_NONE;

using controller_user_t = bool (*)(int32_t controller, int32_t* user);
using online_ready_t = bool (*)(uint32_t controller, int32_t* reason);
using lui_event_t = void* (*)(int32_t controller, const char* name, void* data);

static uint32_t g_frames = 0;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static uint64_t Live_GetOnlineDataMissing_d(HOOK_ARGS)
{
    const uint32_t missing = (uint32_t)((hook_passthrough_t)Live_GetOnlineDataMissing_s)(HOOK_FORWARD);

    if ((uint32_t)a1 != PLAYER && !iw_controller_ready((int)a1))
        return missing;

    return 0;
}

static bool OnlineData_IsReady_d(uint32_t controller, int32_t* reason)
{
    h1_stats_ensure(controller);

    const bool ready = ((online_ready_t)OnlineData_IsReady_s)(controller, reason);

    if (!ready && reason && *reason != g_last_reason)
        log_strict("demonware", "Play Online is not ready for controller %u (reason %d)", controller, *reason);

    g_last_reason = ready || !reason ? REASON_NONE : *reason;

    return ready;
}

static bool Live_GetControllerUser_d(int32_t controller, int32_t* user)
{
    if (((controller_user_t)Live_GetControllerUser_s)(controller, user))
        return true;

    if (controller != iw_player_controller(0) || !user)
        return false;

    *user = 0;

    return true;
}

bool h1_demonware_install()
{
    const bool missing = HOOK(Live_GetOnlineDataMissing, base() + h1_addr::online::Live_GetOnlineDataMissing);
    const bool ready = HOOK(OnlineData_IsReady, base() + h1_addr::online::OnlineData_IsReady);
    const bool user = HOOK(Live_GetControllerUser, base() + h1_addr::online::Live_GetControllerUser);

    if (!missing)
        log_warning("demonware", "Play Online may wait for online data that never comes");

    if (!ready)
        log_warning("demonware", "Play Online may have no stats");

    if (!user)
        log_warning("demonware", "Play Online may ask for a second player to sign in");

    return missing && ready && user;
}

static void fill_plus()
{
    for (int controller = 0; controller < IW_CONTROLLERS; ++controller)
    {
        uint8_t* const plus = (uint8_t*)(base() + h1_addr::online::npPlusState + PLUS_STRIDE * (size_t)controller);

        if (!plus[PLUS_OWNED])
            plus[PLUS_OWNED] = 1;

        if (!plus[PLUS_CHECKED])
            plus[PLUS_CHECKED] = 1;
    }
}

static void fill_content()
{
    uint8_t* const state = (uint8_t*)(base() + h1_addr::online::contentState);

    if (*state != CONTENT_NONE)
        return;

    *state = CONTENT_READY;
}

static int32_t dvar_int(const char* name, int32_t fallback)
{
    char value[VALUE_SIZE];
    const uintptr_t dvar = iw_dvar_find(name);

    if (!dvar || !iw_dvar_text(dvar, IW_DVAR_CURRENT, value, sizeof(value)) || !value[0])
        return fallback;

    return (int32_t)strtol(value, nullptr, 10);
}

void h1_demonware_frame()
{
    if (++g_frames % WAIT_CHECK_FRAMES || !iw_stats_ready())
        return;

    const int32_t controller = dvar_int(WAITING_CONTROLLER, -1);
    const int32_t network = dvar_int(WAITING_NETWORK, 0);

    if (controller < 0 && !network)
        return;

    if (controller >= 0)
        ((lui_event_t)(base() + h1_addr::online::LUI_DispatchEvent))(controller, DATA_FETCHED, nullptr);

    iw_cbuf_add(END_WAIT);
}

void h1_demonware_tick()
{
    if (!iw_console_ready())
        return;

    fill_plus();
    fill_content();
}
