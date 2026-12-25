#pragma once

namespace t7_lobby
{
inline constexpr size_t CLIENT_SESSION_SIZE = 11272;
inline constexpr size_t HOST_SESSION_SIZE = 416720;
inline constexpr size_t SESSION_ACTIVE = 64;
inline constexpr size_t SESSION_HOST_TYPE = 144;
inline constexpr size_t SESSION_HOST_BLOB = 153;
inline constexpr size_t SESSION_MEMBERS = 248;
inline constexpr size_t SESSION_HOST_HEARD = 9076;
inline constexpr size_t GAME_LOBBY = 1;
inline constexpr int32_t ADDRESS_LOOPBACK = 2;
inline constexpr int32_t ADDRESS_IP = 4;

struct role_t
{
    bool    host;
    bool    guest;
    uint8_t ip[4];
};

role_t role_now();
uintptr_t client_session(size_t lobby);
bool can_host(uint64_t xuid);
bool promote(const char* text);
bool handover_install();
void handover_frame();
}
