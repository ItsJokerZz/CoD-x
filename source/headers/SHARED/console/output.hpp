#pragma once

void output_zone_loading(const char* name);
void output_zone_loading(const char* name, int priority);
void output_zone_loaded(const char* name, int milliseconds);
void output_zone_failed(const char* name);
void output_zone_unloading(const char* name);
void output_zone_unloaded(const char* name);
void output_xpaks_added(const char* zone, int milliseconds);
void output_xpak_added(const char* name, uint32_t items);
void output_xpak_empty(const char* path);
void output_xpak_removed(const char* name);
void output_common_loading();
void output_asset_waited(const char* type, const char* name, int milliseconds);
void output_asset_missing(const char* type, const char* name);
void output_asset_missing_waited(const char* name, int milliseconds);
void output_asset_redundant(const char* type, const char* name, const char* zone, const char* loading);

void output_sounds_loading(const char* zone);
void output_sounds_loaded(const char* zone, int milliseconds);
void output_bank_adding(const char* name, int priority, bool patch);
void output_bank_removing(int slot, const char* name, bool patch);
void output_bank_state(const char* name, bool patch, int before, int after);
void output_bank_entries(const char* path, uint32_t count);
void output_bank_entries_failed(const char* path);
void output_bank_loaded(const char* path, uint64_t entries, uint64_t data);

void output_weapon_unknown(const char* function, const char* name);
void output_dvar_invalid(const char* name, const char* value, const char* domain);
void output_game_starting(const char* date);
void output_game_started();
void output_game_shutdown(int free_scripts);
void output_gametype(const char* name, const char* script);
void output_category(const char* name);
void output_playlist_config(const char* config, const char* playlist);
void output_playlist_invalid(int line, int playlist);
void output_configstring(int index, const char* text);

void output_exec(const char* file);
void output_exec_fastfile(const char* file);
void output_exec_failed(const char* file);
void output_unknown_command(const char* name);

void output_script_loading(const char* name);
void output_script_loaded(const char* name, const char* function);
void output_script_running(const char* name, const char* function);
void output_script_error(const char* name, const char* error);

void output_mod_loading(const char* path);
void output_mod_unloading(const char* path);
void output_mod_changing(const char* name);
void output_mod_starting(const char* name);
void output_mod_reset(const char* name);
void output_mod_done(const char* name);
void output_search_paths(const char* language, const char* const* paths, int count);
void output_usermap(const char* name);

void output_map_starting(const char* map);
void output_map_restarting(const char* map);
void output_connecting(const char* address);
void output_connect_failed();
void output_server_started();
void output_server_shutdown();
