#include "includes.hpp"

static constexpr size_t SHORT_LENGTH_MAX = 127;
static constexpr size_t LONG_LENGTH_MAX = 255;

size_t der_integer(uint8_t* out, size_t capacity, const uint8_t* value, size_t size)
{
    if (!out || !value || !size || size > SHORT_LENGTH_MAX - 1)
        return 0;

    size_t start = 0;

    while (start + 1 < size && !value[start])
        ++start;

    const size_t content = size - start;
    const size_t pad = (value[start] & 0x80) ? 1 : 0;
    const size_t total = 2 + pad + content;

    if (total > capacity)
        return 0;

    out[0] = 0x02;
    out[1] = (uint8_t)(content + pad);

    if (pad)
        out[2] = 0x00;

    memcpy(out + 2 + pad, value + start, content);

    return total;
}

size_t der_sequence(uint8_t* out, size_t capacity, const uint8_t* body, size_t body_size)
{
    if (!out || (!body && body_size) || body_size > LONG_LENGTH_MAX)
        return 0;

    const size_t header = body_size <= SHORT_LENGTH_MAX ? 2 : 3;

    if (header + body_size > capacity)
        return 0;

    out[0] = 0x30;

    if (header == 3)
        out[1] = 0x81;

    out[header - 1] = (uint8_t)body_size;

    if (body_size)
        memcpy(out + header, body, body_size);

    return header + body_size;
}
