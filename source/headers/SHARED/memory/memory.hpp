#pragma once

inline constexpr uintptr_t USER_ADDRESS_MIN = 0x10000;
inline constexpr uintptr_t USER_ADDRESS_END = 0x0000800000000000ull;

inline uint64_t g_execStart = 0;
inline uint64_t g_execEnd = 0;
inline uint64_t g_moduleEnd = 0;

uint64_t get_base_address();
uintptr_t readable_end(uintptr_t address);
bool has_text(uintptr_t address, const char* text);
bool read_text(char* out, size_t size, uintptr_t address);

bool valid_address(uint64_t address);
bool readable(uintptr_t address, size_t size);
bool writable(uintptr_t address, size_t size);
bool unprotect(uintptr_t address, size_t size);
void* map_near(uintptr_t anchor, size_t size, int prot);
void copy_from_gpu(void* destination, const void* source, size_t size);

inline constexpr size_t PATTERN_MAX = 64;

struct pattern_t
{
    uint8_t bytes[PATTERN_MAX];
    uint8_t mask[PATTERN_MAX];
    size_t  size;
};

bool pattern_parse(const char* text, pattern_t& pattern);
bool pattern_match(uintptr_t address, const pattern_t& pattern);
bool pattern_match(uintptr_t address, const char* text);
bool bytes_match(uintptr_t address, const void* expected, size_t size);
size_t bytes_format(uintptr_t address, size_t size, char* out, size_t capacity);
