#include "TITLES/T7/includes.hpp"

static constexpr int USERS_MAX = LOCAL_PLAYERS;
static constexpr size_t USER_PLUS = 469;
static constexpr size_t USER_PLUS_CHECKED = 472;
static constexpr size_t USER_NP_ERROR = 476;
static constexpr size_t USER_XUID = 0;
static constexpr size_t USER_XUID_TEXT = 339;
static constexpr size_t USER_XUID_TEXT_SIZE = 17;

static const patch_row_t PSN_PATCHES[] = {
    { "IsSignedInToLive", t7_addr::account::IsSignedInToLive, {}, 0, "menus ask for a PlayStation Network sign-in", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "AreStatsFetched", t7_addr::account::AreStatsFetched, {}, 0, "menus wait for online stats", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "IsSignedIn", t7_addr::account::IsSignedIn, {}, 0, "menus ask for a PlayStation Network sign-in", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "IsProfileSignedIn", t7_addr::account::IsProfileSignedIn, {}, 0, "menus ask for a PlayStation Network sign-in", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "LiveIsControllerSignedIn", t7_addr::account::LiveIsControllerSignedIn, {}, 0, "menus ask for a PlayStation Network sign-in", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "IsPlusAuthorized", t7_addr::account::IsPlusAuthorized, {}, 0, "online play asks for PlayStation Plus", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "HasCompletedCheckingRestrictions", t7_addr::account::HasCompletedCheckingRestrictions, {}, 0, "online play waits for the account restrictions", t7_addr::account::IsProfileLoggedOnAndOnline },
    { "IsUserChatRestricted", t7_addr::account::IsUserChatRestricted, {}, 0, "chat can be restricted", t7_addr::account::IsAnyControllerMPRestricted },
    { "IsUserContentRestricted", t7_addr::account::IsUserContentRestricted, {}, 0, "online content can be restricted", t7_addr::account::IsAnyControllerMPRestricted },
    { "IsDeviceRestrictingContent", t7_addr::account::IsDeviceRestrictingContent, {}, 0, "online content can be restricted", t7_addr::account::IsAnyControllerMPRestricted },
    { "DisplayNpAvailabilityErrors", t7_addr::account::DisplayNpAvailabilityErrors, {}, 0, "PlayStation Network errors are shown", t7_addr::account::IsAnyControllerMPRestricted },
    { "DisplayNpError", t7_addr::account::DisplayNpError, {}, 0, "PlayStation Network errors are shown", t7_addr::account::IsAnyControllerMPRestricted },
    { "PlusCheckStart", t7_addr::account::PlusCheckStart, { 0x31, 0xC0, 0xC3 }, 3, "the PlayStation Plus check runs" },
};

static void* LiveUser_UserGetXuid_s = nullptr;

static uintptr_t platform_user(int controller)
{
    const uintptr_t table = (uintptr_t)get_base_address() + t7_addr::account::platformUsers;

    if (controller < 0 || controller >= USERS_MAX || !readable(table, USERS_MAX * sizeof(uintptr_t)))
        return 0;

    return ((const uintptr_t*)table)[controller];
}

static bool apply_identity(int controller)
{
    const uint64_t xuid = identity_xuid(t7_user_identity(controller));
    const uintptr_t user = platform_user(controller);

    if (!xuid || !user || !writable(user, USER_XUID_TEXT + USER_XUID_TEXT_SIZE))
        return false;

    *(uint64_t*)(user + USER_XUID) = xuid;
    snprintf((char*)(user + USER_XUID_TEXT), USER_XUID_TEXT_SIZE, "%08x%08x", (unsigned)(xuid >> 32), (unsigned)(xuid & 0xFFFFFFFFu));

    return true;
}

static uint64_t LiveUser_UserGetXuid_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)LiveUser_UserGetXuid_s)(HOOK_FORWARD);

    apply_identity((int32_t)a1);

    return result;
}

static bool g_installed = false;

static bool toolkit_ready()
{
    const uintptr_t futures = (uintptr_t)get_base_address() + t7_addr::account::entitlementFutures;

    return readable(futures, sizeof(uintptr_t)) && *(const uintptr_t*)futures != 0;
}

static bool install_now()
{
    np_register();

    const bool patched = patch_rows_apply("psn", PSN_PATCHES);

    np_enable(true);

    if (!HOOK(LiveUser_UserGetXuid, (uintptr_t)get_base_address() + t7_addr::account::LiveUser_UserGetXuid))
        log_warning("psn", "the player ids could not be hooked, players keep the game's own ids");

    for (int i = 0; i < USERS_MAX; ++i)
    {
        const uintptr_t user = platform_user(i);

        if (user && readable(user, sizeof(uint64_t)) && *(const uint64_t*)(user + USER_XUID))
            apply_identity(i);
    }

    return patched;
}

bool t7_psn_install()
{
    if (!toolkit_ready())
        return true;

    g_installed = true;
    return install_now();
}

void t7_psn_tick()
{
    if (!g_installed)
    {
        if (!toolkit_ready())
            return;

        g_installed = true;
        install_now();
    }

    np_tick();

    for (int i = 0; i < USERS_MAX; ++i)
    {
        const uintptr_t user = platform_user(i);

        if (!user || !writable(user + USER_PLUS, USER_NP_ERROR + sizeof(uint32_t) - USER_PLUS))
            continue;

        uint8_t* plus = (uint8_t*)(user + USER_PLUS);
        uint32_t* checked = (uint32_t*)(user + USER_PLUS_CHECKED);
        uint32_t* error = (uint32_t*)(user + USER_NP_ERROR);

        if (*plus && *checked && !*error)
            continue;

        *plus = 1;
        *checked = 1;
        *error = 0;
    }
}
