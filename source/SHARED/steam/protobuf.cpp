#include "includes.hpp"

static constexpr int VARINT_MAX = 10;

void proto_raw(proto_out_t* out, const void* data, size_t size)
{
    if (out->capacity - out->size < size)
    {
        out->full = true;
        return;
    }

    if (size)
        memcpy(out->data + out->size, data, size);

    out->size += size;
}

static void varint(proto_out_t* out, uint64_t value)
{
    uint8_t bytes[VARINT_MAX];
    size_t size = 0;

    do
    {
        bytes[size++] = (uint8_t)((value & 127) | (value > 127 ? 128 : 0));
        value >>= 7;
    } while (value);

    proto_raw(out, bytes, size);
}

void proto_number(proto_out_t* out, uint32_t id, uint64_t value)
{
    varint(out, (uint64_t)id << 3 | PROTO_VARINT);
    varint(out, value);
}

void proto_fixed64(proto_out_t* out, uint32_t id, uint64_t value)
{
    varint(out, (uint64_t)id << 3 | PROTO_FIXED64);
    proto_raw(out, &value, sizeof(value));
}

void proto_bytes(proto_out_t* out, uint32_t id, const void* data, size_t size)
{
    varint(out, (uint64_t)id << 3 | PROTO_BYTES);
    varint(out, size);
    proto_raw(out, data, size);
}

void proto_text(proto_out_t* out, uint32_t id, const char* text)
{
    proto_bytes(out, id, text, strlen(text));
}

static bool read_varint(proto_in_t* in, uint64_t* out)
{
    uint64_t value = 0;

    for (int i = 0; i < VARINT_MAX && in->at < in->end; ++i)
    {
        const uint8_t byte = *in->at++;

        value |= (uint64_t)(byte & 127) << (7 * i);

        if (!(byte & 128))
        {
            *out = value;
            return true;
        }
    }

    return false;
}

bool proto_next(proto_in_t* in, proto_field_t* field)
{
    uint64_t key = 0;

    if (in->at >= in->end || !read_varint(in, &key))
        return false;

    field->id = (uint32_t)(key >> 3);
    field->type = (int)(key & 7);
    field->value = 0;
    field->data = nullptr;
    field->size = 0;

    if (field->type == PROTO_VARINT)
        return read_varint(in, &field->value);

    uint64_t size = field->type == PROTO_FIXED64 ? 8 : 4;

    if (field->type == PROTO_BYTES)
    {
        if (!read_varint(in, &size))
            return false;
    }
    else if (field->type != PROTO_FIXED64 && field->type != PROTO_FIXED32)
    {
        return false;
    }

    if (size > (uint64_t)(in->end - in->at))
        return false;

    field->data = in->at;
    field->size = (size_t)size;
    in->at += size;

    if (field->type != PROTO_BYTES)
        memcpy(&field->value, field->data, field->size);

    return true;
}

bool proto_find(const uint8_t* data, size_t size, uint32_t id, proto_field_t* field)
{
    proto_in_t in = { data, data + size };

    while (proto_next(&in, field))
        if (field->id == id)
            return true;

    return false;
}

uint64_t proto_find_number(const uint8_t* data, size_t size, uint32_t id, uint64_t fallback)
{
    proto_field_t field;

    return proto_find(data, size, id, &field) ? field.value : fallback;
}
