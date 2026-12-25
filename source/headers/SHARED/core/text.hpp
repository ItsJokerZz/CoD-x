#pragma once

inline char ascii_lower(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c + ('a' - 'A')) : c;
}

inline char ascii_upper(char c)
{
    return c >= 'a' && c <= 'z' ? (char)(c - ('a' - 'A')) : c;
}

inline bool is_whitespace(char c)
{
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

inline bool is_line_blank(char c)
{
    return c == ' ' || c == '\t' || c == '\r';
}

inline bool is_ascii_space(char c)
{
    return c == ' ' || (c >= '\t' && c <= '\r');
}

inline char path_fold(char c)
{
    return c == '\\' ? '/' : ascii_lower(c);
}

bool str_equals_nocase(const char* a, const char* b);
bool path_equals_nocase(const char* a, const char* b);
bool str_starts_with_nocase(const char* text, const char* prefix);
bool str_contains_nocase(const char* text, const char* needle);
const char* text_keep(const char* text, size_t length);
size_t str_copy(char* out, size_t size, const char* text);
void error_text(char* error, size_t size, const char* format, ...) __attribute__((format(printf, 3, 4)));
size_t name_filter(char* out, size_t size, const char* text, size_t max_chars, bool keep_space);

bool parse_int(const char* text, int64_t min, int64_t max, int64_t* out);
bool parse_bool(const char* text, bool* out);
int hex_digit(char c);
bool parse_bool_or(const char* text, bool fallback);

uint32_t fnv1a(const void* data, size_t size);
uint64_t fnv1a64(const void* data, size_t size);

size_t text_visible_length(const char* text);

bool base64_text(const uint8_t* data, size_t size, char* out, size_t capacity);
