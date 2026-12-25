#pragma once

using t7_line_t = bool (*)(const console_args_t& args, const char* text);

void t7_command(const char* name, console_handler_t handler);
void t7_command_hidden(const char* name, console_handler_t handler);
void t7_command_line(const char* name, t7_line_t handler);
void t7_command_dvar(const char* name, t7_line_t handler);
void t7_command_game(const char* name);

void t7_command_lines(void (*each)(const char* name, void* user), void* user);

bool t7_commands_run(const char* line);
bool t7_commands_run_as(const char* line, int player);
void t7_commands_add_to_game();
