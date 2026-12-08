#pragma once

inline constexpr size_t KEYBOARD_TEXT_MAX = 256;

bool keyboard_open(const char* title, const char* initial, char* out, size_t size, const volatile int* cancel);
