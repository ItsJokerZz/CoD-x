#pragma once

#include <stddef.h>
#include <stdint.h>

bool t7_zonepage_open(const char* path, uint64_t zone_size, size_t pool_bytes, uint8_t** zone, char* error, size_t error_size);
void t7_zonepage_close();
bool t7_zonepage_owns(const void* address);
const char* t7_zonepage_error();
bool t7_zonepage_fault(int signal, uint64_t fault, uint64_t rip, uint64_t rsp);
