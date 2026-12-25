#pragma once

bool t7_loot_install();
void t7_loot_pump(uint32_t controller);
bool t7_loot_gum(uint32_t controller, const char* name, bool* consumable, int32_t* quantity);
