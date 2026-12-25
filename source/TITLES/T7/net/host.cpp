#include "TITLES/T7/includes.hpp"

static constexpr int PEERS_MAX = 8;
static constexpr int ASSEMBLIES_MAX = 2;
static constexpr uint32_t FRAGMENTS_MAX = 100;
static constexpr uint64_t PEER_TIMEOUT_US = 120ull * 1000 * 1000;
static constexpr uint64_t ASSEMBLY_TIMEOUT_US = 5ull * 1000 * 1000;
static constexpr int FRAMES_BETWEEN_REFRESH = 30;
static constexpr size_t INFO_MAX = 1024;
static constexpr size_t SHARE_INFO_MAX = 512;
static constexpr size_t CHALLENGE_MAX = 64;
static constexpr size_t CHALLENGE_BYTES = 32;
static constexpr size_t CONNECT_INFO_MAX = 1024;
static constexpr size_t SOCKADDR_SIZE = 16;
static constexpr size_t CLIENT_STRIDE = 938608;
static constexpr size_t CLIENT_ADDRESS = 44;
static constexpr size_t CLIENT_PORT = 48;
static constexpr size_t CLIENT_ADDRESS_TYPE = 52;
static constexpr int32_t CLIENT_CONNECTED = 3;
static constexpr uint32_t ADDRESS_BOT = 0;
static constexpr size_t MAP_NAME_SPAN = 64;
static constexpr int MODES_COUNT = 3;
static constexpr int MODE_FALLBACK = 1;
static constexpr int MAX_CLIENTS_FALLBACK = 18;
static constexpr int BOIII_PROTOCOL = 8;
static constexpr int BOIII_SUB_PROTOCOL = 1;
static constexpr char FRONTEND_MAP[] = "core_frontend";
static constexpr char CONSOLE_PROTOCOL[] = "2148";
static constexpr char INFO_COMMAND[] = "getInfo";
static constexpr char CHALLENGE_COMMAND[] = "getchallenge";
static constexpr char CONNECT_LINE[] = "connect ";
static constexpr char CHALLENGE_REPLY[] = "getChallengeResponse ";
static constexpr char INFO_REPLY[] = "infoResponse\n";
static constexpr uint8_t NOP2[] = { 0x90, 0x90 };

struct peer_t
{
    uint8_t  ip[4];
    uint16_t port;
    bool     used;
    bool     joined;
    uint64_t seen;
};

struct pc_profile_t
{
    uint64_t       xuid;
    int32_t        version;
    const uint8_t* packed;
    uint32_t       size;
};

static volatile int g_lock = 0;
static volatile bool g_hosting = false;
static char g_info[INFO_MAX];
static char g_share_info[SHARE_INFO_MAX];
static uint32_t g_netfield = 0;
static char g_map[MAP_NAME_SPAN];
static peer_t g_peers[PEERS_MAX];
static fragment_table_t g_fragments = { ASSEMBLIES_MAX, FRAGMENTS_MAX, ASSEMBLY_TIMEOUT_US, {} };
static int g_frames = 0;

static peer_t* peer_find_locked(const uint8_t ip[4], uint16_t port)
{
    for (peer_t& peer : g_peers)
        if (peer.used && peer.port == port && !memcmp(peer.ip, ip, 4))
            return &peer;

    return nullptr;
}

static peer_t* peer_add_locked(const uint8_t ip[4], uint16_t port, uint64_t now)
{
    peer_t* found = peer_find_locked(ip, port);

    if (!found)
    {
        peer_t* oldest = nullptr;

        for (peer_t& peer : g_peers)
        {
            if (!peer.used)
            {
                found = &peer;
                break;
            }

            if (!oldest || peer.seen < oldest->seen)
                oldest = &peer;
        }

        if (!found)
            found = oldest;

        memset(found, 0, sizeof(*found));
        memcpy(found->ip, ip, 4);
        found->port = port;
        found->used = true;
    }

    found->seen = now;

    return found;
}

static void forget_all_locked()
{
    for (peer_t& peer : g_peers)
        peer.used = false;

    fragment_clear(&g_fragments);
}

static bool read_block(const uint8_t* data, size_t size, size_t* at, const uint8_t** block, uint32_t* length)
{
    uint32_t value = 0;

    if (*at + sizeof(value) > size)
        return false;

    memcpy(&value, data + *at, sizeof(value));
    *at += sizeof(value);

    if (value > size - *at)
        return false;

    *block = data + *at;
    *length = value;
    *at += value;

    return true;
}

static int build_connect(const uint8_t* bundle, size_t size, uint8_t* out, size_t capacity, char* name, size_t name_size, pc_profile_t* profile)
{
    size_t at = 0;
    const uint8_t* block = nullptr;
    uint32_t length = 0;

    if (!read_block(bundle, size, &at, &block, &length) || !read_block(bundle, size, &at, &block, &length))
        return 0;

    if (at + sizeof(int32_t) > size)
        return 0;

    memcpy(&profile->version, bundle + at, sizeof(profile->version));
    at += sizeof(int32_t);

    if (!read_block(bundle, size, &at, &profile->packed, &profile->size) || !read_block(bundle, size, &at, &block, &length))
        return 0;

    char line[CONNECT_INFO_MAX + 16];

    if (length >= sizeof(line))
        return 0;

    memcpy(line, block, length);
    line[length] = 0;

    const char* const first = strchr(line, '"');
    const char* const last = strrchr(line, '"');

    if (strncmp(line, CONNECT_LINE, sizeof(CONNECT_LINE) - 1) || !first || last <= first)
        return 0;

    char info[CONNECT_INFO_MAX];
    const size_t info_size = (size_t)(last - first - 1);

    if (info_size >= sizeof(info))
        return 0;

    memcpy(info, first + 1, info_size);
    info[info_size] = 0;

    char netfield[16];
    char edited[CONNECT_INFO_MAX];
    char final_info[CONNECT_INFO_MAX];

    snprintf(netfield, sizeof(netfield), "%u", g_netfield);

    if (!info_set(info, strlen(info), "protocol", CONSOLE_PROTOCOL, edited, sizeof(edited)) || !info_set(edited, strlen(edited), "netfieldchk", netfield, final_info, sizeof(final_info)))
        return 0;

    if (!info_get(final_info, strlen(final_info), "name", name, name_size))
        str_copy(name, name_size, "a PC player");

    char xuid[24];

    profile->xuid = info_get(final_info, strlen(final_info), "xuid", xuid, sizeof(xuid)) ? strtoull(xuid, nullptr, 16) : 0;

    if (capacity < NET_OOB_HEADER + 1)
        return 0;

    const int written = snprintf((char*)out + NET_OOB_HEADER, capacity - NET_OOB_HEADER, "connect \"%s\"", final_info);

    if (written <= 0 || (size_t)written + NET_OOB_HEADER + 1 > capacity)
        return 0;

    memset(out, 0xFF, NET_OOB_HEADER);

    return (int)(NET_OOB_HEADER + (size_t)written + 1);
}

static int take_fragment(const uint8_t ip[4], uint16_t port, const uint8_t* body, size_t size, uint64_t now, uint8_t* out, size_t capacity)
{
    char name[64] = {};
    int result = 0;
    bool complete = false;
    size_t total = 0;

    spin_lock(&g_lock);

    fragment_slot_t* slot = nullptr;
    const uint8_t* const bundle = fragment_take(&g_fragments, ip, port, body, size, now, &total, &slot);

    if (bundle)
    {
        complete = true;
        pc_profile_t profile = {};

        result = build_connect(bundle, total, out, capacity, name, sizeof(name), &profile);

        if (result > 0)
            t7_profiles_from_pc(profile.xuid, profile.version, profile.packed, profile.size, ip, port);

        fragment_release(slot);

        if (result > 0)
            if (peer_t* const peer = peer_find_locked(ip, port))
                peer->joined = true;
    }

    spin_unlock(&g_lock);

    if (complete)
    {
        char where[32];

        ip_port_text(ip, port, where, sizeof(where));

        if (result > 0)
            log_info("host", "%s (%s) is connecting.", name, where);
        else
            log_warning("host", "The connect from %s could not be read.", where);
    }

    return result;
}

static bool command_is(const uint8_t* text, size_t size, const char* command, size_t* rest)
{
    const size_t length = strlen(command);

    if (size < length || strncasecmp((const char*)text, command, length))
        return false;

    if (size > length && text[length] != ' ' && text[length] != '\n' && text[length] != 0)
        return false;

    *rest = size > length ? length + 1 : length;

    return true;
}

static void answer_info(const uint8_t* argument, size_t size, const void* from)
{
    char challenge[CHALLENGE_MAX];
    size_t used = 0;

    for (size_t i = 0; i < size && used + 1 < sizeof(challenge); ++i)
    {
        const uint8_t c = argument[i];

        if (c < 32 || c >= 127 || c == '\\')
            break;

        challenge[used++] = (char)c;
    }

    challenge[used] = 0;

    char reply[NET_OOB_HEADER + sizeof(INFO_REPLY) + CHALLENGE_MAX + INFO_MAX + SHARE_INFO_MAX + 16];

    memset(reply, 0xFF, NET_OOB_HEADER);

    net_adr_t asker = {};
    const bool lan = net_sockaddr_read(from, asker.ip, &asker.port) && net_adr_is_lan(asker);

    spin_lock(&g_lock);
    const int written = snprintf(reply + NET_OOB_HEADER, sizeof(reply) - NET_OOB_HEADER, "%s\\challenge\\%s%s%s", INFO_REPLY, challenge, g_info, lan ? g_share_info : "");
    spin_unlock(&g_lock);

    if (written > 0 && (size_t)written < sizeof(reply) - NET_OOB_HEADER)
        t7_wire_send_raw(reply, NET_OOB_HEADER + (size_t)written, from, SOCKADDR_SIZE);
}

static void answer_challenge(const void* from)
{
    uint8_t reply[NET_OOB_HEADER + sizeof(CHALLENGE_REPLY) - 1 + CHALLENGE_BYTES];

    memset(reply, 0xFF, NET_OOB_HEADER);
    memcpy(reply + NET_OOB_HEADER, CHALLENGE_REPLY, sizeof(CHALLENGE_REPLY) - 1);

    if (!random_bytes(reply + NET_OOB_HEADER + sizeof(CHALLENGE_REPLY) - 1, CHALLENGE_BYTES))
        return;

    t7_wire_send_raw(reply, sizeof(reply), from, SOCKADDR_SIZE);
}

int t7_host_oob(const uint8_t* packet, size_t size, const void* from, uint8_t* out, size_t capacity)
{
    uint8_t ip[4];
    uint16_t port = 0;

    if (!g_hosting || !net_is_oob(packet, size) || !net_sockaddr_read(from, ip, &port))
        return T7_HOST_PASS;

    const uint64_t now = sceKernelGetProcessTime();
    const uint8_t* const text = packet + NET_OOB_HEADER;
    const size_t text_size = size - NET_OOB_HEADER;
    size_t rest = 0;
    const bool info = command_is(text, text_size, INFO_COMMAND, &rest);

    spin_lock(&g_lock);
    peer_add_locked(ip, port, now);
    spin_unlock(&g_lock);

    if (info)
    {
        answer_info(text + rest, text_size - rest, from);
        return 0;
    }

    if (command_is(text, text_size, CHALLENGE_COMMAND, &rest))
    {
        answer_challenge(from);
        return 0;
    }

    if (text_size > sizeof(CONNECT_LINE) - 1 && !memcmp(text, CONNECT_LINE, sizeof(CONNECT_LINE) - 1) && text[sizeof(CONNECT_LINE) - 1] != '"')
        return take_fragment(ip, port, text + sizeof(CONNECT_LINE) - 1, text_size - (sizeof(CONNECT_LINE) - 1), now, out, capacity);

    if (size > capacity)
        return 0;

    if (out != packet)
        memmove(out, packet, size);

    return (int)size;
}

bool t7_host_peer(const void* address, bool touch)
{
    uint8_t ip[4];
    uint16_t port = 0;

    if (!g_hosting || !net_sockaddr_read(address, ip, &port))
        return false;

    spin_lock(&g_lock);
    peer_t* const peer = peer_find_locked(ip, port);

    if (peer && touch)
        peer->seen = sceKernelGetProcessTime();

    spin_unlock(&g_lock);

    return peer != nullptr;
}

static const peer_t* peer_of_client_locked(const uint8_t* client)
{
    uint16_t port = 0;

    memcpy(&port, client + CLIENT_PORT, sizeof(port));

    const uint16_t swapped = (uint16_t)((port >> 8) | (port << 8));

    for (const peer_t& peer : g_peers)
        if (peer.used && peer.joined && (peer.port == port || peer.port == swapped) && !memcmp(peer.ip, client + CLIENT_ADDRESS, 4))
            return &peer;

    return nullptr;
}

bool t7_host_pc_usercmds(const uint8_t* client)
{
    if (!g_hosting || !client)
        return false;

    spin_lock(&g_lock);
    const bool pc = peer_of_client_locked(client) != nullptr;
    spin_unlock(&g_lock);

    return pc;
}

bool t7_host_known_ip(const uint8_t ip[4])
{
    if (!g_hosting || !ip)
        return false;

    bool known = false;

    spin_lock(&g_lock);

    for (const peer_t& peer : g_peers)
        if (peer.used && !memcmp(peer.ip, ip, 4))
        {
            known = true;
            break;
        }

    spin_unlock(&g_lock);

    return known;
}

bool t7_host_active()
{
    return g_hosting;
}

static bool read_map(char* out, size_t size)
{
    const uintptr_t map = (uintptr_t)get_base_address() + t7_addr::client::currentMap;

    out[0] = 0;

    if (!readable(map, MAP_NAME_SPAN))
        return false;

    size_t used = 0;

    for (const char* at = (const char*)map; used + 1 < size && used < MAP_NAME_SPAN && at[used]; ++used)
        out[used] = at[used];

    out[used] = 0;

    return used != 0;
}

static bool server_running()
{
    const uintptr_t dvar = *(const uintptr_t*)((uintptr_t)get_base_address() + t7_addr::client::dvarSvRunning);

    return dvar && t7_dvar_get_bool(dvar);
}

static void count_clients(int maximum, int* clients, int* bots)
{
    *clients = 0;
    *bots = 0;

    const uintptr_t table = *(const uintptr_t*)((uintptr_t)get_base_address() + t7_addr::server::svsClients);

    for (int i = 0; table && i < maximum; ++i)
    {
        const uintptr_t client = table + (uintptr_t)i * CLIENT_STRIDE;

        if (!readable(client, CLIENT_ADDRESS_TYPE + sizeof(uint32_t)))
            break;

        if (*(const int32_t*)client < CLIENT_CONNECTED)
            continue;

        ++*clients;

        if (*(const uint32_t*)(client + CLIENT_ADDRESS_TYPE) == ADDRESS_BOT)
            ++*bots;
    }
}

static int session_mode()
{
    const uint32_t mode = *(const uint32_t*)((uintptr_t)get_base_address() + t7_addr::client::sessionModes) & 0xF;

    return mode < (uint32_t)MODES_COUNT ? (int)mode : MODE_FALLBACK;
}

static void refresh_info(const char* map)
{
    char host[32];
    char gametype[32];
    const char* const type = t7_dvar_text("g_gametype");
    const int maximum = t7_dvar_number("sv_maxclients", MAX_CLIENTS_FALLBACK);
    int clients = 0;
    int bots = 0;

    t7_user_name(0, host, sizeof(host));
    name_filter(gametype, sizeof(gametype), type ? type : "", 0, false);
    count_clients(maximum, &clients, &bots);

    char info[INFO_MAX];
    char usermap[160] = "";
    const bool custom = map && t7_usermaps_known(map) && !t7_usermaps_stock(map);
    const char* const workshop = custom ? t7_usermaps_workshop_id(map) : nullptr;

    if (custom)
        snprintf(usermap, sizeof(usermap), "\\modName\\usermaps\\modId\\usermaps\\workshop_id\\%s\\usermapId\\%s", workshop ? workshop : "", workshop ? workshop : "");

    snprintf(info, sizeof(info), "\\gamename\\T7\\hostname\\%s\\gametype\\%s\\xuid\\%s\\mapname\\%s\\isPrivate\\0\\clients\\%d\\bots\\%d\\sv_maxclients\\%d\\protocol\\%d\\sub_protocol\\%d\\playmode\\%d\\sv_running\\1\\dedicated\\0\\hc\\0\\rounds_played\\0\\shortversion\\CoD-x\\gamemode\\%d%s",
        host, gametype, identity_ready(0) ? identity_xuid_text(0) : "0", map, clients, bots, maximum, BOIII_PROTOCOL, BOIII_SUB_PROTOCOL, session_mode(), session_mode(), usermap);

    static char s_noted[64] = "";

    if (custom && strcmp(s_noted, map))
    {
        str_copy(s_noted, sizeof(s_noted), map);
        log_strict("host", "%s is a custom map, workshop id %s", map, workshop ? workshop : "none");
    }

    g_netfield = *(const uint32_t*)((uintptr_t)get_base_address() + t7_addr::server::netFieldChecksum);

    char share[SHARE_INFO_MAX];

    t7_share_info(map, share, sizeof(share));

    spin_lock(&g_lock);
    str_copy(g_info, sizeof(g_info), info);
    str_copy(g_share_info, sizeof(g_share_info), share);
    spin_unlock(&g_lock);
}

static void announce(const char* map)
{
    net_adr_t local;
    char where[40] = "this PS5";
    const uint16_t port = t7_wire_port();

    if (net_local_address(&local) && port)
        snprintf(where, sizeof(where), "%u.%u.%u.%u:%u", local.ip[0], local.ip[1], local.ip[2], local.ip[3], port);

    log_info("host", "Server started on %s, PC players can join with: connect %s", map, where);

    char line[96];

    snprintf(line, sizeof(line), "PC players can join: connect %s", where);

    notify("%s", line);
}

static void expire(uint64_t now)
{
    char gone[PEERS_MAX][32];
    int gone_count = 0;

    spin_lock(&g_lock);

    for (peer_t& peer : g_peers)
    {
        if (!peer.used || time_since(now, peer.seen) <= PEER_TIMEOUT_US)
            continue;

        if (peer.joined)
            ip_port_text(peer.ip, peer.port, gone[gone_count++], sizeof(gone[0]));

        peer.used = false;
    }

    fragment_expire(&g_fragments, now);

    spin_unlock(&g_lock);

    for (int i = 0; i < gone_count; ++i)
        log_info("host", "%s timed out.", gone[i]);
}

bool t7_host_install()
{
    const bool patched = patch_code((uintptr_t)get_base_address() + t7_addr::server::SV_UserinfoChanged_keyBranch, NOP2, sizeof(NOP2));
    const bool usercmds = t7_usercmd_host_install();

    return patched && usercmds;
}

void t7_host_frame()
{
    char map[MAP_NAME_SPAN];
    const bool hosting = server_running() && read_map(map, sizeof(map)) && strcmp(map, FRONTEND_MAP) != 0;

    if (!hosting)
    {
        if (g_hosting)
        {
            g_hosting = false;
            g_map[0] = 0;

            spin_lock(&g_lock);
            forget_all_locked();
            spin_unlock(&g_lock);

            t7_profiles_forget_pcs();
            log_info("host", "Server shut down.");
        }

        return;
    }

    const bool fresh = !g_hosting || strcmp(map, g_map) != 0;
    const uint64_t now = sceKernelGetProcessTime();

    if (fresh || ++g_frames % FRAMES_BETWEEN_REFRESH == 0)
        refresh_info(map);

    if (fresh)
    {
        str_copy(g_map, sizeof(g_map), map);
        g_hosting = true;
        announce(map);
    }

    expire(now);
}
