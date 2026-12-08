#pragma once

inline constexpr size_t PASSWORD_REQUEST_MAX = 256;

using password_join_t = bool (*)(const char* address, const char* password, const void* request);

bool password_ask(const char* address, password_join_t join, const void* request, size_t size);
void password_forget(const char* address);
