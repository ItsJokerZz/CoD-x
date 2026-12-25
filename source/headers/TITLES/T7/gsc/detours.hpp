#pragma once

#include <stddef.h>
#include <stdint.h>

using t7_script_loader_t = void (*)(int instance, const char* name);

bool t7_detours_install();
uint32_t t7_detours_start(const uint8_t* data, uint32_t length, uint32_t* count);
uint32_t t7_detours_tail_size(uint32_t count);
void t7_detours_write_tail(uint8_t* tail, const uint8_t* data, uint32_t count);
void t7_detours_note(const char* name, uintptr_t tree);
void t7_detours_collect(int instance);
void t7_detours_load(int instance, t7_script_loader_t load);
