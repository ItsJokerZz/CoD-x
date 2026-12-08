#pragma once

bool https_get(const char* url, void* out, size_t capacity, size_t* size);
void https_shutdown();
