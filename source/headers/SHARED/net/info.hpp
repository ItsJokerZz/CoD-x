#pragma once

inline constexpr char INFO_SEPARATOR = '\\';

bool info_valid_token(const char* text);

bool info_find(const char* info, size_t size, const char* key, const char** value, size_t* value_size);
bool info_get(const char* info, size_t size, const char* key, char* out, size_t out_size);
bool info_equals(const char* info, size_t size, const char* key, const char* expected);
bool info_get_int(const char* info, size_t size, const char* key, int64_t min, int64_t max, int64_t* out);
bool info_set(const char* info, size_t size, const char* key, const char* value, char* out, size_t out_size);

inline int info_int(const char* info, size_t size, const char* key, int fallback)
{
    int64_t value = 0;

    return info_get_int(info, size, key, INT32_MIN, INT32_MAX, &value) ? (int)value : fallback;
}
