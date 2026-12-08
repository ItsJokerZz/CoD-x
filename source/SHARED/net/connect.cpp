#include "includes.hpp"

static constexpr char PREFIX[] = "connect ";
static constexpr size_t PREFIX_SIZE = sizeof(PREFIX) - 1;
static constexpr size_t VARINT_MAX = 10;
static constexpr uint8_t FIELD_INFO = 1;
static constexpr uint8_t FIELD_KEY = 2;
static constexpr uint8_t FIELD_SIGNATURE = 3;
static constexpr uint8_t WIRE_LENGTH_DELIMITED = 2;

static size_t pb_varint(uint8_t* out, uint64_t value)
{
    size_t used = 0;

    do
    {
        uint8_t byte = (uint8_t)(value & 0x7F);

        value >>= 7;

        if (value)
            byte |= 0x80;

        out[used++] = byte;
    }
    while (value);

    return used;
}

static bool pb_bytes(uint8_t* out, size_t capacity, size_t* used, uint8_t field, const void* data, size_t size)
{
    uint8_t header[1 + VARINT_MAX];
    size_t header_size = 0;

    header[header_size++] = (uint8_t)((field << 3) | WIRE_LENGTH_DELIMITED);
    header_size += pb_varint(header + header_size, size);

    if (*used > capacity || header_size > capacity - *used || size > capacity - *used - header_size)
        return false;

    memcpy(out + *used, header, header_size);
    *used += header_size;
    memcpy(out + *used, data, size);
    *used += size;

    return true;
}

static bool pb_read_varint(const uint8_t* data, size_t size, size_t* at, uint64_t* value)
{
    *value = 0;

    for (int shift = 0; *at < size && shift < 64; shift += 7)
    {
        const uint8_t byte = data[(*at)++];
        *value |= (uint64_t)(byte & 0x7F) << shift;

        if (!(byte & 0x80))
            return true;
    }

    return false;
}

static bool proto_info(const char** text, size_t* length)
{
    const uint8_t* const data = (const uint8_t*)*text + PREFIX_SIZE;
    const size_t size = *length - PREFIX_SIZE;
    size_t at = 0;

    while (at < size)
    {
        uint64_t tag = 0;
        uint64_t field_size = 0;

        if (!pb_read_varint(data, size, &at, &tag) || (tag & 7) != WIRE_LENGTH_DELIMITED || !pb_read_varint(data, size, &at, &field_size) || field_size > size - at)
            return false;

        if ((tag >> 3) == FIELD_INFO)
        {
            *text = (const char*)data + at;
            *length = (size_t)field_size;
            return *length >= PREFIX_SIZE && !memcmp(*text, PREFIX, PREFIX_SIZE);
        }

        at += (size_t)field_size;
    }

    return false;
}

bool connect_unwrap(const void* datagram, size_t size, console_args_t* out)
{
    if (out)
        out->argc = 0;

    if (!datagram || !out || size > CONNECT_DATAGRAM_MAX || size < NET_OOB_HEADER + PREFIX_SIZE)
        return false;

    const uint8_t* bytes = (const uint8_t*)datagram;

    for (size_t i = 0; i < NET_OOB_HEADER; ++i)
        if (bytes[i] != 0xFF)
            return false;

    const char* text = (const char*)bytes + NET_OOB_HEADER;
    size_t length = size - NET_OOB_HEADER;

    if (memcmp(text, PREFIX, PREFIX_SIZE) != 0)
        return false;

    if (length > PREFIX_SIZE && (uint8_t)text[PREFIX_SIZE] == ((FIELD_INFO << 3) | WIRE_LENGTH_DELIMITED) && !proto_info(&text, &length))
        return false;

    while (length && text[length - 1] == 0)
        --length;

    if (memchr(text, 0, length))
        return false;

    char line[CONSOLE_LINE_MAX];

    if (length >= sizeof(line))
        return false;

    memcpy(line, text, length);
    line[length] = 0;

    if (!console_tokenize(line, out) || out->argc < 2)
    {
        out->argc = 0;
        return false;
    }

    return true;
}

bool connect_build_proto(const char* info, size_t info_size, const void* key, size_t key_size, const void* signature, size_t signature_size, uint8_t* out, size_t capacity, size_t* size)
{
    if (size)
        *size = 0;

    if (!info || !key || !signature || !out || !size || !info_size || !key_size || !signature_size)
        return false;

    const size_t header = net_oob_build((char*)out, capacity, CONNECT_COMMAND, ' ', nullptr, 0);

    if (!header)
        return false;

    size_t used = header;

    if (!pb_bytes(out, capacity, &used, FIELD_INFO, info, info_size) ||
        !pb_bytes(out, capacity, &used, FIELD_KEY, key, key_size) ||
        !pb_bytes(out, capacity, &used, FIELD_SIGNATURE, signature, signature_size))
        return false;

    *size = used;
    return true;
}
