#pragma once

inline constexpr int T7_MODS_MAX = 24;
inline constexpr size_t T7_MOD_NAME = 64;
inline constexpr size_t T7_MODS_TEXT = 1024;
inline constexpr size_t T7_MODS_WIRE = 320;
inline constexpr char T7_MODS_DVAR[] = "codx_mod";
inline constexpr char T7_MODS_SEPARATOR = '|';

struct t7_mod_list_t
{
    char names[T7_MODS_MAX][T7_MOD_NAME];
    int  count;
};

void t7_mods_parse(const char* text, t7_mod_list_t* list);
bool t7_mods_write(const t7_mod_list_t& list, char* out, size_t size);
bool t7_mods_add(t7_mod_list_t* list, const char* name);
bool t7_mods_remove(t7_mod_list_t* list, const char* name);
bool t7_mods_has(const t7_mod_list_t& list, const char* name);
bool t7_mods_same(const t7_mod_list_t& a, const t7_mod_list_t& b);
void t7_mods_chosen(t7_mod_list_t* list);
void t7_mods_choose(const t7_mod_list_t& list);
void t7_mods_share(char* out, size_t size);
void t7_mods_clean(char* text, size_t size);
void t7_mods_shown(const char* text, char* out, size_t size);
void t7_mod_menus_install();
void t7_mod_menus_frame();
void t7_mod_menus_restart();
void t7_mod_menus_started();
