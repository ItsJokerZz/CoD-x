#pragma once

bool iw_sealed_load(const char* tag, const char* file, const char* label, uint32_t version, void* out, size_t size);
bool iw_sealed_save(const char* tag, const char* file, const char* label, const void* data, size_t size);
void iw_sealed_remove(const char* file);
