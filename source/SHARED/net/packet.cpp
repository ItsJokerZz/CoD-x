#include "includes.hpp"

static bool ends_command(char c)
{
    return c == ' ' || c == '\n' || c == 0;
}

static bool has_oob_header(const uint8_t* bytes)
{
    return bytes[0] == 0xFF && bytes[1] == 0xFF && bytes[2] == 0xFF && bytes[3] == 0xFF;
}

bool net_oob_parse(const void* data, size_t size, net_oob_t* out)
{
    const uint8_t* bytes = (const uint8_t*)data;

    if (!bytes || !out || size <= NET_OOB_HEADER || !has_oob_header(bytes))
        return false;

    const char* text = (const char*)bytes + NET_OOB_HEADER;
    const size_t room = size - NET_OOB_HEADER;
    size_t length = 0;

    while (length < room && !ends_command(text[length]))
        ++length;

    if (!length)
        return false;

    const size_t consumed = length < room ? length + 1 : length;

    out->command = text;
    out->command_size = length;
    out->payload = text + consumed;
    out->payload_size = room - consumed;

    return true;
}

size_t net_oob_build(char* out, size_t out_size, const char* command, char separator, const void* data, size_t data_size)
{
    if (!out || !command || !command[0] || !ends_command(separator))
        return 0;

    if (strchr(command, ' ') || strchr(command, '\n'))
        return 0;

    if (data_size && (!data || data_size > out_size))
        return 0;

    const size_t command_size = strlen(command);

    if (command_size > out_size || NET_OOB_HEADER + command_size + 1 + data_size > out_size)
        return 0;

    memset(out, 0xFF, NET_OOB_HEADER);
    memcpy(out + NET_OOB_HEADER, command, command_size);
    out[NET_OOB_HEADER + command_size] = separator;

    if (data_size)
        memcpy(out + NET_OOB_HEADER + command_size + 1, data, data_size);

    return NET_OOB_HEADER + command_size + 1 + data_size;
}

bool netchan_peek(const void* data, size_t size, bool from_client, netchan_header_t* out)
{
    const uint8_t* bytes = (const uint8_t*)data;

    if (!bytes || !out || size < (from_client ? 6u : 4u))
        return false;

    const uint32_t raw = (uint32_t)bytes[0] | ((uint32_t)bytes[1] << 8) | ((uint32_t)bytes[2] << 16) | ((uint32_t)bytes[3] << 24);

    if (raw == 0xFFFFFFFFu)
        return false;

    out->sequence = raw & ~NETCHAN_FRAGMENT_BIT;
    out->fragment = (raw & NETCHAN_FRAGMENT_BIT) != 0;
    out->qport = from_client ? (uint16_t)((uint32_t)bytes[4] | ((uint32_t)bytes[5] << 8)) : 0;

    return true;
}

bool net_is_oob(const void* data, size_t size)
{
    return data && size >= NET_OOB_HEADER && has_oob_header((const uint8_t*)data);
}

uint16_t net_checksum(const void* data, size_t size)
{
    const uint8_t* bytes = (const uint8_t*)data;
    uint64_t sum = 0;
    size_t i = 0;

    for (; bytes && i + 1 < size; i += 2)
        sum += ((uint32_t)bytes[i] << 8) | bytes[i + 1];

    if (bytes && i < size)
        sum += bytes[i];

    while (sum >> 16)
        sum = (sum & 0xFFFF) + (sum >> 16);

    return (uint16_t)~sum;
}
