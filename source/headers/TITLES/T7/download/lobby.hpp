#pragma once

struct t7_lobby_host_t
{
    uint8_t ip[4];
    bool    known;
    char    map[64];
    char    mods[T7_MODS_WIRE];
};

bool t7_lobby_install();
void t7_lobby_frame();
void t7_lobby_packet(const uint8_t ip[4], const uint8_t* data, size_t size);
bool t7_lobby_guest(t7_lobby_host_t* host);
bool t7_lobby_in_level();
bool t7_lobby_query(const char* text, float* answer);
bool t7_lobby_wants(const char* map);
void t7_lobby_lua_state(uintptr_t state);
