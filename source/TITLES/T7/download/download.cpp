#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include "TITLES/T7/workshop/settings.hpp"
#include <system_service.h>

using namespace t7_usermap;

static constexpr char SHOW_DVAR[] = "codx_download_show";
static constexpr char ANSWER_DVAR[] = "codx_download_answer";
static constexpr char STATUS_DVAR[] = "codx_download_status";
static constexpr char PATH_COMMAND[] = "download_path";
static constexpr char MAPS_LEAF[] = "usermaps";
static constexpr char MODS_LEAF[] = "mods";
static constexpr char NO_MOD[] = "usermaps";
static constexpr char TITLE_FOLDER[] = "CoD-x/T7";
static constexpr char WORKSHOP_FILE[] = "workshop.json";
static constexpr char TICK[] = "local d = rawget(_G, \"CoDxDownload\") if d ~= nil then d.Tick() end";
static constexpr size_t INFO_SIZE = 1400;
static constexpr size_t WORKSHOP_MAX = 256 * 1024;
static constexpr unsigned QUERY_TIMEOUT_MS = 2500;
static constexpr int QUERY_TRIES = 2;
static constexpr int FRAMES_BETWEEN = 15;
static constexpr int PEERS_MAX = 16;
static constexpr int STATUS_OK = 200;
static constexpr uint64_t SPEED_EVERY_US = 1000 * 1000;
static constexpr uint64_t SPEED_KEPT = 2;
static constexpr uint64_t REMAINING_KEPT = 6;
static constexpr uint64_t CHECK_LIMIT_US = 180ull * 1000 * 1000;
static constexpr uint64_t BORROW_LIMIT_US = 300ull * 1000 * 1000;
static constexpr uint64_t LOBBY_EVERY_US = 10ull * 1000 * 1000;
static constexpr uint64_t LOBBY_LEFT_US = 10ull * 1000 * 1000;
static constexpr uint64_t DONE_SHOWN_US = 15ull * 1000 * 1000;
static constexpr int LOBBY_TRIES = 3;
static constexpr uint64_t AWAKE_EVERY_US = 60ull * 1000 * 1000;
static constexpr uint64_t MENU_SETTLE_US = 3ull * 1000 * 1000;
static constexpr uint64_t MB = 1024 * 1024;
static constexpr download_kind_t WORKSHOP_KINDS[] = { { "map", MAPS_LEAF }, { "mod", MODS_LEAF } };

struct join_t
{
    bool    on;
    bool    lobby;
    bool    map_missing;
    char    address[64];
    int32_t session_mode;
    char    map[64];
    char    game_type[32];
    char    host[128];
    char    password[64];
    char    mods[T7_MODS_WIRE];
    uint8_t from[4];

    t7_workshop_job_t workshop;
};

enum class stage_t : uint8_t
{
    Idle,
    Looking,
    Asking,
    Running,
    Checking,
    Ready
};

struct borrowed_mod_t
{
    bool     on;
    bool     played;
    bool     lobby;
    uint64_t since;
    char     before[T7_MODS_TEXT];
};

struct rate_t
{
    uint64_t from;
    uint64_t speed;
};

static stage_t g_stage = stage_t::Idle;
static join_t g_wanted = {};
static join_t g_next = {};
static join_t g_joined = {};
static char g_changed_map[64] = "";
static volatile bool g_changed = false;
static uint64_t g_menu_since = 0;
static bool g_passing = false;
static bool g_paused = false;
static uint64_t g_awake_at = 0;
static int g_frames = 0;
static char g_path[SANDBOX_PATH_SIZE] = "/data";
static char g_skipped[64] = "";
static char g_declined[80 + T7_MODS_WIRE] = "";
static char g_missed[80 + T7_MODS_WIRE] = "";
static int g_misses = 0;
static char g_mods_looked[T7_MODS_WIRE] = "";
static char g_mods_here[T7_MODS_TEXT] = "";
static char g_mods_missing[T7_MODS_WIRE] = "";
static uint8_t g_from[4] = {};
static uint64_t g_done_at = 0;
static char g_host_mods[T7_MODS_TEXT] = "";
static char g_got[DOWNLOAD_NAME_SIZE] = "";
static char g_got_title[128] = "";
static uint64_t g_speed_at = 0;
static rate_t g_done_rate = {};
static rate_t g_download_rate = {};
static rate_t g_write_rate = {};
static uint64_t g_check_since = 0;
static uint64_t g_lobby_at = 0;
static borrowed_mod_t g_borrowed = {};
static char g_listed[T7_WORKSHOP_ID] = "";

static void say(const char* format, ...) __attribute__((format(printf, 1, 2)));

static void say(const char* format, ...)
{
    char text[400];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    const console_reply_t reply;

    log_info("download", "%s", text);
}

static net_text_t size_text(uint64_t size)
{
    net_text_t out;
    const uint64_t mb = (size + MB - 1) / MB;

    if (mb >= 1024)
        snprintf(out.text, sizeof(out.text), "%llu.%llu GB", (unsigned long long)(mb / 1024), (unsigned long long)(mb % 1024 * 10 / 1024));
    else
        snprintf(out.text, sizeof(out.text), "%llu MB", (unsigned long long)mb);

    return out;
}

static net_text_t speed_text(uint64_t bytes)
{
    struct unit_t
    {
        const char* name;
        double      size;
        double      bits;
        int         decimals;
    };

    static constexpr unit_t UNITS[] = {
        { "MB/s", 1e6, 1.0, 1 },
        { "GB/s", 1e9, 1.0, 3 },
        { "Mb/s", 1e6, 8.0, 0 },
        { "Gb/s", 1e9, 8.0, 2 },
    };

    net_text_t out;
    const unit_t& unit = UNITS[t7_workshop_setting(t7_workshop_setting_t::SpeedUnit)];

    snprintf(out.text, sizeof(out.text), "%.*f %s", unit.decimals, (double)bytes * unit.bits / unit.size, unit.name);

    return out;
}

static void start_rates()
{
    g_speed_at = sceKernelGetProcessTime();
    g_done_rate = {};
    g_download_rate = {};
    g_write_rate = {};
}

static void follow(rate_t* rate, uint64_t now, uint64_t passed, uint64_t kept)
{
    const uint64_t speed = (now - rate->from) * 1000 * 1000 / passed;

    rate->speed = rate->speed ? (rate->speed * (kept - 1) + speed) / kept : speed;
    rate->from = now;
}

static net_text_t time_text(uint64_t seconds)
{
    net_text_t out;

    if (seconds >= 3600)
        snprintf(out.text, sizeof(out.text), "%llu:%02llu:%02llu", (unsigned long long)(seconds / 3600), (unsigned long long)(seconds / 60 % 60), (unsigned long long)(seconds % 60));
    else
        snprintf(out.text, sizeof(out.text), "%llu:%02llu", (unsigned long long)(seconds / 60), (unsigned long long)(seconds % 60));

    return out;
}

static void show(const char* format, ...) __attribute__((format(printf, 1, 2)));

static void show(const char* format, ...)
{
    char text[512];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format, args);
    va_end(args);

    t7_dvar_set(SHOW_DVAR, text);
}

static bool map_missing(const char* map)
{
    return map && map[0] && download_safe_name(map) && !strchr(map, '/') && !t7_join_map_listed(map) && !t7_usermaps_known(map) && !standard_map(map);
}

static bool workshop_is(const char* dir, const char* id)
{
    char path[SANDBOX_PATH_SIZE + 128];
    char key[64];
    char value[64] = "";
    size_t size = 0;

    snprintf(path, sizeof(path), "%s/%s", dir, WORKSHOP_FILE);

    uint8_t* const text = file_read_all(path, WORKSHOP_MAX, &size);

    if (!text)
        return false;

    json_t json;
    bool matches = false;

    json_init(&json, (const char*)text, size);

    if (json_object(&json))
    {
        while (!matches && json_member(&json, key, sizeof(key)))
        {
            if (!strcmp(key, "PublisherID") && json_string(&json, value, sizeof(value)))
                matches = !strcmp(value, id);
            else if (!json_skip(&json))
                break;
        }
    }

    codx_free(text);

    return matches;
}

struct mod_search_t
{
    const char* root;
    const char* id;
    bool        found;
    char        folder[DOWNLOAD_NAME_SIZE];
};

static bool each_mod(const char* name, bool is_dir, void* user)
{
    mod_search_t* const search = (mod_search_t*)user;
    char dir[SANDBOX_PATH_SIZE + 64];

    if (!is_dir || snprintf(dir, sizeof(dir), "%s/%s", search->root, name) >= (int)sizeof(dir))
        return true;

    search->found = !strcasecmp(name, search->id) || (numbers_only(search->id) && workshop_is(dir, search->id));

    if (search->found)
        str_copy(search->folder, sizeof(search->folder), name);

    return !search->found;
}

static bool mod_installed(const char* id, char* folder, size_t size)
{
    sandbox_path_t roots[MAP_ROOTS_MAX];
    const int count = mod_roots(roots, MAP_ROOTS_MAX);

    for (int i = 0; i < count; ++i)
    {
        mod_search_t search = { roots[i].path, id, false, "" };

        dir_each(roots[i].path, each_mod, &search);

        if (search.found)
        {
            str_copy(folder, size, search.folder);
            return true;
        }
    }

    return false;
}

static bool usable_name(const char* name)
{
    return download_safe_name(name) && !strchr(name, '/') && strlen(name) < DOWNLOAD_NAME_SIZE - 8;
}

static void sort_mods(const char* text, t7_mod_list_t* here, t7_mod_list_t* missing)
{
    t7_mod_list_t wanted;

    here->count = 0;
    missing->count = 0;
    t7_mods_parse(text, &wanted);

    for (int i = 0; i < wanted.count; ++i)
    {
        char folder[DOWNLOAD_NAME_SIZE];

        if (!usable_name(wanted.names[i]))
            continue;

        if (mod_installed(wanted.names[i], folder, sizeof(folder)))
            t7_mods_add(here, folder);
        else
            t7_mods_add(missing, wanted.names[i]);
    }
}

static void name_mod(download_item_t* item, const char* mod)
{
    str_copy(item->leaf, sizeof(item->leaf), MODS_LEAF);
    str_copy(item->name, sizeof(item->name), mod);
    str_copy(item->title, sizeof(item->title), mod);
    str_copy(item->folder, sizeof(item->folder), mod);
}

static void web_address(const char* info, size_t size, const char* leaf, const char* name, char* out, size_t out_size)
{
    char base[DOWNLOAD_ADDRESS_SIZE - 128] = "";

    if ((!info_get(info, size, "sv_wwwBaseURL", base, sizeof(base)) || !base[0]) && (!info_get(info, size, "sv_wwwBaseUrl", base, sizeof(base)) || !base[0]))
        return;

    for (size_t end = strlen(base); end && base[end - 1] == '/'; --end)
        base[end - 1] = 0;

    const bool full = str_starts_with_nocase(base, "http://") || str_starts_with_nocase(base, "https://");

    if (base[0] && snprintf(out, out_size, "%s%s/%s/%s", full ? "" : "http://", base, leaf, name) >= (int)out_size)
        out[0] = 0;
}

static bool workshop_number(const char* info, size_t size, const char* key, char* out, size_t out_size)
{
    if (info_get(info, size, key, out, out_size) && out[0] && strcmp(out, "0") && numbers_only(out))
        return true;

    out[0] = 0;

    return false;
}

static void name_map(download_item_t* item, const char* map)
{
    str_copy(item->name, sizeof(item->name), map);
    str_copy(item->title, sizeof(item->title), map);
    str_copy(item->folder, sizeof(item->folder), map);
    str_copy(item->leaf, sizeof(item->leaf), MAPS_LEAF);
    snprintf(item->needs, sizeof(item->needs), "%s%s", map, FASTFILE_EXT);
}

static bool shared_at(http_t* http, const uint8_t ip[4], const char* leaf, const char* name, char* out, size_t size)
{
    char base[DOWNLOAD_ADDRESS_SIZE];
    char url[DOWNLOAD_ADDRESS_SIZE + 32];

    snprintf(base, sizeof(base), "http://%u.%u.%u.%u:%u/%s/%s", ip[0], ip[1], ip[2], ip[3], T7_SHARE_PORT, leaf, name);
    snprintf(url, sizeof(url), "%s/%s", base, DOWNLOAD_LIST_FILE);

    return http_get(http, url) == STATUS_OK && str_copy(out, size, base);
}

static download_error look_on_lan(download_item_t* items, int* count, net_stop_t stopped)
{
    uint8_t peers[PEERS_MAX][4];
    const int peer_count = t7_lan_peers(peers, PEERS_MAX);
    http_t* const http = http_create(stopped);
    int used = 0;

    if (!http)
        return download_error::Memory;

    if (g_wanted.map_missing)
    {
        bool found = shared_at(http, g_wanted.from, MAPS_LEAF, g_wanted.map, items[0].share, sizeof(items[0].share));

        for (int i = 0; i < peer_count && !found && !stopped(); ++i)
            found = shared_at(http, peers[i], MAPS_LEAF, g_wanted.map, items[0].share, sizeof(items[0].share));

        if (!found)
        {
            http_free(http);
            return download_error::Nothing;
        }

        name_map(&items[0], g_wanted.map);
        used = 1;
    }

    t7_mod_list_t mods;

    t7_mods_parse(g_wanted.mods, &mods);

    for (int i = 0; i < mods.count && used < DOWNLOAD_ITEMS_MAX && !stopped(); ++i)
        if (shared_at(http, g_wanted.from, MODS_LEAF, mods.names[i], items[used].share, sizeof(items[used].share)))
            name_mod(&items[used++], mods.names[i]);

    http_free(http);
    *count = used;

    return used ? download_error::None : download_error::Nothing;
}

static download_error look_at_workshop(download_item_t* item, int* count)
{
    const t7_workshop_job_t& job = g_wanted.workshop;

    str_copy(item->name, sizeof(item->name), job.id);
    str_copy(item->title, sizeof(item->title), job.title);
    str_copy(item->folder, sizeof(item->folder), job.id);
    str_copy(item->workshop, sizeof(item->workshop), job.id);
    str_copy(item->leaf, sizeof(item->leaf), job.mod ? MODS_LEAF : MAPS_LEAF);
    item->named_inside = true;
    item->kinds = WORKSHOP_KINDS;
    item->kind_count = sizeof(WORKSHOP_KINDS) / sizeof(WORKSHOP_KINDS[0]);
    *count = 1;

    return download_error::None;
}

static bool workshop_job()
{
    return g_wanted.workshop.id[0] != 0;
}

static download_error look_up(download_item_t* items, int* count, net_stop_t stopped)
{
    if (workshop_job())
        return look_at_workshop(items, count);

    if (g_wanted.lobby)
        return look_on_lan(items, count, stopped);

    server_list_t* const list = serverlist_find(server_profile(game::T7));
    static server_entry_t server;
    static char info[INFO_SIZE];
    bool answered = false;

    name_map(&items[0], g_wanted.map);

    for (int i = 0; list && i < QUERY_TRIES && !answered && !stopped(); ++i)
        answered = serverlist_query(list, g_wanted.address, &server, QUERY_TIMEOUT_MS);

    const size_t size = answered ? serverlist_query_info(list, info, sizeof(info)) : 0;

    if (!size)
        return g_wanted.map_missing ? download_error::NoAnswer : download_error::Nothing;

    if (server.map_name[0] && strcasecmp(server.map_name, g_wanted.map))
    {
        str_copy(g_wanted.map, sizeof(g_wanted.map), server.map_name);
        g_wanted.map_missing = map_missing(g_wanted.map);
        name_map(&items[0], g_wanted.map);
    }

    if (server.game_type[0])
        str_copy(g_wanted.game_type, sizeof(g_wanted.game_type), server.game_type);

    char share[96] = "";
    char mods[T7_MODS_WIRE] = "";
    char mod_id[DOWNLOAD_NAME_SIZE] = "";
    const int port = info_int(info, size, T7_SHARE_KEY, 0);

    if (port > 0 && port <= UINT16_MAX && net_adr_is_lan(server.address))
        snprintf(share, sizeof(share), "http://%u.%u.%u.%u:%d", server.address.ip[0], server.address.ip[1], server.address.ip[2], server.address.ip[3], port);

    if (!share[0] || !info_get(info, size, T7_SHARE_MOD_KEY, mods, sizeof(mods)))
        mods[0] = 0;

    if (!info_get(info, size, "modId", mod_id, sizeof(mod_id)) || !strcmp(mod_id, "0") || !strcasecmp(mod_id, NO_MOD) || !usable_name(mod_id))
        mod_id[0] = 0;

    int used = 0;
    bool no_source = false;

    if (g_wanted.map_missing)
    {
        download_item_t& item = items[0];

        if (share[0])
            snprintf(item.share, sizeof(item.share), "%s/usermaps/%s", share, g_wanted.map);

        web_address(info, size, MAPS_LEAF, g_wanted.map, item.web, sizeof(item.web));

        if (!workshop_number(info, size, "workshop_id", item.workshop, sizeof(item.workshop)))
            workshop_number(info, size, "usermapId", item.workshop, sizeof(item.workshop));

        if (item.share[0] || item.web[0] || item.workshop[0])
            used = 1;
        else if (!mod_id[0])
            return download_error::NoSource;
    }

    t7_mod_list_t here;
    t7_mod_list_t missing;

    sort_mods(mods, &here, &missing);

    const bool listed = here.count || missing.count;

    for (int i = 0; i < missing.count && used < DOWNLOAD_ITEMS_MAX; ++i)
    {
        download_item_t& item = items[used++];

        memset(&item, 0, sizeof(item));
        name_mod(&item, missing.names[i]);
        snprintf(item.share, sizeof(item.share), "%s/mods/%s", share, missing.names[i]);
    }

    const bool numbered = numbers_only(mod_id);
    char folder[DOWNLOAD_NAME_SIZE] = "";
    const bool wanted = !listed && mod_id[0] && !(used && numbered && !strcmp(mod_id, items[0].workshop)) && !mod_installed(mod_id, folder, sizeof(folder));

    if (folder[0])
        t7_mods_add(&here, folder);

    t7_mods_write(here, g_host_mods, sizeof(g_host_mods));

    if (wanted)
    {
        download_item_t& item = items[used];
        const bool holds_map = g_wanted.map_missing && !used;

        memset(&item, 0, sizeof(item));
        name_mod(&item, mod_id);
        web_address(info, size, MODS_LEAF, mod_id, item.web, sizeof(item.web));

        if (server.mod_name[0] && strcasecmp(server.mod_name, NO_MOD))
            str_copy(item.title, sizeof(item.title), server.mod_name);

        if (numbered)
        {
            str_copy(item.workshop, sizeof(item.workshop), mod_id);
            item.named_inside = true;
        }

        if (holds_map)
            snprintf(item.needs, sizeof(item.needs), "%s%s", g_wanted.map, FASTFILE_EXT);

        no_source = !item.share[0] && !item.web[0] && !item.workshop[0];

        if (no_source)
            log_warning("download", "%s runs the mod %s, which is not on this console, and gives no download for it", g_wanted.address, item.title);

        if (!no_source || !used)
            ++used;
    }

    *count = used;

    if (no_source && used == 1 && !items[0].share[0] && !items[0].web[0] && !items[0].workshop[0])
        return download_error::NoSource;

    if (used)
        return download_error::None;

    return g_wanted.map_missing ? download_error::NoSource : download_error::Nothing;
}

static bool noted()
{
    return !workshop_job() || t7_workshop_setting(t7_workshop_setting_t::Notify);
}

static void begin(const join_t& join)
{
    char kept[SANDBOX_PATH_SIZE];

    g_wanted = join;
    g_host_mods[0] = 0;
    g_listed[0] = 0;
    start_rates();
    g_paused = false;
    g_stage = stage_t::Looking;

    const bool started = workshop_job() && (download_kept(TITLE_FOLDER, MAPS_LEAF, join.workshop.id, kept, sizeof(kept)) || download_kept(TITLE_FOLDER, MODS_LEAF, join.workshop.id, kept, sizeof(kept)));

    if (download_start(started ? kept : g_path, TITLE_FOLDER, look_up))
        return;

    g_stage = stage_t::Idle;
    say("The download could not start, there is not enough memory.");
}

static void give_back_mod()
{
    if (!g_borrowed.on)
        return;

    t7_dvar_set(T7_MODS_DVAR, g_borrowed.before);
    g_borrowed.on = false;
}

static void restore_mod()
{
    if (!g_borrowed.on)
        return;

    const uint64_t now = sceKernelGetProcessTime();

    if (g_borrowed.lobby)
    {
        t7_lobby_host_t host;

        if (t7_lobby_guest(&host) || t7_lobby_in_level())
            g_borrowed.since = now;
        else if (time_since(now, g_borrowed.since) > LOBBY_LEFT_US)
            give_back_mod();

        return;
    }

    const bool playing = t7_join_loading_map() || t7_join_in_match();

    if (playing)
        g_borrowed.played = true;

    if (playing || (!g_borrowed.played && time_since(now, g_borrowed.since) < BORROW_LIMIT_US))
        return;

    give_back_mod();
}

static void borrow(const char* mods, bool lobby)
{
    char current[T7_MODS_TEXT] = "";
    char shown[300];
    t7_mod_list_t chosen;

    t7_mods_chosen(&chosen);
    t7_mods_write(chosen, current, sizeof(current));

    if (!strcasecmp(current, mods))
        return;

    if (!g_borrowed.on)
        str_copy(g_borrowed.before, sizeof(g_borrowed.before), current);

    g_borrowed.on = true;
    g_borrowed.played = false;
    g_borrowed.lobby = lobby;
    g_borrowed.since = sceKernelGetProcessTime();
    t7_dvar_set(T7_MODS_DVAR, mods);
    t7_mods_shown(mods[0] ? mods : current, shown, sizeof(shown));

    if (mods[0])
        say("Using the host's mods for this game: %s", shown);
    else
        say("The host plays without mods, so these are off for this game: %s", shown);
}

static void borrow_mod()
{
    if (g_host_mods[0])
        borrow(g_host_mods, false);
}

bool t7_download_borrows_mods()
{
    return g_borrowed.on;
}

void t7_download_menus_load()
{
    if (!g_borrowed.lobby && g_borrowed.played)
        give_back_mod();
}

static bool lobby_mods_missing(const t7_lobby_host_t& host)
{
    if (!host.known || !host.mods[0])
        return false;

    if (strcasecmp(host.mods, g_mods_looked))
    {
        t7_mod_list_t here;
        t7_mod_list_t missing;

        str_copy(g_mods_looked, sizeof(g_mods_looked), host.mods);
        sort_mods(host.mods, &here, &missing);
        t7_mods_write(here, g_mods_here, sizeof(g_mods_here));
        t7_mods_write(missing, g_mods_missing, sizeof(g_mods_missing));
    }

    return g_mods_missing[0] != 0;
}

static void lobby_key(const t7_lobby_host_t& host, char* out, size_t size)
{
    snprintf(out, size, "%s|%s", map_missing(host.map) ? host.map : "", lobby_mods_missing(host) ? g_mods_missing : "");
}

static void join_now()
{
    const join_t join = g_wanted;

    g_stage = stage_t::Idle;

    if (join.lobby)
        return;

    g_joined = join;
    g_changed = false;
    borrow_mod();
    g_passing = true;
    t7_join_request(join.address, join.session_mode, join.map, join.game_type, join.host, join.password);
    g_passing = false;
}

static const char* first_title(const download_status_t& status)
{
    return status.items[0].title[0] ? status.items[0].title : g_wanted.map;
}

static void publish_workshop(const download_status_t& status, const char* left);

static const char* listed_id()
{
    return workshop_job() ? g_wanted.workshop.id : g_listed;
}

static void list_download(const download_status_t& status)
{
    g_listed[0] = 0;

    for (int i = 0; i < status.item_count && !g_listed[0]; ++i)
    {
        const download_item_t& item = status.items[i];
        t7_workshop_job_t job = {};

        str_copy(job.id, sizeof(job.id), item.workshop);
        str_copy(job.title, sizeof(job.title), item.title[0] ? item.title : g_wanted.map);
        job.mod = !strcmp(item.leaf, MODS_LEAF);

        if (t7_workshop_listed(job, status.size))
            str_copy(g_listed, sizeof(g_listed), job.id);
    }
}

static void publish(const download_status_t& status, const char* left)
{
    char text[320];
    const uint64_t percent = status.size ? status.done * 1000 / status.size : 1000;

    snprintf(text, sizeof(text), "%s\t%llu\t%s\t%s\t%s\t%s\t%s", first_title(status), (unsigned long long)(percent > 1000 ? 1000 : percent), size_text(status.done).text, size_text(status.size).text, speed_text(g_download_rate.speed).text, left, speed_text(g_write_rate.speed).text);
    t7_dvar_set(STATUS_DVAR, text);

    if (listed_id()[0])
        publish_workshop(status, left);
}

static void publish_workshop(const download_status_t& status, const char* left)
{
    char text[160];
    const uint64_t permille = status.size ? status.done * 1000 / status.size : 1000;

    snprintf(text, sizeof(text), "%s\t%s\t%s\t%s\t%s", size_text(status.done).text, size_text(status.size).text, speed_text(g_download_rate.speed).text, left, speed_text(g_write_rate.speed).text);
    t7_workshop_loading(listed_id(), permille > 1000 ? 1000 : (int)permille, text);
}

static void show_progress(const download_status_t& status)
{
    show("progress\t%s\t%s", first_title(status), status.drive);
}

static bool only_mod(const download_status_t& status)
{
    return !g_wanted.map_missing && status.item_count > 0;
}

static const char* titles_from(const download_status_t& status, int first)
{
    static char text[256];
    size_t used = 0;

    text[0] = 0;

    for (int i = first; i < status.item_count && used < sizeof(text); ++i)
        used += (size_t)snprintf(text + used, sizeof(text) - used, "%s%s", used ? ", " : "", status.items[i].title);

    return text;
}

static void ask(const download_status_t& status)
{
    const char* const title = only_mod(status) ? titles_from(status, 0) : first_title(status);
    const net_text_t size = size_text(status.size);

    g_stage = stage_t::Asking;
    memset(g_from, 0, sizeof(g_from));

    for (int i = 0; i < status.item_count && !g_from[0]; ++i)
    {
        static constexpr size_t HTTP = 7;
        const char* const address = status.items[i].share[0] ? status.items[i].share + HTTP : "";
        char host[32];
        net_adr_t from;

        snprintf(host, sizeof(host), "%.*s", (int)strcspn(address, "/"), address);

        if (host[0] && net_adr_parse(host, &from, T7_SHARE_PORT))
            memcpy(g_from, from.ip, sizeof(g_from));
    }

    if (g_wanted.lobby && only_mod(status))
        show("asklobbymod\t%s\t%s\t%s", title, size.text, status.drive);
    else if (only_mod(status))
        show("askmod\t%s\t%s\t%s", title, size.text, status.drive);
    else if (status.item_count > 1)
        show("askboth\t%s\t%s\t%s\t%s", title, size.text, status.drive, titles_from(status, 1));
    else
        show("ask\t%s\t%s\t%s", title, size.text, status.drive);

    say("This game needs \"%s\" (%s), which is not on this console. Type download to save it to %s, or download_cancel.", title, size.text, status.drive);
}

static void explain(const download_status_t& status)
{
    const char* const title = first_title(status);
    const net_text_t needed = size_text(status.needed);
    const net_text_t available = size_text(status.available);

    switch (status.error)
    {
    case download_error::NoSource:
        show("fail\tNO_SOURCE\t%s", title);
        say("This game needs \"%s\", which is not on this console, and its host gives no download for it.", title);
        break;

    case download_error::NoAnswer:
        show("fail\tNO_ANSWER\t%s", title);
        say("The download of \"%s\" stopped because nothing answered. Join again to carry on where it stopped.", title);
        break;

    case download_error::NoDrive:
        show("fail\tNO_DRIVE\t%s\t%s", title, status.drive);
        say("%s is not connected. Connect it, or pick another place with download_path.", status.drive);
        break;

    case download_error::NoSpace:
        show("fail\tNO_SPACE\t%s\t%s\t%s\t%s", title, status.drive, needed.text, available.text);
        say("Not enough free space on %s for \"%s\": %s needed, %s free. Free some space, or pick another place with download_path.", status.drive, title, needed.text, available.text);
        break;

    case download_error::Full:
        show("fail\tFULL\t%s\t%s", title, status.drive);
        say("%s is full. Free some space and join again to carry on where the download stopped.", status.drive);
        break;

    case download_error::BigFiles:
        show("fail\tBIG_FILES\t%s\t%s", title, status.drive);
        say("\"%s\" has files over 4 GB, which %s can't store because it is formatted as FAT32. Use exFAT, or pick another place with download_path.", title, status.drive);
        break;

    case download_error::Write:
        show("fail\tWRITE\t%s\t%s", title, status.drive);
        say("The files of \"%s\" could not be written to %s.", title, status.drive);
        break;

    case download_error::Damaged:
        show("fail\tDAMAGED\t%s", title);
        say("\"%s\" arrived damaged, so it was removed. Join again to retry.", title);
        break;

    case download_error::Memory:
        show("fail\tMEMORY\t%s", title);
        say("There is not enough memory to download \"%s\" right now.", title);
        break;

    default:
        show("fail\tNOT_THERE\t%s", title);
        say("\"%s\" is not where this game's host says it is.", title);
        break;
    }

    if (t7_join_in_match() || t7_host_active())
        notify("CoD-x: the download of %s failed", title);
}

static void list_failure(const char* id, const download_status_t& status)
{
    const net_text_t needed = size_text(status.needed);
    const net_text_t available = size_text(status.available);

    switch (status.error)
    {
    case download_error::Cancelled:
        t7_workshop_ended(id, "", "", "");
        break;

    case download_error::NoDrive:
        t7_workshop_ended(id, "CODX_WORKSHOP_NO_DRIVE", status.drive, "");
        break;

    case download_error::NoSpace:
        t7_workshop_ended(id, "CODX_WORKSHOP_NO_SPACE", needed.text, available.text);
        break;

    case download_error::Full:
        t7_workshop_ended(id, "CODX_WORKSHOP_FULL", status.drive, "");
        break;

    case download_error::BigFiles:
        t7_workshop_ended(id, "CODX_WORKSHOP_BIG_FILES", status.drive, "");
        break;

    case download_error::Write:
        t7_workshop_ended(id, "CODX_WORKSHOP_WRITE", status.drive, "");
        break;

    case download_error::Damaged:
        t7_workshop_ended(id, "CODX_WORKSHOP_DAMAGED", "", "");
        break;

    case download_error::Memory:
        t7_workshop_ended(id, "CODX_WORKSHOP_MEMORY", "", "");
        break;

    case download_error::NoAnswer:
        t7_workshop_ended(id, "CODX_WORKSHOP_NO_ANSWER", "", "");
        break;

    default:
        t7_workshop_ended(id, "CODX_WORKSHOP_NOT_THERE", "", "");
        break;
    }
}

static void explain_workshop(const download_status_t& status)
{
    const net_text_t needed = size_text(status.needed);
    const net_text_t available = size_text(status.available);
    const char* const title = first_title(status);

    list_failure(g_wanted.workshop.id, status);

    switch (status.error)
    {
    case download_error::Cancelled:
        return;

    case download_error::NoDrive:
        say("%s is not connected. Connect it, or pick another place with download_path.", status.drive);
        break;

    case download_error::NoSpace:
        say("Not enough free space on %s for \"%s\": %s needed, %s free.", status.drive, title, needed.text, available.text);
        break;

    case download_error::Full:
        say("%s is full. Free some space and install \"%s\" again to carry on where it stopped.", status.drive, title);
        break;

    case download_error::BigFiles:
        say("\"%s\" has files over 4 GB, which %s can't store because it is formatted as FAT32.", title, status.drive);
        break;

    case download_error::Write:
        say("The files of \"%s\" could not be written to %s.", title, status.drive);
        break;

    case download_error::Damaged:
        say("\"%s\" arrived damaged, so it was removed.", title);
        break;

    case download_error::Memory:
        say("There is not enough memory to download \"%s\" right now.", title);
        break;

    case download_error::NoAnswer:
        say("The download of \"%s\" stopped because Steam did not answer. Install it again to carry on where it stopped.", title);
        break;

    default:
        say("Steam does not offer \"%s\" for download.", title);
        break;
    }

    if (noted())
        notify("CoD-x: the download of %s failed", title);
}

static void take_files(const download_status_t& status)
{
    g_got[0] = 0;
    str_copy(g_got_title, sizeof(g_got_title), first_title(status));

    for (int i = 0; i < status.item_count; ++i)
    {
        const download_item_t& item = status.items[i];

        if (!strcmp(item.leaf, MODS_LEAF))
        {
            char root[SANDBOX_PATH_SIZE + 32];

            snprintf(root, sizeof(root), "%s/CoD-x/T7/%s", status.drive, MODS_LEAF);
            add_mod_folder(root, item.folder);
        }
        else if (workshop_job())
        {
            str_copy(g_got, sizeof(g_got), item.folder);
        }
    }

    refresh_maps();
    g_mods_looked[0] = 0;
    g_done_at = sceKernelGetProcessTime();

    say("\"%s\" is downloaded (%s).", g_got_title, size_text(status.size).text);

    if (noted())
        notify("CoD-x: %s is downloaded", g_got_title);

    if (g_wanted.map_missing)
        str_copy(g_got, sizeof(g_got), g_wanted.map);

    t7_workshop_checking(listed_id());

    g_check_since = sceKernelGetProcessTime();
    g_stage = stage_t::Checking;
}

static void ready()
{
    t7_dvar_set(STATUS_DVAR, "");
    g_stage = stage_t::Ready;

    t7_workshop_ended(listed_id(), nullptr, "", "");

    if (workshop_job())
    {
        g_stage = stage_t::Idle;
        return;
    }

    if (g_wanted.lobby)
    {
        show("lobby\t%s", g_got_title);
        g_stage = stage_t::Idle;
        return;
    }

    show("done\t%s", g_got_title);
    say("Type download to join %s, or download_cancel to stay here.", g_wanted.address);
}

static void check_files()
{
    char reason[192];

    if (!g_got[0])
    {
        ready();
        return;
    }

    const usermap_t* const placed = workshop_job() ? map_named_or_folder(g_got) : nullptr;
    const int state = t7_usermaps_state(placed ? placed->id : g_got, reason, sizeof(reason));

    if (state == T7_USERMAP_READY)
    {
        ready();
        return;
    }

    if (state != T7_USERMAP_BROKEN && time_since(sceKernelGetProcessTime(), g_check_since) < CHECK_LIMIT_US)
        return;

    g_stage = stage_t::Idle;
    t7_dvar_set(STATUS_DVAR, "");

    t7_workshop_ended(listed_id(), "CODX_WORKSHOP_CANT_LOAD", "", "");

    show("broken\t%s\t%s", g_got_title, state == T7_USERMAP_BROKEN ? reason : "CODX_MAPS_NO_ZONE");
    say("\"%s\" is downloaded, but this console can't load it: %s", g_got_title, reason);
}

static void finish(const download_status_t& status)
{
    download_finish();

    if (status.error == download_error::None)
        publish(status, "check");
    else
        t7_dvar_set(STATUS_DVAR, "");

    g_stage = stage_t::Idle;

    if (g_next.on)
    {
        const join_t next = g_next;

        g_next.on = false;

        if (status.error != download_error::None)
        {
            if (workshop_job())
                t7_workshop_waits(g_wanted.workshop.id);
            else
                t7_workshop_ended(g_listed, "", "", "");

            t7_dvar_set(SHOW_DVAR, "close");
            begin(next);
            return;
        }
    }

    if (status.error == download_error::None)
    {
        take_files(status);
        return;
    }

    if (g_paused && workshop_job() && status.error == download_error::Cancelled)
    {
        g_paused = false;
        t7_workshop_waits(g_wanted.workshop.id);
        return;
    }

    if (workshop_job())
    {
        explain_workshop(status);
        return;
    }

    list_failure(g_listed, status);

    if (g_wanted.lobby && status.error == download_error::Nothing)
        ++g_misses;
    else if (g_wanted.lobby)
        snprintf(g_declined, sizeof(g_declined), "%s|%s", g_wanted.map_missing ? g_wanted.map : "", g_wanted.mods);

    if (status.error == download_error::Nothing)
    {
        join_now();
        return;
    }

    if (status.error == download_error::Cancelled)
    {
        t7_dvar_set(SHOW_DVAR, "close");
        return;
    }

    if (!g_wanted.map_missing && (status.error == download_error::NoAnswer || status.error == download_error::NotThere || status.error == download_error::NoSource) && !status.fetched)
    {
        say("The host's mod \"%s\" could not be found, joining without it.", first_title(status));
        join_now();
        return;
    }

    if (!g_wanted.map_missing)
        str_copy(g_skipped, sizeof(g_skipped), g_wanted.address);

    explain(status);
}

static void progress(const download_status_t& status)
{
    const uint64_t now = sceKernelGetProcessTime();

    const uint64_t passed = time_since(now, g_speed_at);

    if (passed < SPEED_EVERY_US)
        return;

    follow(&g_done_rate, status.fetched, passed, REMAINING_KEPT);
    follow(&g_download_rate, status.received, passed, SPEED_KEPT);
    follow(&g_write_rate, status.written, passed, SPEED_KEPT);
    g_speed_at = now;

    const uint64_t left = status.size - (status.done < status.size ? status.done : status.size);

    publish(status, g_done_rate.speed ? time_text(left / g_done_rate.speed).text : "");
}

void t7_download_accept()
{
    if (g_stage == stage_t::Asking)
    {
        g_stage = stage_t::Running;
        start_rates();

        download_status_t status;

        download_status(&status);
        say("Downloading \"%s\", it carries on in the background. Type download_cancel to stop it.", first_title(status));
        list_download(status);
        publish(status, "");
        show_progress(status);
        download_accept();
    }
    else if (g_stage == stage_t::Ready)
    {
        const join_t join = g_wanted;

        g_stage = stage_t::Idle;
        t7_dvar_set(SHOW_DVAR, "close");
        t7_servers_connect(join.address, join.password);
    }
    else if (g_stage == stage_t::Running)
    {
        download_status_t status;

        download_status(&status);
        show_progress(status);
        say("\"%s\": %s of %s.", first_title(status), size_text(status.done).text, size_text(status.size).text);
    }
    else
    {
        say("There is nothing to download. Join a game whose map is not on this console first.");
    }
}

void t7_download_cancel()
{
    if (g_stage == stage_t::Ready || g_stage == stage_t::Checking)
    {
        g_stage = stage_t::Idle;
        t7_dvar_set(STATUS_DVAR, "");
        t7_dvar_set(SHOW_DVAR, "close");
    }
    else if (download_active())
    {
        if (g_stage == stage_t::Running)
            say("The download is stopped and its files are removed.");

        download_cancel();
    }
    else
    {
        say("Nothing is being downloaded.");
    }
}

static void skip()
{
    if (g_stage != stage_t::Asking || g_wanted.map_missing)
        return;

    g_next = {};
    download_cancel();

    download_status_t status;

    do
    {
        sceKernelUsleep(1000);
        download_status(&status);
    } while (status.state != download_state::Ended);

    download_finish();
    g_host_mods[0] = 0;
    join_now();
}

static void take_answer()
{
    char answer[16];

    if (!t7_dvar_read(ANSWER_DVAR, answer, sizeof(answer)) || !answer[0])
        return;

    t7_dvar_set(ANSWER_DVAR, "");

    if (!strcmp(answer, "yes"))
        t7_download_accept();
    else if (!strcmp(answer, "skip"))
        skip();
    else if (!strcmp(answer, "no") && g_stage != stage_t::Idle && g_stage != stage_t::Running)
        t7_download_cancel();
    else if (!strcmp(answer, "stop") && g_stage == stage_t::Running)
        t7_download_cancel();
}

static void accept_workshop(const download_status_t& status)
{
    say("Downloading \"%s\" (%s) to %s, it carries on in the background. Type download_cancel to stop it.", first_title(status), size_text(status.size).text, status.drive);
    g_stage = stage_t::Running;
    start_rates();
    publish(status, "");
    download_accept();
}

static bool playing()
{
    return t7_lobby_in_level() || t7_join_loading_map() || t7_join_in_match();
}

static bool next_workshop()
{
    join_t join = {};

    if (playing() || !t7_workshop_next(&join.workshop))
        return false;

    join.on = true;
    begin(join);

    if (g_stage == stage_t::Idle)
        t7_workshop_ended(join.workshop.id, "CODX_WORKSHOP_MEMORY", "", "");

    return true;
}

static void watch_lobby()
{
    t7_lobby_host_t host;
    char key[sizeof(g_declined)];

    if (!t7_lobby_guest(&host))
    {
        g_declined[0] = 0;
        g_missed[0] = 0;
        g_mods_looked[0] = 0;
        return;
    }

    if (t7_lobby_in_level())
        return;

    if (host.known && !lobby_mods_missing(host))
        borrow(host.mods[0] ? g_mods_here : "", true);

    lobby_key(host, key, sizeof(key));

    if (strcmp(key, g_missed))
    {
        str_copy(g_missed, sizeof(g_missed), key);
        g_misses = 0;
        g_lobby_at = 0;
    }

    if (!strcmp(key, "|") || !strcmp(key, g_declined))
        return;

    const uint64_t now = sceKernelGetProcessTime();

    if (g_lobby_at && time_since(now, g_lobby_at) < LOBBY_EVERY_US)
        return;

    g_lobby_at = now;

    join_t join = {};

    join.on = true;
    join.lobby = true;
    join.map_missing = map_missing(host.map);
    memcpy(join.from, host.ip, sizeof(join.from));
    str_copy(join.map, sizeof(join.map), host.map);
    str_copy(join.mods, sizeof(join.mods), lobby_mods_missing(host) ? g_mods_missing : "");
    begin(join);
}

bool t7_download_lobby_waits(const t7_lobby_host_t& host)
{
    char key[sizeof(g_declined)];

    if (g_wanted.lobby && g_stage == stage_t::Checking && !strcasecmp(g_wanted.map, host.map))
        return true;

    lobby_key(host, key, sizeof(key));

    return strcmp(key, "|") && strcmp(key, g_declined) && (strcmp(key, g_missed) || g_misses < LOBBY_TRIES);
}

void t7_download_progress(t7_download_progress_t* progress)
{
    memset(progress, 0, sizeof(*progress));
    progress->percent = -1;

    if (g_stage == stage_t::Running || g_stage == stage_t::Checking)
    {
        download_status_t status;

        download_status(&status);
        progress->stage = t7_download_stage_t::Loading;
        progress->percent = g_stage == stage_t::Checking ? 100 : status.size ? (int)(status.done * 100 / status.size) : 0;
        str_copy(progress->title, sizeof(progress->title), g_stage == stage_t::Checking ? g_got_title : first_title(status));

        if (g_wanted.map_missing)
            str_copy(progress->map, sizeof(progress->map), g_wanted.map);
    }
    else if (g_done_at && time_since(sceKernelGetProcessTime(), g_done_at) < DONE_SHOWN_US)
    {
        progress->stage = t7_download_stage_t::Done;
        str_copy(progress->title, sizeof(progress->title), g_got_title);
    }

    if (progress->stage != t7_download_stage_t::None)
        memcpy(progress->from, g_from, sizeof(g_from));
}

bool t7_download_before_join(const char* address, int32_t session_mode, const char* map, const char* game_type, const char* host, const char* password)
{
    if (g_passing || !address)
        return false;

    const server_profile_t* const profile = server_profile(game::T7);
    net_adr_t target;

    if (!profile || !net_adr_parse(address, &target, profile->default_port))
        return false;

    if (!t7_join_loading_map() && !t7_join_in_match())
        give_back_mod();

    const bool missing = map_missing(map);

    if (!missing && !strcmp(g_skipped, address))
    {
        g_skipped[0] = 0;

        if (g_stage == stage_t::Ready)
        {
            g_stage = stage_t::Idle;
            t7_dvar_set(SHOW_DVAR, "close");
        }

        return false;
    }

    if (g_stage == stage_t::Running)
    {
        if (!missing)
            return false;

        download_status_t status;

        download_status(&status);
        show_progress(status);
        say("\"%s\" is still downloading. Wait for it, or type download_cancel first.", first_title(status));

        return true;
    }

    join_t join = {};

    join.on = true;
    join.map_missing = missing;
    join.session_mode = session_mode;
    str_copy(join.address, sizeof(join.address), address);
    str_copy(join.map, sizeof(join.map), map ? map : "");
    str_copy(join.game_type, sizeof(join.game_type), game_type ? game_type : "");
    str_copy(join.host, sizeof(join.host), host ? host : "");
    str_copy(join.password, sizeof(join.password), password ? password : "");

    if (missing)
        say("\"%s\" is not on this console, looking for a download.", map);

    if (download_active())
    {
        g_next = join;
        download_cancel();
        return true;
    }

    begin(join);

    return g_stage != stage_t::Idle;
}

const char* t7_download_path()
{
    return g_path;
}

bool t7_download_set_path(const char* wanted)
{
    char path[32];
    const char* name = wanted;

    if (str_starts_with_nocase(name, "/mnt/"))
        name += 5;
    else if (name[0] == '/')
        ++name;

    size_t length = strcspn(name, "/");

    if (name[length] && name[length + 1])
        return false;

    if (length == 4 && !strncasecmp(name, "data", length))
    {
        str_copy(path, sizeof(path), SANDBOX_DATA_ROOT);
    }
    else
    {
        const char* found = nullptr;

        for (const char* const drive : SANDBOX_DRIVES)
            if (strlen(drive) == length && !strncasecmp(drive, name, length))
                found = drive;

        if (!found)
            return false;

        snprintf(path, sizeof(path), "%s/%s", SANDBOX_MOUNT_ROOT, found);
    }

    if (!strcmp(path, g_path))
        return true;

    char line[64];

    str_copy(g_path, sizeof(g_path), path);
    snprintf(line, sizeof(line), "%s \"%s\"", PATH_COMMAND, path);

    if (!console_config_set(PATH_COMMAND, line))
        log_warning("download", "%s could not be saved to config.cfg", PATH_COMMAND);

    return true;
}

void t7_download_map_changed(const char* map)
{
    if (g_changed || !g_joined.on || !map_missing(map))
        return;

    str_copy(g_changed_map, sizeof(g_changed_map), map);
    __sync_synchronize();
    g_changed = true;
}

static void pause_for_match(const download_status_t& status)
{
    if (g_paused || !workshop_job() || !t7_workshop_setting(t7_workshop_setting_t::PauseInMatch) || !playing())
        return;

    g_paused = true;
    say("\"%s\" is paused while you play.", first_title(status));
    download_pause();
}

static void stay_awake()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (!t7_workshop_setting(t7_workshop_setting_t::KeepAwake) || (g_awake_at && time_since(now, g_awake_at) < AWAKE_EVERY_US))
        return;

    g_awake_at = now;
    sceSystemServicePowerTick();
}

static bool may_finish(const download_status_t& status)
{
    return !workshop_job() || !playing() || (g_paused && status.error == download_error::Cancelled);
}

static bool follow_changed_map()
{
    if (!g_changed)
        return false;

    const uint64_t now = sceKernelGetProcessTime();

    if (playing())
        g_menu_since = now;

    if (time_since(now, g_menu_since) < MENU_SETTLE_US)
        return true;

    join_t join = g_joined;

    g_changed = false;
    join.map_missing = true;
    str_copy(join.map, sizeof(join.map), g_changed_map);
    say("The server changed to \"%s\", which is not on this console, looking for a download.", join.map);
    begin(join);

    return true;
}

void t7_download_frame()
{
    if (++g_frames < FRAMES_BETWEEN)
        return;

    g_frames = 0;
    t7_share_frame();
    restore_mod();
    take_answer();

    if (download_active())
    {
        download_status_t status;

        download_status(&status);

        if (status.state == download_state::Asking && g_stage == stage_t::Looking && workshop_job())
            accept_workshop(status);
        else if (status.state == download_state::Asking && g_stage == stage_t::Looking)
            ask(status);
        else if (status.state == download_state::Running)
        {
            pause_for_match(status);
            stay_awake();
            progress(status);
        }
        else if (status.state == download_state::Ended && may_finish(status))
            finish(status);
    }
    else if (g_stage == stage_t::Checking)
    {
        check_files();
    }
    else if (g_stage == stage_t::Idle && !follow_changed_map())
    {
        watch_lobby();

        if (g_stage == stage_t::Idle && !next_workshop() && workshop_job())
            g_wanted = {};
    }

    t7_lua_run_cached(TICK, "@codx/download_tick");
}
