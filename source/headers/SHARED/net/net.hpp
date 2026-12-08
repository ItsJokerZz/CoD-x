#pragma once

inline constexpr size_t NET_MAX_PACKET = 8192;
inline constexpr size_t NET_MAX_COMMAND = 32;
inline constexpr size_t NET_MAX_HANDLERS = 16;

struct net_adr_t
{
    uint8_t  ip[4];
    uint16_t port;
};

struct net_text_t
{
    char text[24];
};

using net_handler_t = void (*)(const net_adr_t& from, const char* data, size_t size);

bool net_init(uint16_t bind_port = 0);
void net_shutdown();
bool net_ready();
uint16_t net_port();
void net_trace(bool on);

bool net_adr_parse(const char* text, net_adr_t* out, uint16_t default_port);
net_text_t net_adr_text(const net_adr_t& adr);
bool net_adr_equal(const net_adr_t& a, const net_adr_t& b);
bool net_adr_is_lan(const net_adr_t& adr);
bool net_adr_normalize(const char* text, uint16_t default_port, char* out, size_t size);
bool net_local_address(net_adr_t* out);
void net_sockaddr_make(const uint8_t ip[4], uint16_t port, SceNetSockaddrIn* out);
bool net_sockaddr_read(const void* sockaddr, uint8_t ip[4], uint16_t* port);
bool net_sockaddr_is(const void* sockaddr, const uint8_t ip[4], uint16_t port);

bool net_on(const char* command, net_handler_t handler);
bool net_send(const net_adr_t& to, const void* data, size_t size);
bool net_send_oob(const net_adr_t& to, const char* command, const char* text = nullptr, char separator = ' ');
int net_poll();
