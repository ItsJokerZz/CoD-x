#pragma once

struct iw_wire_t
{
    uintptr_t      imp_sceNetRecvfrom;
    uintptr_t      imp_sendto;
    uintptr_t      sockets[2];
    uint8_t        trailer_mark;
    iw_join_keys_t keys;
    void (*sequence_sent)();
};

bool iw_wire_install(const iw_wire_t* wire);
