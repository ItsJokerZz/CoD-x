#pragma once

inline constexpr size_t KEYBOARD_TEXT_MAX = 256;

enum class keyboard_kind : uint8_t
{
    Text,
    Password,
    Exact
};

bool keyboard_open(const char* title, const char* initial, char* out, size_t size, const volatile int* cancel, keyboard_kind kind = keyboard_kind::Text);
bool keyboard_opened();
