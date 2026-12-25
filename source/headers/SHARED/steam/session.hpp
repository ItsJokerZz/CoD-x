#pragma once

inline constexpr size_t STEAM_KEY = 32;
inline constexpr size_t STEAM_HOST_SIZE = 96;
inline constexpr int STEAM_HOSTS_MAX = 8;
inline constexpr uint64_t STEAM_RESULT_OK = 1;
inline constexpr uint64_t STEAM_RESULT_ALREADY = 29;

struct steam_account_t;

struct steam_t
{
    websocket_t* ws;
    http_t*      http;
    net_stop_t   stopped;
    uint64_t     id;
    uint32_t     session;
    uint64_t     job;
    uint64_t     result;
    bool         signed_in;
    uint8_t*     unpacked;
};

struct steam_hosts_t
{
    char names[STEAM_HOSTS_MAX][STEAM_HOST_SIZE];
    int  count;
};

struct steam_item_t
{
    char     title[128];
    uint32_t app;
    uint64_t manifest;
    uint64_t size;
};

bool steam_item(http_t* http, const char* id, steam_item_t* item);
bool steam_hosts(http_t* http, steam_hosts_t* hosts);

bool steam_call(steam_t* steam, const char* method, const proto_out_t& ask, const uint8_t** answer, size_t* size);
steam_t* steam_open(http_t* http, net_stop_t stopped, bool checked = false, const steam_account_t* account = nullptr, uint64_t* refused = nullptr);
bool steam_refused(uint64_t result);
bool steam_alive(steam_t* steam);
bool steam_item_of(steam_t* steam, const char* id, steam_item_t* item);
bool steam_depot_key(steam_t* steam, uint32_t app, uint32_t depot, uint8_t key[STEAM_KEY]);
bool steam_manifest_code(steam_t* steam, uint32_t app, uint32_t depot, uint64_t manifest, uint64_t* code);
void steam_close(steam_t* steam);
