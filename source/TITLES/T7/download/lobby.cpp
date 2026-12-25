#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/download/lobby_internal.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;
using namespace t7_lobby;

EMBED_TEXT(t7_lobby_vm_lua, "source/data/T7/lua/lobby/launch_wait.lua");

static constexpr uint8_t VERSION = 2;
static constexpr uint8_t KIND_GUEST = 1;
static constexpr uint8_t KIND_HOST = 2;
static constexpr int MEMBERS_MAX = 18;
static constexpr int BANS_MAX = 128;
static constexpr int HASHES_MAX = MAP_CAPACITY;
static constexpr int HASHES_EACH = 240;
static constexpr size_t PACKET_MAX = 1200;
static constexpr size_t HOST_BLOB_SIZE = 37;
static constexpr size_t HOST_SLOT_SIZE = 6;
static constexpr size_t TASK_DEFINITION = 8;
static constexpr size_t TASK_TIMEOUT = 44;
static constexpr int TASKS_MAX = 512;
static constexpr int32_t NO_TIMEOUT = -1;
static constexpr int8_t NO_PERCENT = -1;
static constexpr uint64_t SEND_EVERY_US = 1000ull * 1000;
static constexpr uint64_t STALE_US = 12ull * 1000 * 1000;
static constexpr uint64_t GRACE_US = 90ull * 1000 * 1000;
static constexpr uint64_t WRAP_EVERY_US = 1000ull * 1000;
static constexpr char MAP_DVAR[] = "ui_mapname";
static constexpr char FRONTEND_MAP[] = "core_frontend";
static constexpr float QUERY_NONE = -1.0f;
static constexpr float QUERY_STOCK = -2.0f;
static constexpr float QUERY_LOADING = 100.0f;

struct __attribute__((packed)) guest_report_t
{
    uint8_t  kind;
    uint8_t  version;
    uint8_t  stage;
    int8_t   percent;
    uint32_t map;
    uint16_t total;
    uint16_t from;
    uint16_t count;
    char     name[32];
    char     item[48];
};

struct __attribute__((packed)) host_report_t
{
    uint8_t  kind;
    uint8_t  version;
    uint8_t  count;
    uint32_t map;
    char     mods[T7_MODS_WIRE];
};

struct __attribute__((packed)) lacking_t
{
    uint64_t key;
    int8_t   percent;
};

struct member_t
{
    uint8_t  ip[4];
    uint64_t seen;
    uint64_t key;
    uint32_t map;
    int8_t   percent;
    uint8_t  stage;
    uint8_t  told;
    uint8_t  parts;
    int      total;
    char     name[32];
    char     item[48];
    uint32_t hashes[HASHES_MAX];
};

static member_t* g_members = nullptr;
static lacking_t g_lacking[MEMBERS_MAX] = {};
static int g_lacking_count = 0;
static uint32_t g_host_map = 0;
static char g_host_mods[T7_MODS_WIRE] = "";
static uint64_t g_host_seen = 0;
static uint8_t g_host_ip[4] = {};
static uint64_t g_bans[BANS_MAX] = {};
static int g_ban_count = 0;
static char g_my_name[32] = "";
static uint64_t g_sent_at = 0;
static uint64_t g_kept_at = 0;
static uint64_t g_held_at = 0;
static uint64_t g_wrapped_at = 0;
static volatile bool g_wrapped = false;
static volatile int g_lock = 0;

static uint64_t name_key(const char* name)
{
    uint64_t key = 14695981039346656037ull;

    while (*name == ' ')
        ++name;

    if (!*name)
        return 0;

    for (; *name; ++name)
        key = (key ^ (uint8_t)(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name)) * 1099511628211ull;

    return key;
}

static uint32_t map_hash(const char* name)
{
    uint32_t hash = 5381;

    for (; *name; ++name)
        hash = hash * 33 + (uint8_t)(*name >= 'A' && *name <= 'Z' ? *name + 32 : *name);

    return hash;
}

static bool lan_ip(const uint8_t ip[4])
{
    return ip[0] == 10 || (ip[0] == 172 && ip[1] >= 16 && ip[1] < 32) || (ip[0] == 192 && ip[1] == 168) || (ip[0] == 169 && ip[1] == 254);
}

uintptr_t t7_lobby::client_session(size_t lobby)
{
    return game_offset(t7_addr::lobby::clientSessions) + CLIENT_SESSION_SIZE * lobby;
}

role_t t7_lobby::role_now()
{
    role_t role = {};
    const uintptr_t session = client_session(GAME_LOBBY);

    if (*(const int32_t*)(session + SESSION_ACTIVE) <= 0)
        return role;

    const int32_t type = *(const int32_t*)(session + SESSION_HOST_TYPE);
    const uint8_t* const blob = (const uint8_t*)(session + SESSION_HOST_BLOB);

    role.host = type == ADDRESS_LOOPBACK;

    for (size_t at = 0; type == ADDRESS_IP && !role.guest && at + sizeof(role.ip) <= HOST_BLOB_SIZE; at += HOST_SLOT_SIZE)
    {
        if (!lan_ip(blob + at))
            continue;

        memcpy(role.ip, blob + at, sizeof(role.ip));
        role.guest = true;
    }

    return role;
}

bool t7_lobby_in_level()
{
    const char* const map = (const char*)game_offset(t7_addr::client::currentMap);

    return map[0] && strcmp(map, FRONTEND_MAP);
}

static bool lobby_map(char* out, size_t size)
{
    out[0] = 0;

    if (!t7_dvar_read(MAP_DVAR, out, size))
        return false;

    for (char* c = out; *c; ++c)
        *c = *c >= 'A' && *c <= 'Z' ? (char)(*c + 32) : *c;

    if (download_safe_name(out) && !strchr(out, '/'))
        return true;

    out[0] = 0;

    return false;
}

static bool custom_map(const char* map)
{
    return map[0] && !t7_join_map_listed(map) && !standard_map(map);
}

static bool fresh(const member_t& member, uint64_t now)
{
    return member.key && time_since(now, member.seen) < STALE_US;
}

static bool list_known(const member_t& member)
{
    const int parts = (member.total + HASHES_EACH - 1) / HASHES_EACH;

    return member.parts == (1u << (parts ? parts : 1)) - 1;
}

static bool has_map(const member_t& member, uint32_t map)
{
    for (int i = 0; i < member.total; ++i)
        if (member.hashes[i] == map)
            return true;

    return false;
}

static void take_guest(const uint8_t ip[4], const uint8_t* data, size_t size)
{
    guest_report_t report;

    if (size < sizeof(report) || !g_members)
        return;

    memcpy(&report, data, sizeof(report));
    report.name[sizeof(report.name) - 1] = 0;
    report.item[sizeof(report.item) - 1] = 0;

    if (report.version != VERSION || report.total > HASHES_MAX || report.from % HASHES_EACH || report.from + report.count > report.total || size < sizeof(report) + report.count * sizeof(uint32_t))
        return;

    for (char* const text : { report.name, report.item })
        for (char* c = text; *c; ++c)
            *c = (uint8_t)*c < ' ' || *c == '%' ? ' ' : *c;

    const uint64_t key = name_key(report.name);
    const uint64_t now = sceKernelGetProcessTime();
    member_t* slot = nullptr;

    if (!key)
        return;

    spin_lock(&g_lock);

    for (int i = 0; i < MEMBERS_MAX && !slot; ++i)
        if (g_members[i].key && !memcmp(g_members[i].ip, ip, sizeof(g_members[i].ip)))
            slot = &g_members[i];

    for (int i = 0; i < MEMBERS_MAX && !slot; ++i)
        if (!fresh(g_members[i], now))
            slot = &g_members[i];

    if (slot)
    {
        if (slot->key != key || memcmp(slot->ip, ip, sizeof(slot->ip)))
            memset(slot, 0, sizeof(*slot));

        if (slot->total != report.total)
            slot->parts = 0;

        memcpy(slot->ip, ip, sizeof(slot->ip));
        memcpy(slot->hashes + report.from, data + sizeof(report), report.count * sizeof(uint32_t));
        slot->key = key;
        slot->seen = now;
        slot->map = report.map;
        slot->percent = report.percent;
        slot->stage = report.stage;
        slot->total = report.total;
        slot->parts |= (uint8_t)(1u << (report.from / HASHES_EACH));
        str_copy(slot->name, sizeof(slot->name), report.name);
        str_copy(slot->item, sizeof(slot->item), report.item);
    }

    spin_unlock(&g_lock);
}

static void take_host(const uint8_t ip[4], const uint8_t* data, size_t size)
{
    host_report_t report;

    if (size < sizeof(report))
        return;

    memcpy(&report, data, sizeof(report));
    report.mods[sizeof(report.mods) - 1] = 0;

    if (report.version != VERSION || report.count > MEMBERS_MAX || size < sizeof(report) + report.count * sizeof(lacking_t))
        return;

    t7_mods_clean(report.mods, sizeof(report.mods));

    spin_lock(&g_lock);
    memcpy(g_host_ip, ip, sizeof(g_host_ip));
    memcpy(g_lacking, data + sizeof(report), report.count * sizeof(lacking_t));
    g_lacking_count = report.count;
    g_host_map = report.map;
    g_host_seen = sceKernelGetProcessTime();
    str_copy(g_host_mods, sizeof(g_host_mods), report.mods);
    spin_unlock(&g_lock);
}

void t7_lobby_packet(const uint8_t ip[4], const uint8_t* data, size_t size)
{
    if (!size)
        return;

    if (data[0] == KIND_GUEST)
        take_guest(ip, data, size);
    else if (data[0] == KIND_HOST)
        take_host(ip, data, size);
}

bool t7_lobby_guest(t7_lobby_host_t* host)
{
    const role_t role = role_now();

    if (!role.guest || !t7_lan_known(role.ip))
        return false;

    memset(host, 0, sizeof(*host));
    memcpy(host->ip, role.ip, sizeof(host->ip));
    lobby_map(host->map, sizeof(host->map));

    spin_lock(&g_lock);
    host->known = g_host_seen && !memcmp(g_host_ip, role.ip, sizeof(g_host_ip)) && time_since(sceKernelGetProcessTime(), g_host_seen) < STALE_US;

    if (host->known)
        str_copy(host->mods, sizeof(host->mods), g_host_mods);

    spin_unlock(&g_lock);

    return true;
}

static void send_reports(const uint8_t ip[4], const t7_download_progress_t& progress)
{
    static uint32_t hashes[HASHES_MAX];
    uint8_t packet[PACKET_MAX];
    guest_report_t report = {};
    int total = 0;

    for (int i = 0; i < g_map_count && total < HASHES_MAX; ++i)
        if (!g_maps[i].mod && !g_maps[i].deleted)
            hashes[total++] = map_hash(g_maps[i].name);

    report.kind = KIND_GUEST;
    report.version = VERSION;
    report.stage = (uint8_t)progress.stage;
    report.percent = (int8_t)progress.percent;
    report.map = progress.map[0] ? map_hash(progress.map) : 0;
    report.total = (uint16_t)total;
    str_copy(report.name, sizeof(report.name), g_my_name);
    str_copy(report.item, sizeof(report.item), progress.title);

    for (int from = 0; !from || from < total; from += HASHES_EACH)
    {
        const int count = total - from < HASHES_EACH ? total - from : HASHES_EACH;

        report.from = (uint16_t)from;
        report.count = (uint16_t)count;
        memcpy(packet, &report, sizeof(report));
        memcpy(packet + sizeof(report), hashes + from, sizeof(uint32_t) * (size_t)count);
        t7_lan_send(ip, packet, sizeof(report) + sizeof(uint32_t) * (size_t)count);
    }
}

static void send_host_state(const char* map)
{
    uint8_t packet[sizeof(host_report_t) + sizeof(lacking_t) * MEMBERS_MAX];
    uint8_t targets[MEMBERS_MAX][4];
    host_report_t report = {};
    const uint64_t now = sceKernelGetProcessTime();
    const uint32_t hash = map_hash(map);
    const bool custom = custom_map(map);
    int target_count = 0;

    report.kind = KIND_HOST;
    report.version = VERSION;
    report.map = hash;

    t7_mods_share(report.mods, sizeof(report.mods));

    spin_lock(&g_lock);

    for (int i = 0; i < MEMBERS_MAX; ++i)
    {
        const member_t& member = g_members[i];

        if (!fresh(member, now))
            continue;

        memcpy(targets[target_count++], member.ip, sizeof(member.ip));

        if (!custom || !list_known(member) || has_map(member, hash))
            continue;

        const lacking_t row = { member.key, member.map == hash ? member.percent : NO_PERCENT };

        memcpy(packet + sizeof(report) + sizeof(row) * report.count++, &row, sizeof(row));
    }

    spin_unlock(&g_lock);

    memcpy(packet, &report, sizeof(report));

    for (int i = 0; i < target_count; ++i)
        t7_lan_send(targets[i], packet, sizeof(report) + sizeof(lacking_t) * report.count);
}

static void tell_host()
{
    for (int i = 0; i < MEMBERS_MAX; ++i)
    {
        member_t& member = g_members[i];
        char name[sizeof(member.name)] = "";
        char item[sizeof(member.item)] = "";
        uint8_t stage = 0;

        spin_lock(&g_lock);

        if (member.key && member.told != member.stage)
        {
            stage = member.stage;
            member.told = stage;
            str_copy(name, sizeof(name), member.name);
            str_copy(item, sizeof(item), member.item);
        }

        spin_unlock(&g_lock);

        if (stage == (uint8_t)t7_download_stage_t::Loading)
            notify("CoD-x: %s is downloading %s from you", name, item);
        else if (stage == (uint8_t)t7_download_stage_t::Done)
            notify("CoD-x: %s finished downloading %s", name, item);
    }
}

static bool holding()
{
    t7_lobby_host_t host;

    return t7_lobby_guest(&host) && t7_download_lobby_waits(host);
}

static void keep_join_alive(uint64_t now)
{
    const uint64_t passed = g_kept_at ? time_since(now, g_kept_at) : 0;

    g_kept_at = now - passed % 1000;

    for (size_t lobby = 0; passed >= 1000 && lobby <= GAME_LOBBY; ++lobby)
    {
        const uintptr_t session = client_session(lobby);

        if (*(const int32_t*)(session + SESSION_ACTIVE) > 0 && *(const int32_t*)(session + SESSION_HOST_TYPE) == ADDRESS_IP)
            *(int32_t*)(session + SESSION_HOST_HEARD) += (int32_t)(passed / 1000);
    }

    uintptr_t task = *(const uintptr_t*)game_offset(t7_addr::lobby::taskList);

    for (int i = 0; task && i < TASKS_MAX; ++i)
    {
        if (*(const uintptr_t*)(task + TASK_DEFINITION) == game_offset(t7_addr::lobby::launchTaskDefinition))
            *(int32_t*)(task + TASK_TIMEOUT) = NO_TIMEOUT;

        task = *(const uintptr_t*)task;
    }
}

void t7_lobby_frame()
{
    const uint64_t now = sceKernelGetProcessTime();
    const role_t role = role_now();

    handover_frame();

    if (role.guest && holding())
        g_held_at = now;

    if (role.guest && g_held_at && time_since(now, g_held_at) < GRACE_US && !t7_lobby_in_level())
        keep_join_alive(now);
    else
        g_kept_at = 0;

    if (!role.guest)
        g_held_at = 0;

    if (!g_members || time_since(now, g_sent_at) < SEND_EVERY_US)
        return;

    g_sent_at = now;
    tell_host();

    if (!role.host && !role.guest)
        g_ban_count = 0;

    char map[64];

    if (role.host && lobby_map(map, sizeof(map)))
        send_host_state(map);

    t7_download_progress_t progress;

    t7_download_progress(&progress);

    const bool from_other = progress.stage != t7_download_stage_t::None && progress.from[0] && (!role.guest || memcmp(progress.from, role.ip, sizeof(role.ip)));

    if (!g_my_name[0])
        t7_dvar_read("name", g_my_name, sizeof(g_my_name));

    if (!g_my_name[0])
        return;

    if (from_other)
        send_reports(progress.from, progress);

    if (role.guest)
    {
        if (from_other || !progress.from[0])
            progress.stage = t7_download_stage_t::None;

        send_reports(role.ip, progress);
    }
}

static int lacking_count(const char* map)
{
    const uint64_t now = sceKernelGetProcessTime();
    const uint32_t hash = map_hash(map);
    int count = 0;

    spin_lock(&g_lock);

    for (int i = 0; g_members && i < MEMBERS_MAX; ++i)
        if (fresh(g_members[i], now) && list_known(g_members[i]) && !has_map(g_members[i], hash))
            ++count;

    spin_unlock(&g_lock);

    return count;
}

static float card(const char* map, uint64_t key)
{
    const role_t role = role_now();
    const uint64_t now = sceKernelGetProcessTime();
    const uint32_t hash = map_hash(map);
    float answer = 0.0f;
    bool listed = false;

    if (!key || !map[0] || (!role.host && !role.guest))
        return QUERY_NONE;

    spin_lock(&g_lock);

    for (int i = 0; role.host && g_members && i < MEMBERS_MAX; ++i)
    {
        const member_t& member = g_members[i];

        if (!fresh(member, now) || member.key != key || !list_known(member))
            continue;

        listed = has_map(member, hash);

        if (!listed)
            answer = member.map == hash && member.percent >= 0 ? QUERY_LOADING + (float)member.percent : 1.0f;
    }

    if (role.guest && g_host_map == hash && time_since(now, g_host_seen) < STALE_US)
    {
        for (int i = 0; i < g_lacking_count; ++i)
            if (g_lacking[i].key == key)
                answer = g_lacking[i].percent >= 0 ? QUERY_LOADING + (float)g_lacking[i].percent : 1.0f;
    }

    spin_unlock(&g_lock);

    if (custom_map(map))
        return answer;

    return listed ? 0.0f : QUERY_STOCK;
}

static bool banned(const char* text, bool add)
{
    const char* const bar = strchr(text, '|');
    char id[64];

    if (!bar || (size_t)(bar - text) >= sizeof(id))
        return false;

    snprintf(id, sizeof(id), "%.*s", (int)(bar - text), text);

    const uint64_t keys[] = { name_key(id), name_key(bar + 1) };

    for (int i = 0; i < g_ban_count; ++i)
        for (const uint64_t key : keys)
            if (key && g_bans[i] == key)
                return true;

    if (!add || g_ban_count + 2 > BANS_MAX)
        return false;

    for (const uint64_t key : keys)
        g_bans[g_ban_count++] = key;

    return true;
}

bool t7_lobby_wants(const char* map)
{
    t7_lobby_host_t host;

    return g_wrapped && map && t7_lobby_guest(&host) && !strcasecmp(host.map, map) && t7_download_lobby_waits(host);
}

bool t7_lobby_query(const char* text, float* answer)
{
    static constexpr char MARK[] = "codx:";

    if (strncmp(text, MARK, sizeof(MARK) - 1))
        return false;

    const char* const what = text + sizeof(MARK) - 1;
    const char* const colon = strchr(what, ':');
    const char* const value = colon ? colon + 1 : "";
    const size_t length = colon ? (size_t)(colon - what) : strlen(what);
    const auto is = [what, length](const char* name) { return strlen(name) == length && !strncmp(what, name, length); };

    *answer = 0.0f;

    if (is("hold"))
    {
        *answer = g_wrapped && holding() ? 1.0f : 0.0f;
    }
    else if (is("wrapped") || is("plain"))
    {
        g_wrapped = is("wrapped");
    }
    else if (is("me"))
    {
        str_copy(g_my_name, sizeof(g_my_name), value);
        *answer = value[0] ? 1.0f : 0.0f;
    }
    else if (is("lan"))
    {
        const role_t role = role_now();

        *answer = role.host || role.guest ? 1.0f : 0.0f;
    }
    else if (is("lanhost"))
    {
        *answer = role_now().host ? 1.0f : 0.0f;
    }
    else if (is("stock"))
    {
        *answer = custom_map(value) ? 0.0f : 1.0f;
    }
    else if (is("lacking"))
    {
        *answer = (float)lacking_count(value);
    }
    else if (is("mapsversion"))
    {
        *answer = (float)(g_generation % 1000000);
    }
    else if (is("card"))
    {
        const char* const bar = strchr(value, '|');
        char map[64];

        *answer = QUERY_NONE;

        if (bar && (size_t)(bar - value) < sizeof(map))
        {
            snprintf(map, sizeof(map), "%.*s", (int)(bar - value), value);
            *answer = card(map, name_key(bar + 1));
        }
    }
    else if (is("promote"))
    {
        *answer = promote(value) ? 1.0f : 0.0f;
    }
    else if (is("canhost"))
    {
        const uint64_t xuid = strtoull(value, nullptr, 16);

        *answer = xuid && can_host(xuid) ? 1.0f : 0.0f;
    }
    else if (is("ban") || is("banned"))
    {
        *answer = banned(value, is("ban")) ? 1.0f : 0.0f;
    }

    return true;
}

void t7_lobby_lua_state(uintptr_t state)
{
    const uint64_t now = sceKernelGetProcessTime();

    if (!state || state == t7_lua_state() || (g_wrapped_at && time_since(now, g_wrapped_at) < WRAP_EVERY_US) || !role_now().guest)
        return;

    g_wrapped_at = now;
    t7_lua_exec_on(state, t7_lobby_vm_lua, "@codx/launch_wait.lua");
}

bool t7_lobby_install()
{
    g_members = (member_t*)codx_calloc(MEMBERS_MAX, sizeof(member_t));

    if (!handover_install())
        log_warning("lobby", "Promote to Host is off, a hook failed.");

    return g_members != nullptr;
}
