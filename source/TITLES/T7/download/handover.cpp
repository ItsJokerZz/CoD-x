#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/download/lobby_internal.hpp"

using namespace t7_lobby;

using migrate_to_t = void (*)(uintptr_t session, int32_t controller, uint64_t xuid);

static constexpr int32_t SESSION_RUNNING = 2;
static constexpr int32_t NO_ADDRESS = 1;
static constexpr int MEMBER_SLOTS = 18;
static constexpr size_t MEMBER_STRIDE = 48;
static constexpr size_t MEMBER_DATA = 8;
static constexpr size_t MEMBER_LOBBY = 1240;
static constexpr size_t MEMBER_LOBBY_STRIDE = 32;
static constexpr size_t MEMBER_NET_SOURCE = 12;
static constexpr size_t DVAR_KIND = 0x14;
static constexpr size_t DVAR_INT = 0x20;
static constexpr int32_t DVAR_KIND_INT = 6;
static constexpr int32_t DVAR_KIND_ENUM = 7;
static constexpr int32_t MIGRATE_WAIT_MS = 8000;
static constexpr uint64_t WINDOW_US = 30ull * 1000 * 1000;
static constexpr long CONTROLLERS = 4;

static void* LobbySession_CanMigrate_s = nullptr;
static void* LobbyUser_CanHost_s = nullptr;
static void* LobbyClient_HandleMigrate_s = nullptr;
static bool g_ready = false;
static volatile uint64_t g_until = 0;
static volatile int32_t g_wait_before = -1;

static bool window_open()
{
    return g_until && sceKernelGetProcessTime() < g_until;
}

static volatile int32_t* migrate_wait()
{
    const uintptr_t dvar = *(const uintptr_t*)game_offset(t7_addr::lobby::migrateWaitDvar);

    if (!dvar || !readable(dvar, DVAR_INT + sizeof(int32_t)))
        return nullptr;

    const int32_t kind = *(const int32_t*)(dvar + DVAR_KIND);

    return kind == DVAR_KIND_INT || kind == DVAR_KIND_ENUM ? (volatile int32_t*)(dvar + DVAR_INT) : nullptr;
}

static void open_window()
{
    volatile int32_t* const wait = migrate_wait();

    g_until = sceKernelGetProcessTime() + WINDOW_US;

    if (!wait || *wait >= MIGRATE_WAIT_MS)
        return;

    if (g_wait_before < 0)
        g_wait_before = *wait;

    *wait = MIGRATE_WAIT_MS;
}

void t7_lobby::handover_frame()
{
    if (g_wait_before < 0 || window_open())
        return;

    volatile int32_t* const wait = migrate_wait();

    if (wait)
        *wait = g_wait_before;

    g_wait_before = -1;
}

static bool main_thread()
{
    return (uintptr_t)scePthreadSelf() == *(const uintptr_t*)game_offset(t7_addr::process::threadId);
}

static uint64_t LobbySession_CanMigrate_d(HOOK_ARGS)
{
    if (!main_thread())
        return 0;

    const uint64_t allowed = ((hook_passthrough_t)LobbySession_CanMigrate_s)(HOOK_FORWARD);

    if ((allowed & 0xFF) || !a1 || !window_open() || *(const int32_t*)((uintptr_t)a1 + SESSION_ACTIVE) != SESSION_RUNNING)
        return allowed;

    return 1;
}

static uint64_t LobbyUser_CanHost_d(HOOK_ARGS)
{
    const uint64_t allowed = ((hook_passthrough_t)LobbyUser_CanHost_s)(HOOK_FORWARD);

    return (allowed & 0xFF) || !window_open() ? allowed : 1;
}

static uint64_t LobbyClient_HandleMigrate_d(HOOK_ARGS)
{
    if (role_now().guest)
    {
        open_window();
        log_info("lobby", "The host is handing this lobby to another console, following it.");
    }

    return ((hook_passthrough_t)LobbyClient_HandleMigrate_s)(HOOK_FORWARD);
}

bool t7_lobby::can_host(uint64_t xuid)
{
    const uintptr_t members = client_session(GAME_LOBBY) + SESSION_MEMBERS;

    for (int i = 0; i < MEMBER_SLOTS; ++i)
    {
        const uintptr_t slot = members + MEMBER_STRIDE * (size_t)i;

        if (*(const uint64_t*)slot != xuid)
            continue;

        const uintptr_t data = *(const uintptr_t*)(slot + MEMBER_DATA);
        const uintptr_t record = data + MEMBER_LOBBY + MEMBER_LOBBY_STRIDE * GAME_LOBBY;

        return !data || !readable(record, MEMBER_LOBBY_STRIDE) || *(const int32_t*)(record + MEMBER_NET_SOURCE) != NO_ADDRESS;
    }

    return true;
}

bool t7_lobby::promote(const char* text)
{
    char* at = nullptr;
    const long controller = strtol(text, &at, 10);

    if (!at || *at != '|')
        return false;

    const long type = strtol(at + 1, &at, 10);

    if (!at || *at != '|')
        return false;

    const uint64_t xuid = strtoull(at + 1, nullptr, 16);

    if (!g_ready || !xuid || !role_now().host || controller < 0 || controller >= CONTROLLERS || type < 0 || type > (long)GAME_LOBBY)
        return false;

    const uintptr_t session = game_offset(t7_addr::lobby::hostSessions) + HOST_SESSION_SIZE * (size_t)type;

    if (*(const int32_t*)(session + SESSION_ACTIVE) != SESSION_RUNNING || !can_host(xuid))
        return false;

    open_window();
    ((migrate_to_t)game_offset(t7_addr::lobby::LobbyHost_MigrateTo))(session, (int32_t)controller, xuid);

    return true;
}

bool t7_lobby::handover_install()
{
    const bool migrate = HOOK(LobbySession_CanMigrate, game_offset(t7_addr::lobby::LobbySession_CanMigrate));
    const bool host = HOOK(LobbyUser_CanHost, game_offset(t7_addr::lobby::LobbyUser_CanHost));
    const bool message = HOOK(LobbyClient_HandleMigrate, game_offset(t7_addr::lobby::LobbyClient_HandleMigrate));

    g_ready = migrate && host && message;

    return g_ready;
}
