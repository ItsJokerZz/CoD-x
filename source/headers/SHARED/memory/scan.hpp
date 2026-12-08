#pragma once

inline constexpr size_t FUNCTION_BACK_DEFAULT = 0x1000;
inline constexpr size_t CALLEE_WINDOW_DEFAULT = 0x40;
inline constexpr size_t TAIL_LENGTH_DEFAULT = 0x400;
inline constexpr size_t TAIL_NEAR_DEFAULT = 0x20000;
inline constexpr size_t FIRST_LENGTH_DEFAULT = 0x40;

struct scan_range_t
{
    uintptr_t start;
    uintptr_t end;
};

scan_range_t scan_code();
scan_range_t scan_module();

uintptr_t scan_pattern(const char* text, const scan_range_t& range);
uintptr_t scan_pattern(const char* text);
uintptr_t scan_pattern_tolerant(const char* text, const scan_range_t& range);
uintptr_t scan_pattern_tolerant(const char* text);

int scan_strings(const char* text, bool ignore_case, const scan_range_t& range, uintptr_t* out, int max);
uintptr_t scan_string(const char* text, bool ignore_case = false);

int scan_xrefs(uintptr_t target, uintptr_t* out, int max);
uintptr_t scan_string_xref(const char* text, bool ignore_case = false);

uintptr_t function_start(uintptr_t address, size_t max_back = FUNCTION_BACK_DEFAULT);
uintptr_t call_target(uintptr_t instruction);
uintptr_t callee_after_string(const char* text, size_t window = CALLEE_WINDOW_DEFAULT);
uintptr_t tail_callee(uintptr_t function, size_t max_length = TAIL_LENGTH_DEFAULT, size_t near_window = TAIL_NEAR_DEFAULT);
uintptr_t first_callee(uintptr_t function, size_t max_length = FIRST_LENGTH_DEFAULT);

