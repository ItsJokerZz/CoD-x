#pragma once

inline constexpr char CONNECT_COMMAND[] = "connect";
inline constexpr size_t CONNECT_DATAGRAM_MAX = 4096;

bool connect_unwrap(const void* datagram, size_t size, console_args_t* out);

bool connect_build_proto(const char* info, size_t info_size, const void* key, size_t key_size, const void* signature, size_t signature_size, uint8_t* out, size_t capacity, size_t* size);
