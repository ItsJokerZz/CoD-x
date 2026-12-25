#include "TITLES/T7/includes.hpp"

static constexpr size_t LAN_STRIDE = 1088;
static constexpr int LAN_MAX = 128;
static constexpr int INFO_ROWS_MAX = SERVER_LIST_MAX + 48;
static constexpr size_t ENTRY_PLATFORM = 0;
static constexpr size_t ENTRY_LOBBY0 = 8;
static constexpr size_t ENTRY_LOBBY1 = 128;
static constexpr size_t LOBBY_HOST_NAME = 16;
static constexpr size_t LOBBY_MAIN_MODE = 116;
static constexpr size_t ENTRY_XUID = 248;
static constexpr size_t ENTRY_GAMERTAG = 256;
static constexpr size_t ENTRY_SESSION_MODE = 288;
static constexpr size_t ENTRY_MAP_NAME = 292;
static constexpr size_t ENTRY_GAME_TYPE = 324;
static constexpr size_t ENTRY_IN_GAME = 356;
static constexpr size_t ENTRY_CLIENT_COUNT = 360;
static constexpr size_t ENTRY_TEXT = 32;
static constexpr int32_t ENTRY_MAX_CLIENTS = 18;
static constexpr uint32_t ENTRY_MARKER = 0x58444F43;
static constexpr int32_t MAIN_MODE_ALL = -1;
static constexpr int32_t MAIN_MODE_CAMPAIGN = 0;
static constexpr int32_t MAIN_MODE_MULTIPLAYER = 1;
static constexpr int32_t MAIN_MODE_ZOMBIES = 2;
static constexpr int32_t SESSION_ZOMBIES = 0;
static constexpr int32_t SESSION_MULTIPLAYER = 1;
static constexpr int32_t SESSION_CAMPAIGN = 2;
static constexpr uint64_t REFRESH_SPACING_US = 20ull * 1000 * 1000;
static constexpr int FRAMES_PER_PUBLISH = 15;
static constexpr int INFO_CHUNKS = 64;
static constexpr int FAVORITES_MAX = 64;
static constexpr int RECENTS_MAX = 24;
static constexpr size_t LONG_TEXT = 128;
static constexpr size_t DETAIL_TEXT = 256;
static constexpr uint16_t LAN_PORT_FIRST = 27017;
static constexpr int LAN_PORT_COUNT = 4;
static constexpr int SCAN_PORT_COUNT = 3;
static constexpr int SCAN_HOSTS_PER_FRAME = 8;
static constexpr int SCAN_HOST_LAST = 254;
static constexpr uint64_t SCAN_SPACING_US = 8ull * 1000 * 1000;
static constexpr uint32_t SWEEP_PORT_FIRST = 1024;
static constexpr uint32_t SWEEP_PORT_LAST = 65535;
static constexpr int SWEEP_PORTS_PER_FRAME = 48;
static constexpr uint64_t SWEEP_SPACING_US = 60ull * 1000 * 1000;
static constexpr uint64_t NATIVE_HOLD_US = 30ull * 1000 * 1000;
static constexpr char NATIVE_PREFIX[] = "lan:";
static constexpr uint8_t LAN_QUERY_OPEN[] = { 0x66, 0x0F, 0x1F, 0x44, 0x00, 0x00 };
static constexpr char FAVORITES_FILE[] = "favorites.txt";
static constexpr char RECENTS_FILE[] = "recent.txt";
static constexpr char TAG_CAMPAIGN[] = "cp";
static constexpr char TAG_MULTIPLAYER[] = "mp";
static constexpr char TAG_ZOMBIES[] = "zm";
static constexpr char DVAR_FAVORITE[] = "codx_fav_cmd";
static constexpr char DVAR_WANT[] = "codx_srv_want";
static constexpr char DVAR_DETAIL[] = "codx_srv_detail";
static constexpr char DVAR_SEARCHING[] = "codx_srv_searching";
static constexpr size_t ADDRESS_TEXT = 24;
static constexpr size_t INFO_CHUNK_SIZE = 880;
static constexpr unsigned QUERY_TIMEOUT_MS = 3000;
static constexpr size_t PASSWORD_TEXT = 64;
static constexpr size_t MAP_TEXT = 32;
static constexpr uint64_t WAIT_PROBE_US = 2000000;
static constexpr uint64_t WAIT_JOIN_DELAY_US = 4000000;
static constexpr uint64_t WAIT_MAX_US = 600000000;
static constexpr char LOBBY_MAP[] = "core_frontend";

struct lobby_wait_t
{
    volatile int lock;
    bool         on;
    char         address[ADDRESS_TEXT];
    char         password[PASSWORD_TEXT];
    uint64_t     since;
    uint64_t     probe_at;
    uint64_t     started_at;
};

struct info_t
{
    char chunk[INFO_CHUNKS][INFO_CHUNK_SIZE + 1];
    int  used;
};

static void* LobbyServerRefreshLocalServers_s = nullptr;
static void* LobbyServerListJoinServer_s = nullptr;

static uintptr_t g_base = 0;
static server_list_t* g_list = nullptr;
static server_entry_t g_snapshot[SERVER_LIST_MAX];
static bool user_list_path(const char* file, char* out, size_t size)
{
    return t7_user_file(0, file, out, size);
}

static address_list_t g_favorites = { FAVORITES_FILE, user_list_path, FAVORITES_MAX, LAN_PORT_FIRST, 0, {}, {} };
static address_list_t g_recents = { RECENTS_FILE, user_list_path, RECENTS_MAX, LAN_PORT_FIRST, 0, {}, {} };
static uint32_t g_lists_user = 0;
static char g_detail_sent[DETAIL_TEXT] = "";
static bool g_scan_active = false;
static int g_searching_sent = -1;
static uint64_t g_scan_last = 0;
static int g_scan_host = 0;
static uint8_t g_scan_net[3];
static uint8_t g_scan_self = 0;
static bool g_locked[LAN_MAX];
static info_t g_info;
static info_t g_info_next;
static bool g_info_dirty = false;
static int g_frames = 0;
static uint32_t g_published = 0;
static volatile bool g_republish = false;
static uint64_t g_last_refresh = 0;
static int32_t g_written = 0;
static bool g_sweep_active = false;
static uint32_t g_sweep_port = 0;
static uint64_t g_sweep_last = 0;
static uint8_t g_native[LAN_MAX][LAN_STRIDE];
static lobby_wait_t g_wait = {};
static int g_native_count = 0;
static uint64_t g_native_seen = 0;
static char g_native_logged[200] = "";

static server_list_t* current_list()
{
    if (!g_list)
        g_list = serverlist_find(server_profile(game::T7));

    return g_list;
}

static bool listable(const server_entry_t& server)
{
    return strcmp(server.map_name, LOBBY_MAP) != 0;
}

static int32_t main_mode_of(const server_entry_t& server)
{
    if (strncmp(server.map_name, "zm_", 3) == 0 || server.game_type[0] == 'z')
        return MAIN_MODE_ZOMBIES;

    if (strncmp(server.map_name, "cp_", 3) == 0)
        return MAIN_MODE_CAMPAIGN;

    return MAIN_MODE_MULTIPLAYER;
}

static int32_t session_mode_of(int32_t main_mode)
{
    if (main_mode == MAIN_MODE_ZOMBIES)
        return SESSION_ZOMBIES;

    return main_mode == MAIN_MODE_CAMPAIGN ? SESSION_CAMPAIGN : SESSION_MULTIPLAYER;
}

static int32_t main_mode_of_session(int32_t session)
{
    if (session == SESSION_ZOMBIES)
        return MAIN_MODE_ZOMBIES;

    if (session == SESSION_CAMPAIGN)
        return MAIN_MODE_CAMPAIGN;

    return session == SESSION_MULTIPLAYER ? MAIN_MODE_MULTIPLAYER : MAIN_MODE_ALL;
}

static const char* mode_tag(int32_t main_mode)
{
    if (main_mode == MAIN_MODE_ZOMBIES)
        return TAG_ZOMBIES;

    if (main_mode == MAIN_MODE_CAMPAIGN)
        return TAG_CAMPAIGN;

    return main_mode == MAIN_MODE_MULTIPLAYER ? TAG_MULTIPLAYER : "";
}

static int32_t tag_mode(const char* tag)
{
    if (!strcmp(tag, TAG_ZOMBIES))
        return MAIN_MODE_ZOMBIES;

    if (!strcmp(tag, TAG_CAMPAIGN))
        return MAIN_MODE_CAMPAIGN;

    return !strcmp(tag, TAG_MULTIPLAYER) ? MAIN_MODE_MULTIPLAYER : MAIN_MODE_ALL;
}

static size_t clean_text(char* out, size_t size, const char* text)
{
    size_t length = 0;

    while (text && text[length] && length + 1 < size)
    {
        out[length] = (uint8_t)text[length] < 0x20 ? ' ' : text[length];
        ++length;
    }

    if (length && out[length - 1] == '^')
        --length;

    out[length] = 0;

    return length;
}

static void copy_text(uint8_t* out, const char* text)
{
    char clean[ENTRY_TEXT];
    const size_t length = clean_text(clean, ENTRY_TEXT, text);

    memcpy(out, clean, length + 1);
}

static void address_text(const server_entry_t& server, char* out, size_t size)
{
    str_copy(out, size, net_adr_text(server.address).text);
}

static void lists_follow_user()
{
    const uint32_t user = t7_user_id(0);

    if (!user || user == g_lists_user)
        return;

    g_lists_user = user;
    address_list_load(&g_favorites);
    address_list_load(&g_recents);
}

static int32_t answered_mode(const char* address)
{
    server_list_t* const list = current_list();
    net_adr_t target;

    if (!list || !address || !net_adr_parse(address, &target, LAN_PORT_FIRST))
        return MAIN_MODE_ALL;

    const int count = serverlist_count(list);

    for (int i = 0; i < count; ++i)
    {
        server_entry_t server;

        if (serverlist_get(list, i, &server) && server.answered && listable(server) && net_adr_equal(server.address, target))
            return main_mode_of(server);
    }

    return MAIN_MODE_ALL;
}

void t7_servers_remember(const char* address, int32_t session_mode)
{
    char clean[ADDRESS_TEXT];

    if (!address || !net_adr_normalize(address, LAN_PORT_FIRST, clean, sizeof(clean)))
        return;

    int32_t mode = answered_mode(clean);

    if (mode == MAIN_MODE_ALL)
        mode = main_mode_of_session(session_mode);

    const char* const tag = mode_tag(mode);

    address_list_promote(&g_recents, clean, tag);
    address_list_save(&g_recents);

    g_republish = true;
}

int32_t t7_servers_game_mode(const char* address)
{
    server_list_t* const list = current_list();
    const server_profile_t* const profile = server_profile(game::T7);
    net_adr_t target;

    if (!list || !profile || !address || !net_adr_parse(address, &target, profile->default_port))
        return -1;

    const int count = serverlist_count(list);

    for (int i = 0; i < count; ++i)
    {
        server_entry_t server;

        if (serverlist_get(list, i, &server) && server.answered && net_adr_equal(server.address, target))
            return server.game_mode;
    }

    return -1;
}

static void host_text(const server_entry_t& server, char* out)
{
    char address[24];

    address_text(server, address, sizeof(address));
    clean_text(out, ENTRY_TEXT, server.host_name[0] ? server.host_name : address);
}

static void write_entry(int32_t index, const server_entry_t& server, int32_t main_mode)
{
    uint8_t* const entry = (uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)index * LAN_STRIDE);
    char address[24];
    char host[ENTRY_TEXT];

    address_text(server, address, sizeof(address));
    host_text(server, host);

    memset(entry, 0, LAN_STRIDE);

    const uint32_t marker = ENTRY_MARKER;

    memcpy(entry + ENTRY_PLATFORM, &marker, sizeof(marker));

    copy_text(entry + ENTRY_LOBBY0 + LOBBY_HOST_NAME, address);
    memcpy(entry + ENTRY_LOBBY0 + LOBBY_MAIN_MODE, &main_mode, sizeof(main_mode));
    memcpy(entry + ENTRY_LOBBY1 + LOBBY_MAIN_MODE, &main_mode, sizeof(main_mode));

    const uint64_t xuid = 0x0110000000000000ull
        | (uint64_t)server.address.ip[0] << 40 | (uint64_t)server.address.ip[1] << 32
        | (uint64_t)server.address.ip[2] << 24 | (uint64_t)server.address.ip[3] << 16 | server.address.port;

    memcpy(entry + ENTRY_XUID, &xuid, sizeof(xuid));

    copy_text(entry + ENTRY_GAMERTAG, host);

    const int32_t session = session_mode_of(main_mode);

    memcpy(entry + ENTRY_SESSION_MODE, &session, sizeof(session));

    copy_text(entry + ENTRY_MAP_NAME, server.map_name);
    copy_text(entry + ENTRY_GAME_TYPE, server.game_type);
    entry[ENTRY_IN_GAME] = 1;

    int32_t clients = server.clients;

    if (clients < 0)
        clients = 0;

    if (clients > ENTRY_MAX_CLIENTS)
        clients = ENTRY_MAX_CLIENTS;

    memcpy(entry + ENTRY_CLIENT_COUNT, &clients, sizeof(clients));
}

static uint32_t list_key(int count, int32_t filter)
{
    uint32_t hash = 2166136261u;

    const auto mix = [&hash](const void* data, size_t size)
    {
        const uint8_t* const bytes = (const uint8_t*)data;

        for (size_t i = 0; i < size; ++i)
            hash = (hash ^ bytes[i]) * 16777619u;
    };

    mix(&filter, sizeof(filter));
    mix(&count, sizeof(count));

    for (int i = 0; i < count; ++i)
    {
        const server_entry_t& server = g_snapshot[i];

        mix(server.address.ip, sizeof(server.address.ip));
        mix(&server.address.port, sizeof(server.address.port));
        mix(&server.clients, sizeof(server.clients));
        mix(&server.is_private, sizeof(server.is_private));
        mix(server.host_name, strlen(server.host_name));
        mix(server.map_name, strlen(server.map_name));
        mix(server.game_type, strlen(server.game_type));
    }

    return hash | 1u;
}

static void info_append(const char* line, int length);

static void info_add(const server_entry_t& server, int index, bool listed)
{
    char host[LONG_TEXT];
    char game_type[ENTRY_TEXT];
    char map[ENTRY_TEXT];
    char address[ADDRESS_TEXT];
    char line[LONG_TEXT + ENTRY_TEXT * 2 + 96 + ADDRESS_TEXT];

    address_text(server, address, sizeof(address));
    clean_text(host, sizeof(host), server.host_name[0] ? server.host_name : address);
    clean_text(game_type, ENTRY_TEXT, server.game_type);
    clean_text(map, ENTRY_TEXT, server.map_name);

    const int length = snprintf(line, sizeof(line), "%s\t%d\t%s\t%s\t%d\t%d\t%d\t%d\t%s\t%d\t%d\t%d\t%d\t%d\t%d\t%d\n", host, server.ping_ms > 0 ? server.ping_ms : -1, game_type, map, server.clients, server.max_clients, index, server.is_private ? 1 : 0, address, t7_join_map_owned(server.map_name) ? 1 : 0, server.bots, server.hardcore ? 1 : 0, address_list_find(&g_favorites, address) >= 0 ? 1 : 0, net_adr_is_lan(server.address) ? 1 : 0, address_list_find(&g_recents, address) + 1, listed ? 1 : 0);

    info_append(line, length);
}

static void info_append(const char* line, int length)
{
    if (length <= 0 || length >= (int)LONG_TEXT + (int)ENTRY_TEXT * 2 + 96 + (int)ADDRESS_TEXT)
        return;

    if (g_info_next.used > 0 && strlen(g_info_next.chunk[g_info_next.used - 1]) + (size_t)length > INFO_CHUNK_SIZE)
    {
        if (g_info_next.used >= INFO_CHUNKS)
            return;

        g_info_next.chunk[g_info_next.used++][0] = 0;
    }
    else if (g_info_next.used == 0)
    {
        g_info_next.chunk[g_info_next.used++][0] = 0;
    }

    strcat(g_info_next.chunk[g_info_next.used - 1], line);
}

static void info_add_native(const uint8_t* entry, int index)
{
    char host[LONG_TEXT];
    char game_type[ENTRY_TEXT];
    char map[ENTRY_TEXT];
    char line[LONG_TEXT + ENTRY_TEXT * 2 + 96 + ADDRESS_TEXT];
    char raw[ENTRY_TEXT];
    int32_t clients = 0;

    memcpy(raw, entry + ENTRY_GAMERTAG, sizeof(raw));
    raw[sizeof(raw) - 1] = 0;
    clean_text(host, sizeof(host), raw[0] ? raw : "LAN game");
    memcpy(raw, entry + ENTRY_GAME_TYPE, sizeof(raw));
    raw[sizeof(raw) - 1] = 0;
    clean_text(game_type, ENTRY_TEXT, raw);
    memcpy(raw, entry + ENTRY_MAP_NAME, sizeof(raw));
    raw[sizeof(raw) - 1] = 0;
    clean_text(map, ENTRY_TEXT, raw);
    memcpy(&clients, entry + ENTRY_CLIENT_COUNT, sizeof(clients));

    if (clients < 0 || clients > ENTRY_MAX_CLIENTS)
        clients = 0;

    uint64_t xuid = 0;

    memcpy(&xuid, entry + ENTRY_XUID, sizeof(xuid));

    const int length = snprintf(line, sizeof(line), "%s\t-1\t%s\t%s\t%d\t%d\t%d\t0\t%s%016llx\t1\t0\t0\t0\t1\t0\t1\n", host, game_type, map, clients, (int)ENTRY_MAX_CLIENTS, index, NATIVE_PREFIX, (unsigned long long)xuid);

    info_append(line, length);
}

static bool info_changed()
{
    if (g_info.used != g_info_next.used)
        return true;

    for (int i = 0; i < g_info.used; ++i)
        if (strcmp(g_info.chunk[i], g_info_next.chunk[i]) != 0)
            return true;

    return false;
}

static bool is_shown(const bool* shown, int count, const net_adr_t& target)
{
    for (int i = 0; i < count; ++i)
        if (shown[i] && net_adr_equal(g_snapshot[i].address, target))
            return true;

    return false;
}

static void learn_saved_modes(int count)
{
    bool recents_changed = false;
    bool favorites_changed = false;
    char learned[200] = "";

    for (int i = 0; i < count; ++i)
    {
        const server_entry_t& server = g_snapshot[i];

        if (!listable(server))
            continue;

        char address[ADDRESS_TEXT];

        address_text(server, address, sizeof(address));

        const char* const tag = mode_tag(main_mode_of(server));
        const bool recent = address_list_set_tag(&g_recents, address, tag);
        const bool favorite = address_list_set_tag(&g_favorites, address, tag);

        recents_changed |= recent;
        favorites_changed |= favorite;

        const size_t used = strlen(learned);

        if ((recent || favorite) && used + ADDRESS_TEXT + 8 < sizeof(learned))
            snprintf(learned + used, sizeof(learned) - used, " %s (%s)", address, tag);
    }

    if (recents_changed)
        address_list_save(&g_recents);

    if (favorites_changed)
        address_list_save(&g_favorites);
}

static void add_saved(const bool* shown, int count, const address_list_t& list, bool skip_recents, int32_t filter, int* written, char* names, size_t names_size)
{
    for (int i = 0; i < list.count && *written < INFO_ROWS_MAX; ++i)
    {
        net_adr_t target;
        const int32_t mode = tag_mode(list.tags[i]);

        if ((skip_recents && address_list_find(&g_recents, list.items[i]) >= 0) || (filter != MAIN_MODE_ALL && mode != MAIN_MODE_ALL && mode != filter))
            continue;

        if (!net_adr_parse(list.items[i], &target, LAN_PORT_FIRST) || is_shown(shown, count, target))
            continue;

        server_entry_t saved = {};

        saved.address = target;
        info_add(saved, *written, false);
        ++*written;

        const size_t used = strlen(names);

        if (used + ADDRESS_TEXT + 2 < names_size)
            snprintf(names + used, names_size - used, " %s", list.items[i]);
    }
}

static bool entry_is_ours(const uint8_t* entry)
{
    uint32_t marker = 0;

    memcpy(&marker, entry + ENTRY_PLATFORM, sizeof(marker));

    return marker == ENTRY_MARKER;
}

static void native_collect()
{
    const uint64_t now = sceKernelGetProcessTime();
    const int32_t count = *(const int32_t*)(g_base + t7_addr::lobby::lanServerCount);
    static uint8_t found[LAN_MAX][LAN_STRIDE];
    int total = 0;

    for (int32_t i = 0; i < count && i < LAN_MAX; ++i)
    {
        const uint8_t* const entry = (const uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)i * LAN_STRIDE);

        if (entry_is_ours(entry))
            continue;

        bool again = false;

        for (int k = 0; k < total && !again; ++k)
            again = memcmp(found[k] + ENTRY_XUID, entry + ENTRY_XUID, sizeof(uint64_t)) == 0 && memcmp(found[k] + ENTRY_GAMERTAG, entry + ENTRY_GAMERTAG, ENTRY_TEXT) == 0;

        if (!again)
            memcpy(found[total++], entry, LAN_STRIDE);
    }

    if (total > 0)
    {
        memcpy(g_native, found, (size_t)total * LAN_STRIDE);
        g_native_count = total;
        g_native_seen = now;
    }
    else if (g_native_count > 0 && now - g_native_seen > NATIVE_HOLD_US)
    {
        g_native_count = 0;
    }

    char names[sizeof(g_native_logged)] = "";

    for (int i = 0; i < g_native_count; ++i)
    {
        const size_t used = strlen(names);

        if (used + 2 * ENTRY_TEXT + 8 >= sizeof(names))
            break;

        snprintf(names + used, sizeof(names) - used, " %.31s (%.31s)", (const char*)(g_native[i] + ENTRY_GAMERTAG), (const char*)(g_native[i] + ENTRY_MAP_NAME));
    }

    if (strcmp(names, g_native_logged))
    {
        str_copy(g_native_logged, sizeof(g_native_logged), names);
    }
}

static void build_info(int count, int32_t filter)
{
    g_info_next.used = 0;

    static bool shown[SERVER_LIST_MAX];

    int written = 0;

    memset(shown, 0, sizeof(shown));

    for (int i = 0; i < count && written < INFO_ROWS_MAX; ++i)
    {
        if (shown[i] || (filter != MAIN_MODE_ALL && main_mode_of(g_snapshot[i]) != filter))
            continue;

        info_add(g_snapshot[i], written, true);
        shown[i] = true;
        ++written;
    }

    static char logged[200];
    char names[200] = "";

    add_saved(shown, count, g_recents, false, filter, &written, names, sizeof(names));
    add_saved(shown, count, g_favorites, true, filter, &written, names, sizeof(names));

    for (int i = 0; i < g_native_count && written < INFO_ROWS_MAX; ++i, ++written)
        info_add_native(g_native[i], i);

    if (strcmp(names, logged))
    {
        str_copy(logged, sizeof(logged), names);
    }

    if (info_changed())
    {
        g_info = g_info_next;
        g_info_dirty = true;
    }
}

static void push_info()
{
    if (!g_info_dirty)
        return;

    char name[16];

    for (int i = 0; i < INFO_CHUNKS; ++i)
    {
        snprintf(name, sizeof(name), "codx_srv%d", i);

        if (!t7_lua_dvar(name, i < g_info.used ? g_info.chunk[i] : ""))
            return;
    }

    g_info_dirty = false;
}

static void publish()
{
    const int count = serverlist_snapshot(g_list, g_snapshot, SERVER_LIST_MAX);
    const int32_t filter = *(const int32_t*)(g_base + t7_addr::lobby::lanServerMainMode);
    const uint32_t key = list_key(count, filter);
    native_collect();

    const bool emptied = *(const int32_t*)(g_base + t7_addr::lobby::lanServerCount) != g_written;
    const bool rewrite = key != g_published || g_republish || emptied;

    learn_saved_modes(count);
    build_info(count, filter);

    if (!rewrite)
        return;

    g_republish = false;
    g_published = key;

    int32_t written = 0;

    for (int i = 0; i < g_native_count && written < LAN_MAX; ++i)
    {
        memcpy((uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)written * LAN_STRIDE), g_native[i], LAN_STRIDE);
        g_locked[written++] = false;
    }

    for (int i = 0; i < count && written < LAN_MAX; ++i)
    {
        if (!listable(g_snapshot[i]))
            continue;

        const int32_t mode = main_mode_of(g_snapshot[i]);

        if (filter != MAIN_MODE_ALL && mode != filter)
            continue;

        g_locked[written] = g_snapshot[i].is_private;
        write_entry(written++, g_snapshot[i], mode);
    }

    g_written = written;

    *(int32_t*)(g_base + t7_addr::lobby::lanServerCount) = written;
    *(int32_t*)(g_base + t7_addr::lobby::lanServerPublishAt) = 0;
}

static void scan_start()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_scan_last && now - g_scan_last < SCAN_SPACING_US)
        return;

    net_adr_t local;

    if (!net_local_address(&local) || !net_adr_is_lan(local))
    {
        g_scan_active = false;
        return;
    }

    g_scan_net[0] = local.ip[0];
    g_scan_net[1] = local.ip[1];
    g_scan_net[2] = local.ip[2];
    g_scan_self = local.ip[3];
    g_scan_host = 1;
    g_scan_active = true;
    g_scan_last = now;
}

static void scan_step()
{
    if (!g_scan_active)
        return;

    server_list_t* const list = current_list();

    if (!list)
    {
        g_scan_active = false;
        return;
    }

    for (int n = 0; n < SCAN_HOSTS_PER_FRAME && g_scan_host <= SCAN_HOST_LAST; ++n, ++g_scan_host)
    {
        if (g_scan_host == g_scan_self)
            continue;

        for (int port = 0; port < SCAN_PORT_COUNT; ++port)
        {
            char text[ADDRESS_TEXT];

            snprintf(text, sizeof(text), "%u.%u.%u.%d:%d", g_scan_net[0], g_scan_net[1], g_scan_net[2], g_scan_host, LAN_PORT_FIRST + port);
            serverlist_probe(list, text);
        }
    }

    if (g_scan_host > SCAN_HOST_LAST)
        g_scan_active = false;
}

static void sweep_start()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_sweep_active || (g_sweep_last && now - g_sweep_last < SWEEP_SPACING_US))
        return;

    net_adr_t local;

    if (!net_local_address(&local) || !net_adr_is_lan(local))
        return;

    g_sweep_port = SWEEP_PORT_FIRST;
    g_sweep_active = true;
    g_sweep_last = now;
}

static void sweep_step()
{
    if (!g_sweep_active)
        return;

    server_list_t* const list = current_list();

    if (!list)
    {
        g_sweep_active = false;
        return;
    }

    for (int n = 0; n < SWEEP_PORTS_PER_FRAME && g_sweep_port <= SWEEP_PORT_LAST; ++n, ++g_sweep_port)
        serverlist_broadcast(list, (uint16_t)g_sweep_port);

    if (g_sweep_port > SWEEP_PORT_LAST)
    {
        g_sweep_active = false;
    }
}

static uint64_t LobbyServerRefreshLocalServers_d(HOOK_ARGS)
{
    const uint64_t result = ((hook_passthrough_t)LobbyServerRefreshLocalServers_s)(HOOK_FORWARD);
    const uint64_t now = sceKernelGetProcessTime();
    const bool ask = now - g_last_refresh >= REFRESH_SPACING_US;

    if (ask)
    {
        g_last_refresh = now;
        serverlist_request_refresh(current_list());
    }

    server_list_t* const list = current_list();

    if (list)
    {
        for (int i = 0; i < g_favorites.count; ++i)
            serverlist_probe(list, g_favorites.items[i]);

        for (int i = 0; i < g_recents.count; ++i)
            serverlist_probe(list, g_recents.items[i]);

        for (int i = 0; i < LAN_PORT_COUNT; ++i)
            serverlist_broadcast(list, (uint16_t)(LAN_PORT_FIRST + i));

        scan_start();
        sweep_start();
    }

    g_republish = true;

    return result;
}

static int32_t find_entry(const char* address)
{
    const int32_t count = *(const int32_t*)(g_base + t7_addr::lobby::lanServerCount);

    for (int32_t i = 0; i < count && i < LAN_MAX; ++i)
    {
        const uint8_t* const entry = (const uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)i * LAN_STRIDE);
        uint32_t marker = 0;

        memcpy(&marker, entry + ENTRY_PLATFORM, sizeof(marker));

        if (marker == ENTRY_MARKER && strncmp((const char*)(entry + ENTRY_LOBBY0 + LOBBY_HOST_NAME), address, ENTRY_TEXT) == 0)
            return i;
    }

    return -1;
}

static bool connect_to(const char* wanted, const char* password);

static uint64_t LobbyServerListJoinServer_d(HOOK_ARGS)
{
    int32_t index = -1;
    char wanted[ADDRESS_TEXT];

    if (!lua_arg_int((uintptr_t)a1, 1, &index))
        index = -1;

    if (lua_arg_string((uintptr_t)a1, 2, wanted, sizeof(wanted)) > 0 && !strncmp(wanted, NATIVE_PREFIX, sizeof(NATIVE_PREFIX) - 1))
    {
        const unsigned long long id = strtoull(wanted + sizeof(NATIVE_PREFIX) - 1, nullptr, 16);
        const int32_t count = *(const int32_t*)(g_base + t7_addr::lobby::lanServerCount);
        int32_t found = -1;

        for (int32_t i = 0; i < count && i < LAN_MAX && found < 0; ++i)
        {
            const uint8_t* const entry = (const uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)i * LAN_STRIDE);
            uint64_t xuid = 0;

            memcpy(&xuid, entry + ENTRY_XUID, sizeof(xuid));

            if (!entry_is_ours(entry) && xuid == id)
                found = i;
        }

        if (found < 0 || !lua_set_arg_int((uintptr_t)a1, 1, found))
        {
            log_warning("servers", "That LAN lobby is gone, refresh the list.");
            lua_push_bool((uintptr_t)a1, false);

            return 1;
        }

        log_info("servers", "Joining LAN lobby \"%.31s\"", (const char*)((const uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)found * LAN_STRIDE) + ENTRY_GAMERTAG));

        return ((hook_passthrough_t)LobbyServerListJoinServer_s)(HOOK_FORWARD);
    }

    if (lua_arg_string((uintptr_t)a1, 2, wanted, sizeof(wanted)) > 0)
    {
        index = find_entry(wanted);

        if (index < 0)
        {
            lua_push_bool((uintptr_t)a1, connect_to(wanted, ""));

            return 1;
        }
    }

    if (index >= 0 && index < LAN_MAX && index < *(const int32_t*)(g_base + t7_addr::lobby::lanServerCount))
    {
        const uint8_t* const entry = (const uint8_t*)(g_base + t7_addr::lobby::lanServers + (size_t)index * LAN_STRIDE);
        uint32_t marker = 0;

        memcpy(&marker, entry + ENTRY_PLATFORM, sizeof(marker));

        if (marker == ENTRY_MARKER)
        {
            char address[ENTRY_TEXT];
            char host[ENTRY_TEXT];
            char map[ENTRY_TEXT];
            char game_type[ENTRY_TEXT];

            memcpy(address, entry + ENTRY_LOBBY0 + LOBBY_HOST_NAME, sizeof(address));
            memcpy(host, entry + ENTRY_GAMERTAG, sizeof(host));
            memcpy(map, entry + ENTRY_MAP_NAME, sizeof(map));
            memcpy(game_type, entry + ENTRY_GAME_TYPE, sizeof(game_type));
            int32_t session = SESSION_MULTIPLAYER;

            memcpy(&session, entry + ENTRY_SESSION_MODE, sizeof(session));
            address[sizeof(address) - 1] = host[sizeof(host) - 1] = map[sizeof(map) - 1] = game_type[sizeof(game_type) - 1] = 0;

            const bool started = g_locked[index] ? t7_password_ask(address, session, map, game_type, host) : t7_join_request(address, session, map, game_type, host, "");

            lua_push_bool((uintptr_t)a1, started);

            return 1;
        }
    }

    return ((hook_passthrough_t)LobbyServerListJoinServer_s)(HOOK_FORWARD);
}

bool t7_servers_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (!HOOK(LobbyServerListJoinServer, base + t7_addr::lobby::LobbyServerListJoinServer))
    {
        log_error("servers", "The server browser is off, the join hook failed.");
        return false;
    }

    if (!HOOK(LobbyServerRefreshLocalServers, base + t7_addr::lobby::LobbyServerRefreshLocalServers))
        log_warning("servers", "Refresh in the server browser does not work, a hook failed.");

    if (!patch_code(base + t7_addr::lobby::LanQueryModeCheck, LAN_QUERY_OPEN, sizeof(LAN_QUERY_OPEN)))
        log_warning("servers", "Other consoles may not find this one on LAN, a patch failed.");

    g_last_refresh = sceKernelGetProcessTime();
    g_base = base;

    lists_follow_user();

    return true;
}

void t7_servers_lobby_ran()
{
    g_info_dirty = true;
    g_republish = true;
}

static void say(const char* format, ...)
{
    char text[200];

    va_list args;
    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    const console_reply_t reply;

    log_info("servers", "%s", text);
}

static bool wait_for_lobby(const char* address, const char* host, const char* password)
{
    const uint64_t now = sceKernelGetProcessTime();
    bool stopped = false;

    spin_lock(&g_wait.lock);

    if (g_wait.on && !strcmp(g_wait.address, address))
    {
        g_wait.on = false;
        stopped = true;
    }
    else
    {
        g_wait.on = true;
        str_copy(g_wait.address, sizeof(g_wait.address), address);
        str_copy(g_wait.password, sizeof(g_wait.password), password ? password : "");
        g_wait.since = now;
        g_wait.probe_at = now;
        g_wait.started_at = 0;
    }

    spin_unlock(&g_wait.lock);

    if (stopped)
    {
        say("Stopped waiting for %s.", address);
        return false;
    }

    say("%s \"%s^7\" is in its lobby, joining when its match starts.", address, host);
    notify("CoD-x: waiting for the host to start its match");

    return true;
}

static void stop_waiting_unless(const char* address)
{
    char old[ADDRESS_TEXT] = "";

    spin_lock(&g_wait.lock);

    if (g_wait.on && strcmp(g_wait.address, address))
    {
        g_wait.on = false;
        str_copy(old, sizeof(old), g_wait.address);
    }

    spin_unlock(&g_wait.lock);

    if (old[0])
        say("Stopped waiting for %s.", old);
}

static bool connect_to(const char* wanted, const char* password)
{
    server_list_t* const list = current_list();
    const server_profile_t* const profile = server_profile(game::T7);
    net_adr_t target;

    if (!list || !profile || !net_adr_parse(wanted, &target, profile->default_port))
    {
        say("\"%s\" is not an address, use ip:port.", wanted);
        return false;
    }

    static server_entry_t found[SERVER_LIST_MAX];

    server_entry_t server = {};
    bool known = false;

    const int count = serverlist_snapshot(list, found, SERVER_LIST_MAX);

    for (int i = 0; i < count && !known; ++i)
    {
        if (found[i].answered && net_adr_equal(found[i].address, target))
        {
            server = found[i];
            known = true;
        }
    }

    if (!known)
    {
        if (!serverlist_query(list, wanted, &server, QUERY_TIMEOUT_MS))
        {
            say("Cannot connect to server, %s did not answer.", wanted);
            return false;
        }
    }

    char address[ADDRESS_TEXT];
    char host[ENTRY_TEXT];
    char map[ENTRY_TEXT];
    char game_type[ENTRY_TEXT];

    address_text(server, address, sizeof(address));
    host_text(server, host);
    clean_text(map, ENTRY_TEXT, server.map_name);
    clean_text(game_type, ENTRY_TEXT, server.game_type);

    if (!listable(server))
        return wait_for_lobby(address, host, password);

    stop_waiting_unless(address);

    const int32_t session = session_mode_of(main_mode_of(server));
    const bool ask = server.is_private && !password[0];

    return ask ? t7_password_ask(address, session, map, game_type, host) : t7_join_request(address, session, map, game_type, host, password);
}

void t7_servers_connect(const char* address, const char* password)
{
    if (!address || !address[0])
    {
        say("usage: connect <ip:port> [password]");
        return;
    }

    connect_to(address, password ? password : "");
}

static void favorite_command(const char* command)
{
    char address[ADDRESS_TEXT];

    if ((command[0] != '+' && command[0] != '-' && command[0] != '~') || !net_adr_normalize(command + 1, LAN_PORT_FIRST, address, sizeof(address)))
        return;

    if (command[0] == '~')
    {
        if (address_list_remove(&g_recents, address))
        {
            address_list_save(&g_recents);
            log_info("servers", "Removed %s from recent servers.", address);
        }
    }
    else if (command[0] == '+')
    {
        int32_t mode = answered_mode(address);

        if (mode == MAIN_MODE_ALL)
            mode = *(const int32_t*)(g_base + t7_addr::lobby::lanServerMainMode);

        const char* const tag = mode_tag(mode);

        if (address_list_add(&g_favorites, address, tag))
        {
            address_list_save(&g_favorites);
            log_info("servers", "Added %s to favorites.", address);
        }
    }
    else if (command[0] == '-' && address_list_remove(&g_favorites, address))
    {
        address_list_save(&g_favorites);
        log_info("servers", "Removed %s from favorites.", address);
    }

    g_republish = true;
}

static void service_dvars(int count)
{
    char text[DETAIL_TEXT];

    if (t7_dvar_read(DVAR_FAVORITE, text, sizeof(text)) && text[0])
    {
        t7_lua_dvar(DVAR_FAVORITE, "");
        favorite_command(text);
    }

    const int searching = serverlist_searching(g_list) ? 1 : 0;

    if (searching != g_searching_sent && t7_lua_dvar(DVAR_SEARCHING, searching ? "1" : "0"))
        g_searching_sent = searching;

    char want[ADDRESS_TEXT];

    if (!t7_dvar_read(DVAR_WANT, want, sizeof(want)) || !want[0])
        return;

    for (int i = 0; i < count; ++i)
    {
        char address[ADDRESS_TEXT];

        address_text(g_snapshot[i], address, sizeof(address));

        if (strcmp(address, want))
            continue;

        char description[sizeof(g_snapshot[i].description)];
        char mod[sizeof(g_snapshot[i].mod_name)];
        char detail[DETAIL_TEXT];

        clean_text(description, sizeof(description), g_snapshot[i].description);
        clean_text(mod, sizeof(mod), g_snapshot[i].mod_name);
        snprintf(detail, sizeof(detail), "%s\t%s\t%s", address, description, mod);

        if (strcmp(detail, g_detail_sent) && t7_lua_dvar(DVAR_DETAIL, detail))
            str_copy(g_detail_sent, sizeof(g_detail_sent), detail);

        return;
    }
}

static bool in_a_match()
{
    const char* const map = (const char*)(g_base + t7_addr::client::currentMap);

    return readable((uintptr_t)map, MAP_TEXT) && map[0] && strncmp(map, LOBBY_MAP, sizeof(LOBBY_MAP));
}

static void wait_step(int count)
{
    char address[ADDRESS_TEXT];
    char password[PASSWORD_TEXT];
    const uint64_t now = sceKernelGetProcessTime();
    bool probe = false;
    uint64_t since = 0;
    uint64_t started_at = 0;

    spin_lock(&g_wait.lock);

    if (!g_wait.on)
    {
        spin_unlock(&g_wait.lock);
        return;
    }

    str_copy(address, sizeof(address), g_wait.address);
    str_copy(password, sizeof(password), g_wait.password);
    since = g_wait.since;
    started_at = g_wait.started_at;

    if (now >= g_wait.probe_at)
    {
        g_wait.probe_at = now + WAIT_PROBE_US;
        probe = true;
    }

    spin_unlock(&g_wait.lock);

    const char* stop_reason = nullptr;

    if (in_a_match())
        stop_reason = "you are in a match";
    else if (now - since > WAIT_MAX_US)
        stop_reason = "it did not start a match in 10 minutes";

    if (stop_reason)
    {
        spin_lock(&g_wait.lock);

        if (g_wait.on && !strcmp(g_wait.address, address))
            g_wait.on = false;

        spin_unlock(&g_wait.lock);
        say("Stopped waiting for %s, %s.", address, stop_reason);

        return;
    }

    if (probe)
        serverlist_probe(g_list, address);

    const server_profile_t* const profile = server_profile(game::T7);
    net_adr_t target;
    const server_entry_t* entry = nullptr;

    if (!profile || !net_adr_parse(address, &target, profile->default_port))
        return;

    for (int i = 0; i < count && !entry; ++i)
        if (g_snapshot[i].answered && net_adr_equal(g_snapshot[i].address, target))
            entry = &g_snapshot[i];

    if (!entry || !listable(*entry))
    {
        if (started_at)
        {
            spin_lock(&g_wait.lock);
            g_wait.started_at = 0;
            spin_unlock(&g_wait.lock);
        }

        return;
    }

    if (!started_at)
    {
        char map[ENTRY_TEXT];

        clean_text(map, ENTRY_TEXT, entry->map_name);

        spin_lock(&g_wait.lock);
        g_wait.started_at = now;
        spin_unlock(&g_wait.lock);

        say("%s started its match on %s.", address, map);

        return;
    }

    if (now - started_at < WAIT_JOIN_DELAY_US)
        return;

    spin_lock(&g_wait.lock);

    const bool still = g_wait.on && !strcmp(g_wait.address, address);

    if (still)
        g_wait.on = false;

    spin_unlock(&g_wait.lock);

    if (still)
        connect_to(address, password);

    secure_zero(password, sizeof(password));
}

void t7_servers_frame()
{
    if (g_base)
    {
        scan_step();
        sweep_step();
    }

    if (!g_base || ++g_frames % FRAMES_PER_PUBLISH)
        return;

    lists_follow_user();

    if (current_list())
    {
        if (serverlist_searching(g_list))
            g_last_refresh = sceKernelGetProcessTime();

        publish();

        const int count = serverlist_snapshot(g_list, g_snapshot, SERVER_LIST_MAX);

        service_dvars(count);
        push_info();
        wait_step(count);
    }
}
