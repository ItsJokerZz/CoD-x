#pragma once

bool t7_connect_build(const uint8_t* body, size_t body_size, const uint8_t* challenge, size_t challenge_size, const char* name, const char* password, uint8_t* out, size_t capacity, size_t* size);
