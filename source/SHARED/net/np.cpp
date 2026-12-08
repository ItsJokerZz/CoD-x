#include "includes.hpp"
#include <np.h>

using check_availability_t = int (*)(int request, int user);
using poll_async_t = int (*)(int request, int* result);
using get_np_id_t = int (*)(int user, uint8_t* id);
using get_account_id_t = int (*)(int user, uint64_t* id);

static constexpr int NP_STATE_SIGNED_IN = 2;
static constexpr uint32_t NP_ERROR_PREFIX = 0x8055;
static constexpr size_t NP_NAME_MAX = 16;
static constexpr size_t NP_ID_SIZE = 36;
static constexpr char NP_FALLBACK_NAME[] = "CoD-x";
static constexpr char USER_SERVICE_MODULE[] = "libSceUserService.sprx";
static constexpr uint64_t FNV_BASIS = 0xCBF29CE484222325ull;
static constexpr uint64_t FNV_PRIME = 0x100000001B3ull;
static constexpr int SLOTS_MAX = 5;
static constexpr int ATTEMPTS_MAX = 1200;

struct np_hook_t
{
    const char* name;
    const void* import;
    void*       detour;
    void**      original;
    uintptr_t   slot;
    bool        hooked;
};

static void* sceNpGetState_s = nullptr;
static void* sceNpCheckNpAvailabilityA_s = nullptr;
static void* sceNpPollAsync_s = nullptr;
static void* sceNpGetNpId_s = nullptr;
static void* sceNpGetAccountIdA_s = nullptr;

static bool g_registered = false;
static bool g_wanted = false;
static bool g_names = false;
static int g_attempts = 0;

static bool is_np_error(int code)
{
    return ((uint32_t)code >> 16) == NP_ERROR_PREFIX;
}

static void local_name(int user, char* name, size_t size)
{
    name[0] = 0;

    if (g_names)
        sceUserServiceGetUserName(user, name, size);

    if (!name[0])
        snprintf(name, size, "%s", NP_FALLBACK_NAME);
}

static int sceNpGetState_d(int user, int* state)
{
    (void)user;

    if (state)
        *state = NP_STATE_SIGNED_IN;

    return 0;
}

static int sceNpCheckNpAvailabilityA_d(int request, int user)
{
    const int result = sceNpCheckNpAvailabilityA_s ? ((check_availability_t)sceNpCheckNpAvailabilityA_s)(request, user) : 0;

    return is_np_error(result) ? 0 : result;
}

static int sceNpPollAsync_d(int request, int* result)
{
    const int status = sceNpPollAsync_s ? ((poll_async_t)sceNpPollAsync_s)(request, result) : 0;

    if (status == 0 && result && is_np_error(*result))
        *result = 0;

    return status;
}

static int sceNpGetNpId_d(int user, uint8_t* id)
{
    const int result = sceNpGetNpId_s ? ((get_np_id_t)sceNpGetNpId_s)(user, id) : -1;

    if (result >= 0 || !id)
        return result;

    char name[NP_NAME_MAX + 1];

    local_name(user, name, sizeof(name));
    memset(id, 0, NP_ID_SIZE);
    memcpy(id, name, strnlen(name, NP_NAME_MAX));

    return 0;
}

static int sceNpGetAccountIdA_d(int user, uint64_t* id)
{
    const int result = sceNpGetAccountIdA_s ? ((get_account_id_t)sceNpGetAccountIdA_s)(user, id) : -1;

    if (result >= 0 || !id)
        return result;

    char name[NP_NAME_MAX + 1];
    uint64_t hash = FNV_BASIS;

    local_name(user, name, sizeof(name));

    for (const char* p = name; *p; ++p)
    {
        hash ^= (uint8_t)*p;
        hash *= FNV_PRIME;
    }

    *id = hash ? hash : 1;

    return 0;
}

static np_hook_t g_hooks[SLOTS_MAX] = {
    { "sceNpGetState", (const void*)&sceNpGetState, (void*)sceNpGetState_d, &sceNpGetState_s, 0, false },
    { "sceNpCheckNpAvailabilityA", (const void*)&sceNpCheckNpAvailabilityA, (void*)sceNpCheckNpAvailabilityA_d, &sceNpCheckNpAvailabilityA_s, 0, false },
    { "sceNpPollAsync", (const void*)&sceNpPollAsync, (void*)sceNpPollAsync_d, &sceNpPollAsync_s, 0, false },
    { "sceNpGetNpId", (const void*)&sceNpGetNpId, (void*)sceNpGetNpId_d, &sceNpGetNpId_s, 0, false },
    { "sceNpGetAccountIdA", (const void*)&sceNpGetAccountIdA, (void*)sceNpGetAccountIdA_d, &sceNpGetAccountIdA_s, 0, false }
};

static bool bound(uintptr_t slot)
{
    if (!slot || !readable(slot, sizeof(uintptr_t)))
        return false;

    const uintptr_t target = *(const uintptr_t*)slot;

    return target && !(target >= g_execStart && target < g_execEnd);
}

static int hooked_count()
{
    int count = 0;

    for (const np_hook_t& hook : g_hooks)
        if (hook.hooked)
            ++count;

    return count;
}

static void hook_pending()
{
    for (np_hook_t& hook : g_hooks)
    {
        if (!hook.slot)
            hook.slot = import_slot((const void*)import_target((uintptr_t)hook.import));

        if (!hook.hooked && bound(hook.slot))
            hook.hooked = hook_pointer(hook.name, hook.slot, hook.detour, hook.original);
    }
}

static void restore_all()
{
    for (np_hook_t& hook : g_hooks)
    {
        if (hook.hooked)
            patch_restore(hook.slot);

        hook.hooked = false;
    }
}

void np_register()
{
    g_registered = true;
    g_names = module_loaded(USER_SERVICE_MODULE);
}

bool np_enable(bool enable)
{
    if (!g_registered || enable == g_wanted)
        return g_wanted;

    g_wanted = enable;
    g_attempts = 0;

    if (enable)
    {
        hook_pending();
        printf("[np] %d of %d PlayStation Network library calls now answer signed in\n", hooked_count(), SLOTS_MAX);
    }
    else
    {
        restore_all();
        printf("[np] the PlayStation Network library calls are back to the game's own\n");
    }

    return g_wanted;
}

void np_tick()
{
    if (!g_wanted || hooked_count() == SLOTS_MAX || g_attempts >= ATTEMPTS_MAX)
        return;

    const int before = hooked_count();

    ++g_attempts;
    hook_pending();

    if (hooked_count() != before)
        printf("[np] %d of %d PlayStation Network library calls now answer signed in\n", hooked_count(), SLOTS_MAX);
    else if (g_attempts == ATTEMPTS_MAX)
        printf("[np] gave up waiting, %d of %d library calls were ever bound\n", hooked_count(), SLOTS_MAX);
}

bool np_enabled()
{
    return g_wanted;
}
