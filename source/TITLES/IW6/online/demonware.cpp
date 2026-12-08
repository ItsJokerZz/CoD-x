#include "TITLES/IW6/includes.hpp"

static constexpr int USERS = 4;
static constexpr size_t AVAILABILITY_STRIDE = 24;
static constexpr size_t PLUS_STRIDE = 52;
static constexpr size_t EXTRA_STRIDE = 16;
static constexpr size_t LIVE_STRIDE = 96;
static constexpr int32_t REQUEST_DONE = 3;
static constexpr int REFILL_TICKS = 1200;

static int g_ticks = 0;
static bool g_filled = false;
static int g_refills = 0;

static void fill_np_results()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (int user = 0; user < USERS; ++user)
    {
        uint8_t* const availability = (uint8_t*)(base + iw6_addr::online::npAvailabilityState + AVAILABILITY_STRIDE * (uintptr_t)user);
        uint8_t* const plus = (uint8_t*)(base + iw6_addr::online::npPlusState + PLUS_STRIDE * (uintptr_t)user);
        uint8_t* const extra = (uint8_t*)(base + iw6_addr::online::npExtraState + EXTRA_STRIDE * (uintptr_t)user);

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

        *(uint8_t*)(base + iw6_addr::online::liveUsers + LIVE_STRIDE * (uintptr_t)user + 89) = 0;
    }

    *(uint8_t*)(base + iw6_addr::online::dwDisabledA) = 0;
    *(uint8_t*)(base + iw6_addr::online::dwDisabledB) = 0;
    *(uint8_t*)(base + iw6_addr::online::dwSuppressed) = 0;

    if (g_filled)
    {
        ++g_refills;
        return;
    }

    const int32_t* const sign_in = (const int32_t*)(base + iw6_addr::online::npSignInState);
    const int32_t live = *(const int32_t*)(base + iw6_addr::online::liveUsers);

    boot_mark("Demonware gates opened");
    printf("[demonware] NP availability and PlayStation Plus results are filled in as done for %d users, the Demonware gates are open (sign-in %d, Live state %d left to the game)\n", USERS, sign_in[0], live);
}

static bool results_done()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    for (int user = 0; user < USERS; ++user)
        if (*(const int32_t*)(base + iw6_addr::online::npAvailabilityState + AVAILABILITY_STRIDE * (uintptr_t)user) != REQUEST_DONE
            || *(const int32_t*)(base + iw6_addr::online::npPlusState + PLUS_STRIDE * (uintptr_t)user) != REQUEST_DONE)
            return false;

    return true;
}

void iw6_demonware_tick()
{
    if (!iw6_console_ready())
        return;

    if (!g_filled)
    {
        fill_np_results();
        g_filled = true;
        return;
    }

    if (g_ticks >= REFILL_TICKS)
        return;

    if (++g_ticks == REFILL_TICKS)
    {
        printf("[demonware] the game reset its NP results %d time(s) after CoD-x filled them, CoD-x filled them again each time\n", g_refills);
        return;
    }

    if (!results_done())
        fill_np_results();
}
