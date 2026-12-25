#pragma once

inline constexpr size_t IW_REQUEST_TEXT = 1024;

void iw_request_publish(const char* name, const char* value);
bool iw_request_take(uintptr_t* handle, const char* name, char* value, size_t size);
void iw_request_publish_owned(const char* format, const uint32_t* owned, int32_t count, int32_t* chunks);
