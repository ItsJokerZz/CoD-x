#pragma once

struct websocket_t
{
    tls_t    tls;
    bool     open;
    uint8_t* message;
    size_t   capacity;
};

websocket_t* websocket_open(const char* host, uint16_t port, const char* path, size_t message_max, net_stop_t stopped, bool checked = false);
bool websocket_send(websocket_t* ws, const void* data, size_t size);
bool websocket_receive(websocket_t* ws, const uint8_t** data, size_t* size);
void websocket_close(websocket_t* ws);
