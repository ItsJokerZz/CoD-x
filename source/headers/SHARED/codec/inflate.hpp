#pragma once

bool inflate_raw(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, size_t* written);
bool gzip_unpack(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, size_t* written);
bool zip_first_size(const uint8_t* in, size_t in_size, size_t* size);
bool zip_first(const uint8_t* in, size_t in_size, uint8_t* out, size_t out_size, size_t* written);
