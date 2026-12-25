#pragma once

struct iw_toggle_t
{
    const char* dvar;
    uintptr_t   handle;
    int         seen;
};

void iw_toggles_use(iw_toggle_t* toggles, int count);
bool iw_toggles_ready();
bool iw_toggle_on(int index);
void iw_toggles_frame();
void iw_toggles_unlockall(const char* value);
void iw_toggles_unlock(const char* name, const char* value);
