#pragma once

#include <stddef.h>
#include <stdint.h>

struct gsc_output_t
{
    uint8_t* bytecode;
    size_t   bytecode_size;
    uint8_t* stack;
    size_t   stack_size;
    int      functions;
};

using gsc_read_text_t = bool (*)(const char* path, char** text, size_t* size);
using gsc_read_binary_t = bool (*)(const char* name, gsc_output_t* out);

bool gsc_ready();
void gsc_set_readers(gsc_read_text_t text, gsc_read_binary_t binary);
bool gsc_unpack(const uint8_t* data, size_t size, gsc_output_t* out);
bool gsc_zlib_pack(const uint8_t* data, size_t size, uint8_t** out, size_t* out_size);
bool gsc_zlib_unpack(const uint8_t* data, size_t size, size_t expected, uint8_t** out);
bool gsc_compile(const char* name, const char* source, size_t length, gsc_output_t* out, char* error, size_t error_size);
void gsc_output_free(gsc_output_t* out);
