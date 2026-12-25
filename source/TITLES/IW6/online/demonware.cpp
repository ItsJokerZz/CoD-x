#include "TITLES/IW6/includes.hpp"
#include "SHARED/game/signin.hpp"

static constexpr iw_signin_t SIGNIN = {
    .npAvailabilityState = iw6_addr::online::npAvailabilityState,
    .npPlusState = iw6_addr::online::npPlusState,
    .npExtraState = iw6_addr::online::npExtraState,
    .liveUsers = iw6_addr::online::liveUsers,
    .dwDisabledA = iw6_addr::online::dwDisabledA,
    .dwDisabledB = iw6_addr::online::dwDisabledB,
    .dwSuppressed = iw6_addr::online::dwSuppressed,
    .plus_stride = 52,
    .live_stride = 96,
    .live_blocked = 89,
};

void iw6_demonware_tick()
{
    iw_signin_tick(SIGNIN);
}
