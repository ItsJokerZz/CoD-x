#include "includes.hpp"
#include "SHARED/core/text.hpp"

static constexpr int PROBES_PER_TICK = 16;
static constexpr uint64_t PROBE_SPACING_US = 40 * 1000;
static constexpr uint64_t RESEND_AFTER_US = 700 * 1000;
static constexpr int RESENDS_MAX = 2;
static constexpr uint64_t MASTER_GRACE_US = 1000 * 1000;
static constexpr uint64_t MASTER_TIMEOUT_US = 10 * 1000 * 1000;
static constexpr uint64_t STALE_GRACE_US = 4 * 1000 * 1000;
static constexpr uint64_t MAX_PING_MS = 9999;
static constexpr uint64_t QUERY_RESEND_US = 700 * 1000;
static constexpr unsigned QUERY_POLL_US = 20 * 1000;
static constexpr size_t QUERY_INFO_SIZE = 1400;
static constexpr size_t CHALLENGE_SIZE = 16;
static constexpr int CHALLENGE_HISTORY = 8;
static constexpr int KNOWN_MAX = 384;
static constexpr int PENDING_MAX = KNOWN_MAX * 2;
static constexpr int MASTERS_MAX = 2;
static constexpr int SLOTS_INITIAL = 256;
static constexpr size_t SERVERS_FILE_MAX = 64 * 1024;
static constexpr size_t SERVERS_TEXT_SIZE = KNOWN_MAX * 24 + 512;
static constexpr int HTTPS_PAGE_SIZE = 100;
static constexpr int HTTPS_PAGES_MAX = 4;
static constexpr size_t HTTPS_BODY_MAX = 192 * 1024;
static constexpr uint16_t HTTPS_PORT = 443;
static constexpr int64_t PORT_MAX = 65535;
static constexpr int64_t COUNT_MAX = 65535;
static constexpr char SERVERS_HEADER[] =
    "# CoD-x server list\n"
    "# One ip:port per line, rewritten after a master query finds new servers.\n"
    "# Add your own below. They are probed with the master list and kept\n"
    "# even when the master does not list them.\n"
    "\n";

struct server_slot_t
{
    server_entry_t entry;
    uint64_t       sent_at;
    bool           stale;
};

struct server_list_t
{
    volatile int            lock;
    const server_profile_t* profile;
    net_adr_t               master[MASTERS_MAX];
    bool                    master_resolved[MASTERS_MAX];
    bool                    master_answered[MASTERS_MAX];
    int                     masters_asked;
    int                     masters_answered;
    bool                    requesting;
    bool                    refresh_wanted;
    uint64_t                requested_at;
    uint64_t                answered_at;
    uint64_t                last_probe_at;
    uint64_t                last_sent_at;
    int                     resends;
    uint64_t                random;
    uint32_t                revision;
    char                    challenge[CHALLENGE_SIZE];
    char                    earlier[CHALLENGE_HISTORY][CHALLENGE_SIZE];
    int                     earlier_next;
    int                     slot_count;
    int                     slot_capacity;
    server_slot_t*          slots;
    int                     pending_count;
    int                     pending_cursor;
    net_adr_t               pending[PENDING_MAX];
    int                     known_count;
    net_adr_t               known[KNOWN_MAX];
    bool                    query_active;
    bool                    query_done;
    net_adr_t               query_target;
    server_entry_t          query_entry;
    size_t                  query_info_size;
    char                    query_info[QUERY_INFO_SIZE];
};

struct titled_profile_t
{
    game             title;
    server_profile_t profile;
};

static const titled_profile_t g_profiles[] =
{
    { game::IW6, { "IW6",       "IW6", 1, "server.alterware.dev", 20810, "",                     27016, master_transport::UdpGetServers, "servers.txt" } },
    { game::S1,  { "S1",        "S1",  1, "server.alterware.dev", 20810, "",                     27016, master_transport::UdpGetServers, "servers.txt" } },
    { game::H1,  { "H1-Mod",   "H1",  2, "h1.auroramod.dev",     20810, "",                     27016, master_transport::UdpGetServers, "servers.txt" } },
    { game::H1,  { "HorizonMW", "HMW", 3, "api.horizonmw.org",    443,   "/game-servers/public", 27016, master_transport::HttpsJson,     "servers_hmw.txt" } },
    { game::T7,  { "T7",        "T7",  8, "master.ezz.lol",       20810, "",                     27017, master_transport::UdpGetServers, "servers.txt", "m.ezz.lol" } },
};

static server_list_t g_lists[SERVER_LISTS_MAX];
static volatile int g_registry_lock = 0;
static int g_open_count = 0;

static void make_challenge_locked(server_list_t* list)
{
    static const char digits[] = "0123456789abcdef";

    if (list->challenge[0])
    {
        memcpy(list->earlier[list->earlier_next], list->challenge, CHALLENGE_SIZE);
        list->earlier_next = (list->earlier_next + 1) % CHALLENGE_HISTORY;
    }

    for (size_t i = 0; i + 1 < CHALLENGE_SIZE; ++i)
    {
        uint64_t x = list->random;

        x ^= x << 13;
        x ^= x >> 7;
        x ^= x << 17;

        list->random = x;
        list->challenge[i] = digits[(x >> 32) & 15];
    }

    list->challenge[CHALLENGE_SIZE - 1] = 0;
}

static bool known_add_locked(server_list_t* list, const net_adr_t& adr)
{
    if (list->known_count >= KNOWN_MAX)
        return false;

    for (int i = 0; i < list->known_count; ++i)
        if (net_adr_equal(list->known[i], adr))
            return false;

    list->known[list->known_count++] = adr;
    return true;
}

static server_slot_t* find_or_add_slot_locked(server_list_t* list, const net_adr_t& adr)
{
    for (int i = 0; i < list->slot_count; ++i)
        if (net_adr_equal(list->slots[i].entry.address, adr))
            return &list->slots[i];

    if (list->slot_count >= list->slot_capacity)
    {
        const int next = list->slot_capacity ? list->slot_capacity * 2 : SLOTS_INITIAL;
        server_slot_t* const grown = (server_slot_t*)codx_realloc(list->slots, sizeof(server_slot_t) * (size_t)next);

        if (!grown)
            return nullptr;

        list->slots = grown;
        list->slot_capacity = next;
    }

    server_slot_t* slot = &list->slots[list->slot_count++];

    memset(slot, 0, sizeof(*slot));
    slot->entry.address = adr;
    slot->entry.ping_ms = -1;
    slot->entry.game_mode = -1;

    return slot;
}

static bool asked_locked(const server_list_t* list, const net_adr_t& adr)
{
    for (int i = 0; i < list->slot_count; ++i)
        if (net_adr_equal(list->slots[i].entry.address, adr))
            return list->slots[i].sent_at || !list->slots[i].stale;

    return false;
}

static void pending_add_locked(server_list_t* list, const net_adr_t& adr)
{
    if (list->pending_count >= PENDING_MAX || asked_locked(list, adr))
        return;

    for (int i = 0; i < list->pending_count; ++i)
        if (net_adr_equal(list->pending[i], adr))
            return;

    list->pending[list->pending_count++] = adr;
}

static void read_entry(const char* info, size_t size, server_entry_t* entry)
{
    info_get(info, size, "hostname", entry->host_name, sizeof(entry->host_name));
    info_get(info, size, "mapname", entry->map_name, sizeof(entry->map_name));
    info_get(info, size, "gametype", entry->game_type, sizeof(entry->game_type));

    entry->clients = info_int(info, size, "clients", 0);
    entry->bots = info_int(info, size, "bots", 0);
    entry->max_clients = info_int(info, size, "sv_maxclients", 0);
    entry->is_private = info_int(info, size, "isPrivate", 0) != 0;
    entry->hardcore = info_int(info, size, "hc", 0) != 0;
    entry->game_mode = info_int(info, size, "gamemode", -1);

    info_get(info, size, "description", entry->description, sizeof(entry->description));
    info_get(info, size, "modName", entry->mod_name, sizeof(entry->mod_name));

    if (!entry->mod_name[0])
        info_get(info, size, "fs_game", entry->mod_name, sizeof(entry->mod_name));

    info_get(info, size, "sv_motd", entry->motd, sizeof(entry->motd));

    if (entry->clients < 0)
        entry->clients = 0;

    if (entry->bots < 0)
        entry->bots = 0;

    if (entry->max_clients < 0)
        entry->max_clients = 0;
}

static bool profile_valid(const server_profile_t* profile)
{
    if (!profile || !profile->name || !profile->game_name || !profile->master_host || !profile->default_port || !profile->servers_file || !profile->servers_file[0])
        return false;

    return profile->transport != master_transport::HttpsJson || (profile->master_path && profile->master_path[0] == '/');
}

static bool servers_path(server_list_t* list, char* out, size_t size)
{
    const server_profile_t* profile = list->profile;

    return profile && data_path(out, size, profile->servers_file);
}

static void save_known(server_list_t* list)
{
    char path[256];

    if (servers_path(list, path, sizeof(path)))
        serverlist_save(list, path);
}

static bool apply_udp_reply(server_list_t* list, const net_adr_t& from, const net_adr_t* listed, int count)
{
    spin_lock(&list->lock);

    int which = -1;

    for (int i = 0; list->profile && i < MASTERS_MAX && which < 0; ++i)
        if (list->master_resolved[i] && !list->master_answered[i] && net_adr_equal(from, list->master[i]))
            which = i;

    if (!list->profile || list->profile->transport != master_transport::UdpGetServers || which < 0)
    {
        spin_unlock(&list->lock);
        return false;
    }

    list->master_answered[which] = true;

    ++list->masters_answered;
    list->answered_at = sceKernelGetProcessTime();

    if (list->masters_answered >= list->masters_asked)
        list->requesting = false;

    if (!count)
    {
        spin_unlock(&list->lock);
        log_warning("servers", "master %d's reply had no usable records", which + 1);
        return true;
    }

    int fresh = 0;

    list->pending_count = 0;
    list->pending_cursor = 0;

    for (int i = 0; i < count; ++i)
    {
        pending_add_locked(list, listed[i]);

        if (known_add_locked(list, listed[i]))
            ++fresh;
    }

    for (int i = 0; i < list->known_count; ++i)
        pending_add_locked(list, list->known[i]);

    ++list->revision;

    spin_unlock(&list->lock);

    log_info("servers", "master %d listed %d servers", which + 1, count);

    if (fresh)
        save_known(list);

    return true;
}

static void on_servers_response(const net_adr_t& from, const char* data, size_t size)
{
    net_adr_t listed[KNOWN_MAX];
    const int count = serverlist_parse_master(data, size, listed, KNOWN_MAX);

    for (server_list_t& list : g_lists)
        if (apply_udp_reply(&list, from, listed, count))
            return;
}

static bool handle_info(server_list_t* list, const net_adr_t& from, const char* data, size_t size)
{
    char challenge[CHALLENGE_SIZE];
    char earlier[CHALLENGE_HISTORY][CHALLENGE_SIZE];

    spin_lock(&list->lock);

    const server_profile_t* profile = list->profile;
    memcpy(challenge, list->challenge, sizeof(challenge));
    memcpy(earlier, list->earlier, sizeof(earlier));

    spin_unlock(&list->lock);

    if (!profile)
        return false;

    bool matched = info_equals(data, size, "challenge", challenge);

    for (int i = 0; i < CHALLENGE_HISTORY && !matched; ++i)
        matched = earlier[i][0] && info_equals(data, size, "challenge", earlier[i]);

    if (!matched)
        return false;

    if (!info_equals(data, size, "gamename", profile->game_name))
        return true;

    server_entry_t fresh;
    memset(&fresh, 0, sizeof(fresh));
    read_entry(data, size, &fresh);

    const bool running = info_int(data, size, "sv_running", 1) != 0;
    const uint64_t now = sceKernelGetProcessTime();

    spin_lock(&list->lock);

    if (list->query_active && net_adr_equal(list->query_target, from))
    {
        list->query_entry = fresh;
        list->query_info_size = size < QUERY_INFO_SIZE ? size : QUERY_INFO_SIZE;
        memcpy(list->query_info, data, list->query_info_size);
        list->query_entry.address = from;
        list->query_entry.answered = true;
        list->query_entry.ping_ms = -1;
        list->query_done = true;
    }

    server_slot_t* slot = find_or_add_slot_locked(list, from);

    if (slot)
    {
        const server_entry_t before = slot->entry;

        fresh.address = from;
        fresh.answered = running;
        fresh.ping_ms = before.ping_ms;

        if (slot->sent_at)
        {
            const uint64_t elapsed = (now - slot->sent_at) / 1000;

            fresh.ping_ms = (int)(elapsed > MAX_PING_MS ? MAX_PING_MS : elapsed);
            slot->sent_at = 0;
        }

        slot->entry = fresh;
        slot->stale = false;

        ++list->revision;
    }

    spin_unlock(&list->lock);

    return true;
}

static void on_info_response(const net_adr_t& from, const char* data, size_t size)
{
    for (server_list_t& list : g_lists)
        if (handle_info(&list, from, data, size))
            return;
}

static bool parse_ipv4(const char* text, uint8_t* out)
{
    for (int part = 0; part < 4; ++part)
    {
        if (*text < '0' || *text > '9')
            return false;

        int value = 0;
        int digits = 0;

        while (*text >= '0' && *text <= '9')
        {
            value = value * 10 + (*text - '0');

            if (++digits > 3 || value > 255)
                return false;

            ++text;
        }

        out[part] = (uint8_t)value;

        if (part < 3)
        {
            if (*text != '.')
                return false;

            ++text;
        }
    }

    return *text == 0;
}

static bool read_count(json_t* json, int* out)
{
    int64_t value;

    if (!json_integer(json, &value))
        return false;

    *out = (int)(value < 0 ? 0 : value > COUNT_MAX ? COUNT_MAX : value);
    return true;
}

static bool read_hmw_server(json_t* json, server_entry_t* entry)
{
    if (!json_object(json))
    {
        json_skip(json);
        return false;
    }

    char key[32];
    char address[24] = {};
    char name[sizeof(entry->host_name)] = {};
    int64_t port = 0;

    memset(entry, 0, sizeof(*entry));
    entry->game_mode = -1;

    while (json_member(json, key, sizeof(key)))
    {
        bool read = false;

        if (!strcmp(key, "serverIp"))
            read = json_string(json, address, sizeof(address));
        else if (!strcmp(key, "serverPort"))
            read = json_integer(json, &port);
        else if (!strcmp(key, "hostname"))
            read = json_string(json, entry->host_name, sizeof(entry->host_name));
        else if (!strcmp(key, "name"))
            read = json_string(json, name, sizeof(name));
        else if (!strcmp(key, "currentMap"))
            read = json_string(json, entry->map_name, sizeof(entry->map_name));
        else if (!strcmp(key, "gameMode"))
            read = json_string(json, entry->game_type, sizeof(entry->game_type));
        else if (!strcmp(key, "currentPlayers"))
            read = read_count(json, &entry->clients);
        else if (!strcmp(key, "maxPlayers"))
            read = read_count(json, &entry->max_clients);
        else if (!strcmp(key, "botCount"))
            read = read_count(json, &entry->bots);
        else if (!strcmp(key, "isPasswordProtected"))
            read = json_boolean(json, &entry->is_private);

        if (!read)
            json_skip(json);
    }

    if (!entry->host_name[0])
        str_copy(entry->host_name, sizeof(entry->host_name), name);

    if (!parse_ipv4(address, entry->address.ip) || port < 1 || port > PORT_MAX)
        return false;

    entry->address.port = (uint16_t)port;

    if (!(entry->address.ip[0] | entry->address.ip[1] | entry->address.ip[2] | entry->address.ip[3]))
        return false;

    entry->answered = true;
    entry->ping_ms = -1;

    return true;
}

static void read_hmw_meta(json_t* json, int* pages)
{
    char key[16];

    if (!json_object(json))
    {
        json_skip(json);
        return;
    }

    while (json_member(json, key, sizeof(key)))
    {
        int64_t value;

        if (!strcmp(key, "totalPages") && json_integer(json, &value))
            *pages = value < 1 ? 1 : value > HTTPS_PAGES_MAX ? HTTPS_PAGES_MAX : (int)value;
        else
            json_skip(json);
    }
}

static void apply_listed_entries(server_list_t* list, const server_entry_t* entries, int count)
{
    int fresh = 0;

    spin_lock(&list->lock);

    const server_profile_t* profile = list->profile;

    list->pending_count = 0;
    list->pending_cursor = 0;

    for (int i = 0; i < count; ++i)
    {
        if (list->pending_count < KNOWN_MAX)
            list->pending[list->pending_count++] = entries[i].address;

        server_slot_t* slot = find_or_add_slot_locked(list, entries[i].address);

        if (!slot)
            break;

        slot->entry = entries[i];
        slot->stale = false;
        slot->sent_at = 0;

        if (known_add_locked(list, entries[i].address))
            ++fresh;
    }

    list->requesting = false;
    ++list->revision;

    spin_unlock(&list->lock);

    log_info("servers", "%s master listed %d servers", profile ? profile->name : "the", count);

    if (fresh)
        save_known(list);
}

static bool page_url(const server_profile_t* profile, int page, char* out, size_t size)
{
    char port[8] = "";

    if (profile->master_port && profile->master_port != HTTPS_PORT)
        snprintf(port, sizeof(port), ":%u", (unsigned)profile->master_port);

    const int length = snprintf(out, size, "https://%s%s%s?limit=%d&page=%d", profile->master_host, port, profile->master_path, HTTPS_PAGE_SIZE, page);

    return length > 0 && (size_t)length < size;
}

static int merge_unique(server_entry_t* entries, int kept, int added)
{
    int total = kept;

    for (int i = 0; i < added; ++i)
    {
        const server_entry_t entry = entries[kept + i];
        bool duplicate = false;

        for (int j = 0; j < total && !duplicate; ++j)
            duplicate = net_adr_equal(entries[j].address, entry.address);

        if (!duplicate)
            entries[total++] = entry;
    }

    return total;
}

static bool refresh_https(server_list_t* list, const server_profile_t* profile)
{
    server_entry_t* found = (server_entry_t*)codx_malloc(sizeof(server_entry_t) * KNOWN_MAX);
    char* body = (char*)codx_malloc(HTTPS_BODY_MAX);

    if (!found || !body)
    {
        codx_free(found);
        codx_free(body);
        log_warning("servers", "out of memory while requesting the %s master list", profile->name);
        return false;
    }

    spin_lock(&list->lock);
    list->requesting = true;
    list->requested_at = sceKernelGetProcessTime();
    spin_unlock(&list->lock);

    int count = 0;
    int pages = 1;
    bool ok = true;

    for (int page = 1; page <= pages && count < KNOWN_MAX; ++page)
    {
        char url[256];
        size_t size = 0;

        if (!page_url(profile, page, url, sizeof(url)) || !https_get(url, body, HTTPS_BODY_MAX, &size))
        {
            ok = false;
            break;
        }

        int total_pages = 1;
        const int got = serverlist_parse_hmw(body, size, found + count, KNOWN_MAX - count, &total_pages);

        if (got < 0)
        {
            log_warning("servers", "%s's master did not send a server list", profile->name);
            ok = false;
            break;
        }

        count = merge_unique(found, count, got);
        pages = total_pages;

        if (!got)
            break;
    }

    codx_free(body);

    const bool usable = ok || count > 0;

    if (usable)
    {
        apply_listed_entries(list, found, count);
    }
    else
    {
        spin_lock(&list->lock);
        list->requesting = false;
        spin_unlock(&list->lock);
    }

    codx_free(found);

    return usable;
}

static bool resolve_master(server_list_t* list, int index, const char* host, uint16_t port, net_adr_t* out)
{
    spin_lock(&list->lock);

    const bool resolved = list->master_resolved[index];
    *out = list->master[index];

    spin_unlock(&list->lock);

    if (resolved)
        return true;

    char target[160];

    snprintf(target, sizeof(target), "%s:%u", host, (unsigned)port);

    if (!net_adr_parse(target, out, port))
    {
        log_warning("servers", "could not resolve the master server %s", target);
        return false;
    }

    spin_lock(&list->lock);
    list->master[index] = *out;
    list->master_resolved[index] = true;
    spin_unlock(&list->lock);

    return true;
}

static bool refresh_udp(server_list_t* list, const server_profile_t* profile)
{
    const char* const hosts[MASTERS_MAX] = { profile->master_host, profile->backup_host };
    net_adr_t masters[MASTERS_MAX];
    bool usable[MASTERS_MAX] = {};
    int count = 0;

    for (int i = 0; i < MASTERS_MAX; ++i)
    {
        if (!hosts[i] || !hosts[i][0] || !resolve_master(list, i, hosts[i], profile->master_port, &masters[i]))
            continue;

        bool same = false;

        for (int j = 0; j < i && !same; ++j)
            same = usable[j] && net_adr_equal(masters[j], masters[i]);

        usable[i] = !same;
        count += usable[i] ? 1 : 0;
    }

    if (!count)
        return false;

    char query[64];
    snprintf(query, sizeof(query), "%s %d full empty", profile->game_name, profile->protocol);

    spin_lock(&list->lock);
    list->requesting = true;
    list->requested_at = sceKernelGetProcessTime();
    list->masters_answered = 0;
    list->masters_asked = count;

    for (int i = 0; i < MASTERS_MAX; ++i)
        list->master_answered[i] = !usable[i];

    spin_unlock(&list->lock);

    int sent = 0;

    for (int i = 0; i < MASTERS_MAX; ++i)
    {
        if (!usable[i])
            continue;

        if (net_send_oob(masters[i], "getservers", query))
        {
            ++sent;
            continue;
        }

        spin_lock(&list->lock);
        list->master_answered[i] = true;
        --list->masters_asked;

        if (list->masters_answered >= list->masters_asked)
            list->requesting = false;

        spin_unlock(&list->lock);
    }

    return sent > 0;
}

const server_profile_t* server_profile(game title, int index)
{
    for (const titled_profile_t& entry : g_profiles)
        if (entry.title == title && index-- == 0)
            return &entry.profile;

    return nullptr;
}

server_list_t* serverlist_open(const server_profile_t* profile)
{
    if (!profile_valid(profile))
        return nullptr;

    if (!net_ready() && !net_init())
        return nullptr;

    spin_lock(&g_registry_lock);

    server_list_t* list = nullptr;

    for (server_list_t& candidate : g_lists)
    {
        spin_lock(&candidate.lock);

        const server_profile_t* current = candidate.profile;

        spin_unlock(&candidate.lock);

        if (current == profile)
        {
            spin_unlock(&g_registry_lock);
            return &candidate;
        }

        if (!current && !list)
            list = &candidate;
    }

    if (!list)
    {
        spin_unlock(&g_registry_lock);
        log_warning("servers", "all %d server lists are already open", SERVER_LISTS_MAX);
        return nullptr;
    }

    const bool first = g_open_count == 0;

    ++g_open_count;

    spin_lock(&list->lock);

    list->profile = profile;
    list->random = fnv1a64(&profile, sizeof(profile)) ^ sceKernelGetProcessTime() ^ (uint64_t)(uintptr_t)list;

    if (!list->random)
        list->random = 0x9E3779B97F4A7C15ull;

    make_challenge_locked(list);

    spin_unlock(&list->lock);
    spin_unlock(&g_registry_lock);

    if (first)
    {
        net_on("getServersResponse", on_servers_response);
        net_on("infoResponse", on_info_response);
    }

    char path[256];

    if (servers_path(list, path, sizeof(path)))
        serverlist_load(list, path);

    return list;
}

server_list_t* serverlist_find(const server_profile_t* profile)
{
    if (!profile)
        return nullptr;

    server_list_t* found = nullptr;

    spin_lock(&g_registry_lock);

    for (server_list_t& candidate : g_lists)
    {
        spin_lock(&candidate.lock);

        const bool match = candidate.profile == profile;

        spin_unlock(&candidate.lock);

        if (match)
        {
            found = &candidate;
            break;
        }
    }

    spin_unlock(&g_registry_lock);

    return found;
}

void serverlist_request_refresh(server_list_t* list)
{
    if (!list)
        return;

    spin_lock(&list->lock);

    if (list->profile)
        list->refresh_wanted = true;

    spin_unlock(&list->lock);
}

bool serverlist_take_refresh(server_list_t* list)
{
    if (!list)
        return false;

    spin_lock(&list->lock);

    const bool wanted = list->refresh_wanted;

    list->refresh_wanted = false;

    spin_unlock(&list->lock);

    return wanted;
}

void serverlist_close(server_list_t* list)
{
    if (!list)
        return;

    spin_lock(&g_registry_lock);

    spin_lock(&list->lock);

    const bool open = list->profile != nullptr;

    codx_free(list->slots);
    memset((void*)list, 0, sizeof(*list));

    spin_unlock(&list->lock);

    const bool last = open && --g_open_count == 0;

    spin_unlock(&g_registry_lock);

    if (last)
    {
        net_on("getServersResponse", nullptr);
        net_on("infoResponse", nullptr);
    }
}

bool serverlist_refresh(server_list_t* list)
{
    if (!list)
        return false;

    spin_lock(&list->lock);

    const server_profile_t* profile = list->profile;

    if (!profile)
    {
        spin_unlock(&list->lock);
        return false;
    }

    for (int i = 0; i < list->slot_count; ++i)
    {
        list->slots[i].stale = true;
        list->slots[i].sent_at = 0;
    }

    list->pending_count = 0;
    list->pending_cursor = 0;

    for (int i = 0; profile->transport == master_transport::UdpGetServers && i < list->known_count && list->pending_count < KNOWN_MAX; ++i)
        list->pending[list->pending_count++] = list->known[i];

    list->requesting = false;
    list->resends = 0;
    ++list->revision;
    make_challenge_locked(list);

    spin_unlock(&list->lock);

    if (profile->transport == master_transport::HttpsJson)
        return refresh_https(list, profile);

    return refresh_udp(list, profile);
}

void serverlist_tick(server_list_t* list)
{
    if (!list)
        return;

    const uint64_t now = sceKernelGetProcessTime();
    net_adr_t batch[PROBES_PER_TICK];
    char challenge[CHALLENGE_SIZE];
    int count = 0;

    spin_lock(&list->lock);

    if (!list->profile)
    {
        spin_unlock(&list->lock);
        return;
    }

    if (list->profile->transport == master_transport::UdpGetServers && list->requesting && (now - list->requested_at > MASTER_TIMEOUT_US || (list->masters_answered && now - list->answered_at > MASTER_GRACE_US)))
    {
        list->requesting = false;
        ++list->revision;
    }

    if (!list->requesting && list->pending_cursor >= list->pending_count && now - list->last_probe_at >= STALE_GRACE_US)
    {
        int kept = 0;

        for (int i = 0; i < list->slot_count; ++i)
        {
            if (list->slots[i].stale)
                continue;

            if (kept != i)
                list->slots[kept] = list->slots[i];

            ++kept;
        }

        if (kept != list->slot_count)
        {
            list->slot_count = kept;
            ++list->revision;
        }
    }

    if (!list->requesting && list->pending_cursor >= list->pending_count && list->resends < RESENDS_MAX && list->last_sent_at && now - list->last_sent_at >= RESEND_AFTER_US)
    {
        ++list->resends;
        list->pending_count = 0;
        list->pending_cursor = 0;

        for (int i = 0; i < list->slot_count && list->pending_count < PENDING_MAX; ++i)
            if (list->slots[i].sent_at)
                list->pending[list->pending_count++] = list->slots[i].entry.address;

        list->last_sent_at = now;
    }

    if (now - list->last_probe_at >= PROBE_SPACING_US)
    {
        list->last_probe_at = now;

        while (count < PROBES_PER_TICK && list->pending_cursor < list->pending_count)
        {
            const net_adr_t adr = list->pending[list->pending_cursor++];
            server_slot_t* slot = find_or_add_slot_locked(list, adr);

            if (slot)
                slot->sent_at = now;

            batch[count++] = adr;
            list->last_sent_at = now;
        }
    }

    memcpy(challenge, list->challenge, sizeof(challenge));

    spin_unlock(&list->lock);

    for (int i = 0; i < count; ++i)
    {
        if (net_send_oob(batch[i], "getInfo", challenge))
            continue;

        spin_lock(&list->lock);

        server_slot_t* slot = find_or_add_slot_locked(list, batch[i]);

        if (slot)
            slot->sent_at = 0;

        spin_unlock(&list->lock);
    }
}

bool serverlist_probe(server_list_t* list, const char* address)
{
    if (!list)
        return false;

    char challenge[CHALLENGE_SIZE];

    spin_lock(&list->lock);

    const server_profile_t* profile = list->profile;
    memcpy(challenge, list->challenge, sizeof(challenge));

    spin_unlock(&list->lock);

    net_adr_t target;

    if (!profile || !net_adr_parse(address, &target, profile->default_port))
    {
        log_info("servers", "bad address: %s", address ? address : "(null)");
        return false;
    }

    return net_send_oob(target, "getInfo", challenge);
}

bool serverlist_broadcast(server_list_t* list, uint16_t port)
{
    if (!list || !port)
        return false;

    char challenge[CHALLENGE_SIZE];

    spin_lock(&list->lock);

    memcpy(challenge, list->challenge, sizeof(challenge));

    spin_unlock(&list->lock);

    net_adr_t target = {};

    target.ip[0] = target.ip[1] = target.ip[2] = target.ip[3] = 255;
    target.port = port;

    return net_send_oob(target, "getInfo", challenge);
}

bool serverlist_query(server_list_t* list, const char* address, server_entry_t* out, unsigned timeout_ms)
{
    if (!list || !out || !address)
        return false;

    spin_lock(&list->lock);

    const server_profile_t* profile = list->profile;

    spin_unlock(&list->lock);

    net_adr_t target;

    if (!profile || !net_adr_parse(address, &target, profile->default_port))
        return false;

    spin_lock(&list->lock);

    list->query_target = target;
    list->query_done = false;
    list->query_active = true;

    spin_unlock(&list->lock);

    bool answered = false;
    uint64_t sent_at = 0;
    const uint64_t started = sceKernelGetProcessTime();

    while (!answered && (sceKernelGetProcessTime() - started) / 1000 < timeout_ms)
    {
        const uint64_t now = sceKernelGetProcessTime();

        if (!sent_at || now - sent_at >= QUERY_RESEND_US)
        {
            serverlist_probe(list, address);
            sent_at = now;
        }

        sceKernelUsleep(QUERY_POLL_US);

        spin_lock(&list->lock);

        if (list->query_done)
        {
            *out = list->query_entry;
            answered = true;
        }

        spin_unlock(&list->lock);
    }

    spin_lock(&list->lock);

    list->query_active = false;

    spin_unlock(&list->lock);

    return answered;
}

size_t serverlist_query_info(server_list_t* list, char* out, size_t size)
{
    spin_lock(&list->lock);

    const size_t used = list->query_done && list->query_info_size < size ? list->query_info_size : 0;

    memcpy(out, list->query_info, used);
    spin_unlock(&list->lock);

    if (size)
        out[used] = 0;

    return used;
}

bool serverlist_searching(server_list_t* list)
{
    if (!list)
        return false;

    spin_lock(&list->lock);

    const bool searching = list->requesting || (!list->resends && list->pending_cursor < list->pending_count);

    spin_unlock(&list->lock);

    return searching;
}


uint32_t serverlist_revision(server_list_t* list)
{
    if (!list)
        return 0;

    spin_lock(&list->lock);

    const uint32_t revision = list->revision;

    spin_unlock(&list->lock);

    return revision;
}

int serverlist_count(server_list_t* list)
{
    if (!list)
        return 0;

    spin_lock(&list->lock);

    const int count = list->slot_count;

    spin_unlock(&list->lock);

    return count;
}

bool serverlist_get(server_list_t* list, int index, server_entry_t* out)
{
    if (!list || !out)
        return false;

    spin_lock(&list->lock);

    const bool ok = index >= 0 && index < list->slot_count;

    if (ok)
        *out = list->slots[index].entry;

    spin_unlock(&list->lock);

    return ok;
}

int serverlist_snapshot(server_list_t* list, server_entry_t* out, int max)
{
    if (!list || !out || max <= 0)
        return 0;

    int count = 0;

    spin_lock(&list->lock);

    for (int i = 0; i < list->slot_count && count < max; ++i)
        if (list->slots[i].entry.answered)
            out[count++] = list->slots[i].entry;

    spin_unlock(&list->lock);

    return count;
}

int serverlist_load(server_list_t* list, const char* path)
{
    if (!list || !path)
        return -1;

    const server_profile_t* profile = list->profile;

    if (!profile)
        return -1;

    size_t size = 0;
    char* text = (char*)file_read_all(path, SERVERS_FILE_MAX, &size);

    if (!text)
        return -1;

    int added = 0;
    int bad = 0;

    for (char* line = text; *line;)
    {
        char* end = line;

        while (*end && *end != '\n')
            ++end;

        const bool last = !*end;
        *end = 0;

        char* start = line;

        while (is_whitespace(*start))
            ++start;

        char* stop = end;

        while (stop > start && is_whitespace(stop[-1]))
            *--stop = 0;

        if (*start && *start != '#' && !(start[0] == '/' && start[1] == '/'))
        {
            net_adr_t adr;

            if (net_adr_parse(start, &adr, profile->default_port))
            {
                spin_lock(&list->lock);

                if (known_add_locked(list, adr))
                    ++added;

                spin_unlock(&list->lock);
            }
            else
            {
                ++bad;
            }
        }

        if (last)
            break;

        line = end + 1;
    }

    codx_free(text);

    if (bad)
        log_warning("servers", "%s: %d line(s) are not server addresses", profile->servers_file, bad);

    return added;
}

bool serverlist_save(server_list_t* list, const char* path)
{
    if (!list || !path)
        return false;

    net_adr_t known[KNOWN_MAX];

    spin_lock(&list->lock);

    const int count = list->known_count;
    memcpy(known, list->known, sizeof(net_adr_t) * (size_t)count);

    spin_unlock(&list->lock);

    char text[SERVERS_TEXT_SIZE];
    size_t used = str_copy(text, sizeof(text), SERVERS_HEADER);

    for (int i = 0; i < count; ++i)
    {
        const int length = snprintf(text + used, sizeof(text) - used, "%s\n", net_adr_text(known[i]).text);

        if (length <= 0 || used + (size_t)length >= sizeof(text))
            break;

        used += (size_t)length;
    }

    const bool ok = file_write_atomic(path, text, used);

    if (!ok)
        log_warning("servers", "could not write %s", path);

    return ok;
}

int serverlist_parse_master(const char* data, size_t size, net_adr_t* out, int max)
{
    if (!data || !out || max <= 0)
        return 0;

    size_t start = 0;
    bool found = false;

    if (size >= 8 && data[0] == '\\' && data[7] == '\\')
    {
        start = 1;
        found = true;
    }

    for (size_t i = 0; !found && i + 6 < size; ++i)
    {
        if (data[i + 6] == '\\')
        {
            start = i;
            found = true;
        }
    }

    int count = 0;

    for (size_t i = start; found && i + 6 < size && count < max; i += 7)
    {
        if (data[i + 6] != '\\')
            break;

        net_adr_t adr;
        memset(&adr, 0, sizeof(adr));
        memcpy(adr.ip, data + i, sizeof(adr.ip));
        adr.port = (uint16_t)(((uint8_t)data[i + 4] << 8) | (uint8_t)data[i + 5]);

        if (!adr.port || !(adr.ip[0] | adr.ip[1] | adr.ip[2] | adr.ip[3]))
            continue;

        bool duplicate = false;

        for (int j = 0; j < count && !duplicate; ++j)
            duplicate = net_adr_equal(out[j], adr);

        if (!duplicate)
            out[count++] = adr;
    }

    return count;
}

int serverlist_parse_hmw(const char* data, size_t size, server_entry_t* out, int max, int* pages)
{
    if (pages)
        *pages = 1;

    if (!data || !out || max <= 0)
        return -1;

    json_t json;
    json_init(&json, data, size);

    if (!json_object(&json))
        return -1;

    int count = 0;
    int total_pages = 1;
    char key[16];

    while (json_member(&json, key, sizeof(key)))
    {
        if (!strcmp(key, "data") && json_array(&json))
        {
            while (json_item(&json))
            {
                server_entry_t entry;

                if (!read_hmw_server(&json, &entry) || count >= max)
                    continue;

                bool duplicate = false;

                for (int i = 0; i < count && !duplicate; ++i)
                    duplicate = net_adr_equal(out[i].address, entry.address);

                if (!duplicate)
                    out[count++] = entry;
            }
        }
        else if (!strcmp(key, "meta"))
        {
            read_hmw_meta(&json, &total_pages);
        }
        else
        {
            json_skip(&json);
        }
    }

    if (pages)
        *pages = total_pages;

    return count;
}
