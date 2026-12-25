#pragma once

bool t7_emblems_install();
void t7_emblems_frame();
bool t7_emblem_in_default(int32_t id);
int32_t t7_emblem_default_card(uint64_t xuid);
bool t7_emblem_incentive_in_default(int32_t incentive);
bool t7_emblem_incentive_is_card(int32_t incentive);
void t7_emblem_apply_card_sets(const bool* sets, int ids);
uint32_t t7_emblem_incentive_modes(int32_t incentive);
bool t7_emblem_write(uint32_t controller, uint64_t xuid, const void* data, uint32_t background);
bool t7_emblem_shown(uint32_t controller, uint64_t xuid);
bool t7_emblem_saved(uint32_t controller, const uint8_t** data, uint32_t* background);
