#pragma once

using console_known_t = bool (*)(const char* name);

void console_answer_queue(const char* command);
void console_answer_frame(console_known_t is_command);
