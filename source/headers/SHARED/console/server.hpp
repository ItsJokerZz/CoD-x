#pragma once

using server_runner_t = void (*)(const console_args_t& args);

bool iw_server_install();
void iw_server_frame();
bool iw_server_ready();
bool iw_cheat_refused(const char* line);
void iw_server_queue(const console_args_t& args);
void iw_server_set_runner(server_runner_t runner);

bool iw_server_match();
bool iw_server_cheats();
bool iw_server_player(int slot);
bool iw_server_forward(const char* line);
void iw_server_forward_second(const char* line);
void iw_server_send(int slot, const char* text);

void iw_server_status(const console_args_t& args);
void iw_server_clientkick(const console_args_t& args);
void iw_server_kick(const console_args_t& args);
void iw_server_say(const console_args_t& args);
void iw_server_say_team(const console_args_t& args);
void iw_server_tell(const console_args_t& args);
void iw_server_map(const console_args_t& args);
void iw_server_map_restart(const console_args_t& args);
void iw_server_map_rotate(const console_args_t& args);
void iw_server_spawn_bot(const console_args_t& args);
void iw_server_remove_bot(const console_args_t& args);
