#pragma once

bool t7_loot_tables_install();
void t7_loot_tables_prefetch();
uintptr_t t7_loot_table_fallback(const char* name, uintptr_t found);
