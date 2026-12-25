#pragma once

const lua_file_t* t7_lui_pc_copy(const char* asset);
const lua_file_t* t7_lui_pc_replacement(const char* asset);
void t7_lui_keep(const char* asset, const lua_file_t* file);
const lua_file_t* t7_lui_kept(const char* asset);
void t7_lui_outlive_zone(lua_file_t* file);
void t7_lui_zone_scripts_report();
int t7_lui_kept_missing();
void t7_lui_prefetch_kept();
