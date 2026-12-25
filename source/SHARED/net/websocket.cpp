#include "includes.hpp"

static constexpr uint8_t FRAME_LAST = 0x80;
static constexpr uint8_t FRAME_MASKED = 0x80;
static constexpr uint8_t KIND_BINARY = 2;
static constexpr uint8_t KIND_CLOSE = 8;
static constexpr uint8_t KIND_PING = 9;
static constexpr uint8_t KIND_PONG = 10;
static constexpr size_t SEND_MAX = 4096;
static constexpr size_t CONTROL_MAX = 125;
static constexpr size_t ANSWER_MAX = 4096;
static constexpr size_t KEY_SIZE = 16;
static constexpr size_t KEY_TEXT = 25;

static bool read_exact(websocket_t* ws, void* out, size_t size)
{
    uint8_t* bytes = (uint8_t*)out;

    while (size)
    {
        const int got = tls_read(&ws->tls, bytes, size);

        if (got <= 0)
            return false;

        bytes += got;
        size -= (size_t)got;
    }

    return true;
}

static bool send_frame(websocket_t* ws, uint8_t kind, const void* data, size_t size)
{
    uint8_t frame[SEND_MAX + 8];
    uint8_t mask[4];
    size_t at = 0;

    if (size > SEND_MAX || !random_bytes(mask, sizeof(mask)))
        return false;

    frame[at++] = FRAME_LAST | kind;

    if (size <= CONTROL_MAX)
    {
        frame[at++] = (uint8_t)(FRAME_MASKED | size);
    }
    else
    {
        frame[at++] = FRAME_MASKED | 126;
        frame[at++] = (uint8_t)(size >> 8);
        frame[at++] = (uint8_t)size;
    }

    memcpy(frame + at, mask, sizeof(mask));
    at += sizeof(mask);

    for (size_t i = 0; i < size; ++i)
        frame[at++] = (uint8_t)(((const uint8_t*)data)[i] ^ mask[i % sizeof(mask)]);

    return tls_write(&ws->tls, frame, at);
}

static void make_key(char out[KEY_TEXT])
{
    uint8_t bytes[KEY_SIZE] = {};

    random_bytes(bytes, sizeof(bytes));
    base64_text(bytes, sizeof(bytes), out, KEY_TEXT);
}

static bool upgrade(websocket_t* ws, const char* host, const char* path)
{
    char text[ANSWER_MAX];
    char key[KEY_TEXT];

    make_key(key);

    const int size = snprintf(text, sizeof(text), "GET %s HTTP/1.1\r\nHost: %s\r\nUpgrade: websocket\r\nConnection: Upgrade\r\nSec-WebSocket-Key: %s\r\nSec-WebSocket-Version: 13\r\n\r\n", path, host, key);

    if (size <= 0 || (size_t)size >= sizeof(text) || !tls_write(&ws->tls, text, (size_t)size))
        return false;

    for (size_t at = 0; at + 1 < sizeof(text); ++at)
    {
        if (!read_exact(ws, text + at, 1))
            return false;

        text[at + 1] = 0;

        if (at >= 3 && !memcmp(text + at - 3, "\r\n\r\n", 4))
            return !strncmp(text, "HTTP/1.1 101", 12);
    }

    return false;
}

websocket_t* websocket_open(const char* host, uint16_t port, const char* path, size_t message_max, net_stop_t stopped, bool checked)
{
    websocket_t* const ws = (websocket_t*)codx_malloc(sizeof(websocket_t));

    if (!ws)
        return nullptr;

    memset(ws, 0, sizeof(*ws));
    ws->tls.socket = -1;
    ws->message = (uint8_t*)codx_malloc(message_max);
    ws->capacity = message_max;
    ws->open = ws->message && tls_open(&ws->tls, host, port, true, stopped, checked);

    if (ws->open && upgrade(ws, host, path))
        return ws;

    websocket_close(ws);

    return nullptr;
}

bool websocket_send(websocket_t* ws, const void* data, size_t size)
{
    return send_frame(ws, KIND_BINARY, data, size);
}

bool websocket_receive(websocket_t* ws, const uint8_t** data, size_t* size)
{
    size_t held = 0;

    for (;;)
    {
        uint8_t head[2];
        uint8_t wide[8];

        if (!read_exact(ws, head, sizeof(head)) || (head[1] & FRAME_MASKED))
            return false;

        const uint8_t kind = head[0] & 15;
        uint64_t length = head[1];

        if (length >= 126)
        {
            const size_t bytes = length == 126 ? 2 : 8;

            if (!read_exact(ws, wide, bytes))
                return false;

            length = 0;

            for (size_t i = 0; i < bytes; ++i)
                length = (length << 8) | wide[i];
        }

        if (kind >= KIND_CLOSE)
        {
            uint8_t control[CONTROL_MAX];

            if (length > sizeof(control) || !read_exact(ws, control, (size_t)length) || kind == KIND_CLOSE)
                return false;

            if (kind == KIND_PING && !send_frame(ws, KIND_PONG, control, (size_t)length))
                return false;

            continue;
        }

        if (length > ws->capacity - held || !read_exact(ws, ws->message + held, (size_t)length))
            return false;

        held += (size_t)length;

        if (!(head[0] & FRAME_LAST))
            continue;

        *data = ws->message;
        *size = held;

        return true;
    }
}

void websocket_close(websocket_t* ws)
{
    if (!ws)
        return;

    if (ws->open)
    {
        send_frame(ws, KIND_CLOSE, "", 0);
        tls_close(&ws->tls);
    }

    codx_free(ws->message);
    codx_free(ws);
}
