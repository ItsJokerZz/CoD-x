#pragma once

inline constexpr char UPDATE_SETTING[] = "auto_update";

#define UPDATE_STAYS __attribute__((section(".text.codx_stay"), noinline))

bool update_enabled();
bool update_enable(bool enabled);
bool update_handover();
bool update_refused(const release_t& release);
void update_receive(size_t size, const void* args);
void update_took_over();
void update_settle();
int update_leave(int result);
bool update_left();
void update_check_start();
void update_check_stop();
