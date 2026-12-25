#pragma once

inline constexpr int PROTO_VARINT = 0;
inline constexpr int PROTO_FIXED64 = 1;
inline constexpr int PROTO_BYTES = 2;
inline constexpr int PROTO_FIXED32 = 5;

struct proto_out_t
{
    uint8_t* data;
    size_t   capacity;
    size_t   size;
    bool     full;
};

struct proto_in_t
{
    const uint8_t* at;
    const uint8_t* end;
};

struct proto_field_t
{
    uint32_t       id;
    int            type;
    uint64_t       value;
    const uint8_t* data;
    size_t         size;
};

void proto_raw(proto_out_t* out, const void* data, size_t size);
void proto_number(proto_out_t* out, uint32_t id, uint64_t value);
void proto_fixed64(proto_out_t* out, uint32_t id, uint64_t value);
void proto_bytes(proto_out_t* out, uint32_t id, const void* data, size_t size);
void proto_text(proto_out_t* out, uint32_t id, const char* text);

bool proto_next(proto_in_t* in, proto_field_t* field);
bool proto_find(const uint8_t* data, size_t size, uint32_t id, proto_field_t* field);
uint64_t proto_find_number(const uint8_t* data, size_t size, uint32_t id, uint64_t fallback);
