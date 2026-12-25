#pragma once

#include <stddef.h>
#include <stdint.h>

inline constexpr int LOG_KIND_PRINT = 0;
inline constexpr int LOG_KIND_ERROR = 1;
inline constexpr int LOG_KIND_CONSOLE = 2;
inline constexpr int LOG_KIND_WARNING = 4;
inline constexpr int LOG_KIND_INFO = 5;

void log_error(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));
void log_warning(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));
void log_info(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));
void log_strict(const char* tag, const char* format, ...) __attribute__((format(printf, 2, 3)));
void log_command(const char* command);
void log_console(const char* text);

void log_set_strict(bool enabled);
bool log_strict_enabled();

void log_block(const char* text, size_t size);
void log_flush();
void log_hold_thread(bool hold);
void log_engine_print(const char* format, int level, int channel, void* args);

void log_ring_add(int kind, const char* text);
void log_ring_clear();
size_t log_ring_read(uint32_t since, char* out, size_t capacity);
