#pragma once

inline constexpr int SERVER_LIST_MAX = 2048;
inline constexpr int SERVER_LISTS_MAX = 4;

enum class master_transport : uint8_t
{
    UdpGetServers,
    HttpsJson
};

struct server_profile_t
{
    const char*      name;
    const char*      game_name;
    int              protocol;
    const char*      master_host;
    uint16_t         master_port;
    const char*      master_path;
    uint16_t         default_port;
    master_transport transport;
    const char*      servers_file;
    const char*      backup_host;
};

struct server_entry_t
{
    net_adr_t address;
    char      host_name[128];
    char      map_name[64];
    char      game_type[32];
    int       clients;
    int       bots;
    int       max_clients;
    bool      is_private;
    bool      answered;
    int       ping_ms;
    bool      hardcore;
    char      description[160];
    char      mod_name[32];
    char      motd[192];
    int       game_mode;
};

struct server_list_t;

const server_profile_t* server_profile(game title, int index = 0);

server_list_t* serverlist_open(const server_profile_t* profile);
server_list_t* serverlist_find(const server_profile_t* profile);
void serverlist_close(server_list_t* list);

void serverlist_request_refresh(server_list_t* list);
bool serverlist_take_refresh(server_list_t* list);

bool serverlist_refresh(server_list_t* list);
void serverlist_tick(server_list_t* list);
bool serverlist_probe(server_list_t* list, const char* address);
bool serverlist_broadcast(server_list_t* list, uint16_t port);
bool serverlist_query(server_list_t* list, const char* address, server_entry_t* out, unsigned timeout_ms);
size_t serverlist_query_info(server_list_t* list, char* out, size_t size);
bool serverlist_searching(server_list_t* list);

uint32_t serverlist_revision(server_list_t* list);
int serverlist_count(server_list_t* list);
bool serverlist_get(server_list_t* list, int index, server_entry_t* out);
int serverlist_snapshot(server_list_t* list, server_entry_t* out, int max);

int serverlist_load(server_list_t* list, const char* path);
bool serverlist_save(server_list_t* list, const char* path);

int serverlist_parse_master(const char* data, size_t size, net_adr_t* out, int max);
int serverlist_parse_hmw(const char* data, size_t size, server_entry_t* out, int max, int* pages);
