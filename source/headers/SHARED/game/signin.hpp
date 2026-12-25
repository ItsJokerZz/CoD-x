#pragma once

struct iw_signin_t
{
    uintptr_t npAvailabilityState;
    uintptr_t npPlusState;
    uintptr_t npExtraState;
    uintptr_t liveUsers;
    uintptr_t dwDisabledA;
    uintptr_t dwDisabledB;
    uintptr_t dwSuppressed;
    size_t    plus_stride;
    size_t    live_stride;
    size_t    live_blocked;
};

void iw_signin_tick(const iw_signin_t& signin);
