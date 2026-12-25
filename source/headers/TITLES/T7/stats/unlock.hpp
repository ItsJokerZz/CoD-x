#pragma once

bool t7_unlock_install();
void t7_unlock_frame();
bool t7_unlock_loot_mp(uint32_t controller);
bool t7_unlock_loot_zm(uint32_t controller);
bool t7_unlock_slots(uint32_t controller);
uint32_t t7_unlock_extras(const char** refs, uint32_t max);

inline constexpr int T7_UNLOCK_DONE = 0;
inline constexpr int T7_UNLOCK_NO_USER = 1;
inline constexpr int T7_UNLOCK_UNKNOWN = 2;

bool t7_unlock_set_all(int controller, bool on);
int t7_unlock_set(int controller, const char* name, const char* value);
void t7_unlock_report();
