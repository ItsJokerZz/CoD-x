#pragma once

bool t7_lua_install();
bool t7_lua_dvar(const char* name, const char* value);
bool t7_lua_menus(bool show);
bool t7_lua_mouse_ready();
bool t7_lua_locked(void (*call)(void*), void* context);
bool t7_lua_run(const char* source);
bool t7_lua_run_cached(const char* source, const char* chunk);
void t7_lua_frame();
uintptr_t t7_lua_state();
bool t7_lua_try_lock();
void t7_lua_unlock();
bool t7_lua_exec_on(uintptr_t state, const char* source, const char* chunk);
bool t7_lua_exec(const char* source, const char* chunk);
bool t7_lua_exec_cached(const char* source, const char* chunk);
void t7_lua_drain_log();
void t7_lua_explain(const char* message);
const char* t7_lua_loading_source();
const char* t7_lua_custom_menus_source();
void t7_custom_menus_prepare(uintptr_t state);
void t7_custom_menus_install();
const char* t7_lua_last_file();
void t7_lua_scripts_frame(uintptr_t state);
void t7_lua_errors_install();
void t7_lua_files_install();
void t7_loading_movie_install();
void t7_intro_skip_poll();
void t7_motd_day_frame();
