#pragma once

size_t der_integer(uint8_t* out, size_t capacity, const uint8_t* value, size_t size);
size_t der_sequence(uint8_t* out, size_t capacity, const uint8_t* body, size_t body_size);
