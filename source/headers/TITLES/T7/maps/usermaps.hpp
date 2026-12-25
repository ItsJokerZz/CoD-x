#pragma once

bool t7_usermaps_install();
uint64_t t7_usermaps_script_override(const char* name);
uint64_t t7_usermaps_menu_script(const char* name, uint64_t found);
void t7_usermaps_list();
const char* t7_usermaps_linking_script();
void t7_usermaps_frame();
void t7_usermaps_republish();
void t7_usermaps_pick(const char* map);
void t7_usermaps_crash_note(crash_writer_t* writer);
bool t7_usermaps_available(const char* name);
bool t7_usermaps_stock(const char* name);
const char* t7_usermaps_language();
const char* t7_usermaps_workshop_id(const char* name);
bool t7_join_map_installed(const char* name);
bool t7_usermaps_known(const char* name);
const char* t7_usermaps_mod_path(const char* folder);
bool t7_usermaps_mod_loaded();
bool t7_usermaps_mod_chosen();
const char* t7_usermaps_active_mod();
bool t7_usermaps_menus_current();
bool t7_usermaps_mod_ships(const char* file);
bool t7_usermaps_mod_failed(const char* zone);
void t7_usermaps_menus_wanted(t7_mod_list_t* out);
int t7_usermaps_loading_mod();
bool t7_usermaps_menus_need_pc(const char* level);
char* t7_usermaps_menu_info(const char* level);
const void* t7_usermaps_name_text(const char* key);
const char* t7_usermaps_file_path(const char* name);
uint32_t t7_usermaps_bank_ids(const uint32_t** ids);
bool t7_usermaps_picture(const char* name, const char* file, char* out, size_t size);
bool t7_usermaps_video(const char* name, const char* file, char* out, size_t size);
int t7_usermaps_pc_sources();
const char* t7_usermaps_pc_source(int index, const char** path);
int t7_usermaps_pc_sources_handle();

inline constexpr int T7_USERMAP_UNKNOWN = 0;
inline constexpr int T7_USERMAP_CHECKING = 1;
inline constexpr int T7_USERMAP_BROKEN = 2;
inline constexpr int T7_USERMAP_READY = 3;

int t7_usermaps_state(const char* name, char* reason, size_t size);
