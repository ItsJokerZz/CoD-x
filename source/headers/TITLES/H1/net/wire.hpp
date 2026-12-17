#pragma once

struct h1_netadr_t
{
    int32_t  type;
    uint8_t  ip[4];
    uint16_t port;
    uint16_t pad;
    int32_t  local_net_id;
    int32_t  handle;
};

static_assert(sizeof(h1_netadr_t) == 20, "netadr");

bool h1_wire_install();
bool h1_wire_open(const net_adr_t& target, h1_netadr_t* peer);
void h1_wire_close();
int h1_wire_receive(void* buffer, size_t capacity);
