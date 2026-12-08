#include "TITLES/IW6/includes.hpp"

static constexpr int ARENA_MAX = 64;
static constexpr size_t ARENA_STRIDE = 4508;
static constexpr size_t ARENA_MAPNAME = 13876;
static constexpr size_t ARENA_LONGNAME = 13844;
static constexpr size_t ARENA_MAPIMAGE = 13924;

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr int BROWSER_ROWS = 64;
static constexpr uint64_t PUBLISH_SPACING_US = 500 * 1000;
static constexpr char REFRESH_DVAR[] = "iw6_sl_refresh";

static constexpr size_t RECORD_SIZE = 400;

static char g_published[BROWSER_ROWS][RECORD_SIZE];
static int g_published_count = -1;
static char g_published_state[16];
static uint32_t g_revision = 0;
static uint64_t g_last_publish = 0;

static void add_text(const char* text)
{
    ((cbuf_add_text_t)((uintptr_t)get_base_address() + iw6_addr::console::Cbuf_AddText))(0, text);
}

static void clean_copy(char* out, size_t size, const char* text)
{
    size_t used = 0;

    for (const char* c = text; *c && used + 1 < size; ++c)
        out[used++] = (*c == '|' || *c == '"' || *c == ';' || *c == '\\' || (unsigned char)*c < 0x20) ? ' ' : *c;

    out[used] = 0;
}

static void set_dvar(const char* name, const char* value)
{
    char command[RECORD_SIZE + 64];

    snprintf(command, sizeof(command), "set %s \"%s\"\n", name, value);
    add_text(command);
}

static bool arena_find(const char* map, char* longname, size_t longname_size, char* image, size_t image_size)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const int* const count = (const int*)(base + iw6_addr::arena::ui_numArenas);

    longname[0] = 0;
    image[0] = 0;

    if (*count <= 0)
        ((void (*)())(base + iw6_addr::arena::UI_LoadArenas))();

    const int arenas = *count < ARENA_MAX ? *count : ARENA_MAX;

    for (int i = 0; i < arenas; ++i)
    {
        const char* const entry = (const char*)(base + iw6_addr::arena::ui_arenaInfos + ARENA_STRIDE * (size_t)i);

        if (!str_equals_nocase(entry + ARENA_MAPNAME, map))
            continue;

        clean_copy(longname, longname_size, entry + ARENA_LONGNAME);
        clean_copy(image, image_size, entry + ARENA_MAPIMAGE);
        return true;
    }

    return false;
}

static void publish(server_list_t* list)
{
    server_entry_t* const entries = (server_entry_t*)pool_alloc(sizeof(server_entry_t) * SERVER_LIST_MAX);

    if (!entries)
        return;

    const int count = serverlist_snapshot(list, entries, SERVER_LIST_MAX);
    int rows = 0;

    for (int i = 0; i < count && rows < BROWSER_ROWS; ++i)
    {
        const server_entry_t& entry = entries[i];
        char host[64];
        char map[64];
        char type[32];
        char description[96];
        char mod[32];
        char record[RECORD_SIZE];

        clean_copy(host, sizeof(host), entry.host_name);
        clean_copy(map, sizeof(map), entry.map_name);
        clean_copy(type, sizeof(type), entry.game_type);
        clean_copy(description, sizeof(description), entry.description);
        clean_copy(mod, sizeof(mod), entry.mod_name);

        char longname[40];
        char image[40];

        arena_find(map, longname, sizeof(longname), image, sizeof(image));

        snprintf(record, sizeof(record), "%s|%s|%s|%d|%d|%d|%s|%d|%s|%s|%d|%d|%d|%s|%s", host, map, type, entry.clients, entry.max_clients, entry.bots, net_adr_text(entry.address).text, entry.ping_ms, description, mod, entry.hardcore ? 1 : 0, entry.is_private ? 1 : 0, net_adr_is_lan(entry.address) ? 1 : 0, longname, image);

        if (strcmp(record, g_published[rows]))
        {
            char name[16];

            snprintf(name, sizeof(name), "iw6_sl_%02d", rows);
            set_dvar(name, record);
            str_copy(g_published[rows], sizeof(g_published[rows]), record);
        }

        ++rows;
    }

    pool_free(entries);

    if (rows != g_published_count)
    {
        char text[16];

        snprintf(text, sizeof(text), "%d", rows);
        set_dvar("iw6_sl_count", text);
        g_published_count = rows;
    }
}

struct saved_list_t
{
    const char* file;
    const char* dvar;
    int         max;
    int         count;
    char        addresses[32][24];
};

static saved_list_t g_favorites = { "favorites.txt", "iw6_sl_fav", 32, 0, {} };
static saved_list_t g_recent = { "recent.txt", "iw6_sl_recent", 20, 0, {} };
static bool g_saved_loaded = false;

struct request_t
{
    const char* dvar;
    char        handled[32];
};

static request_t g_refresh_request = { REFRESH_DVAR, {} };
static request_t g_favorite_request = { "iw6_sl_favorite", {} };
static request_t g_joined_request = { "iw6_sl_joined", {} };

static bool take_request(request_t& request, char* out, size_t size)
{
    char value[32];

    if (!iw6_dvar_text(iw6_dvar_find(request.dvar), IW6_DVAR_CURRENT, value, sizeof(value)) || !value[0] || !strcmp(value, "0"))
    {
        request.handled[0] = 0;
        return false;
    }

    if (!strcmp(value, request.handled))
        return false;

    str_copy(request.handled, sizeof(request.handled), value);
    str_copy(out, size, value);
    set_dvar(request.dvar, "");

    return true;
}

static int saved_find(const saved_list_t& saved, const char* address)
{
    for (int i = 0; i < saved.count; ++i)
        if (!strcmp(saved.addresses[i], address))
            return i;

    return -1;
}

static void saved_remove(saved_list_t& saved, int index)
{
    for (int i = index; i + 1 < saved.count; ++i)
        str_copy(saved.addresses[i], sizeof(saved.addresses[i]), saved.addresses[i + 1]);

    --saved.count;
}

static void saved_push_front(saved_list_t& saved, const char* address)
{
    const int found = saved_find(saved, address);

    if (found >= 0)
        saved_remove(saved, found);

    if (saved.count >= saved.max)
        saved.count = saved.max - 1;

    for (int i = saved.count; i > 0; --i)
        str_copy(saved.addresses[i], sizeof(saved.addresses[i]), saved.addresses[i - 1]);

    str_copy(saved.addresses[0], sizeof(saved.addresses[0]), address);
    ++saved.count;
}

static void saved_publish(const saved_list_t& saved)
{
    char text[32 * 24 + 8];
    size_t used = 0;

    text[0] = 0;

    for (int i = 0; i < saved.count; ++i)
        used += (size_t)snprintf(text + used, sizeof(text) - used, "%s%s", i ? " " : "", saved.addresses[i]);

    set_dvar(saved.dvar, text);
}

static void saved_save(const saved_list_t& saved)
{
    char path[256];
    char text[32 * 26 + 8];
    size_t used = 0;

    if (!iw6_user_file(saved.file, path, sizeof(path)))
        return;

    for (int i = 0; i < saved.count; ++i)
        used += (size_t)snprintf(text + used, sizeof(text) - used, "%s\n", saved.addresses[i]);

    if (!file_write_atomic(path, text, used))
        printf("[browser] %s could not be saved\n", path);
}

static void saved_load(saved_list_t& saved, server_list_t* list)
{
    char path[256];
    char text[32 * 26 + 8];
    size_t size = 0;

    saved.count = 0;

    if (iw6_user_file(saved.file, path, sizeof(path)) && file_read(path, text, sizeof(text) - 1, &size))
    {
        text[size] = 0;

        for (char* line = text; *line && saved.count < saved.max;)
        {
            char* end = line;

            while (*end && *end != '\n' && *end != '\r')
                ++end;

            const char next = *end;
            *end = 0;

            char normalized[24];

            if (net_adr_normalize(line, 27016, normalized, sizeof(normalized)) && saved_find(saved, normalized) < 0)
            {
                str_copy(saved.addresses[saved.count++], sizeof(saved.addresses[0]), normalized);
                serverlist_probe(list, normalized);
            }

            line = next ? end + 1 : end;
        }
    }

    saved_publish(saved);
}

static void handle_requests(server_list_t* list)
{
    char value[32];
    char normalized[24];

    if (take_request(g_refresh_request, value, sizeof(value)))
    {
        serverlist_request_refresh(list);
        serverlist_broadcast(list, 27016);

        for (int i = 0; i < g_favorites.count; ++i)
            serverlist_probe(list, g_favorites.addresses[i]);

        for (int i = 0; i < g_recent.count; ++i)
            serverlist_probe(list, g_recent.addresses[i]);

        printf("[browser] server list refresh asked for from the menu\n");
    }

    if (take_request(g_favorite_request, value, sizeof(value)) && net_adr_normalize(value, 27016, normalized, sizeof(normalized)))
    {
        const int found = saved_find(g_favorites, normalized);

        if (found >= 0)
            saved_remove(g_favorites, found);
        else
            saved_push_front(g_favorites, normalized);

        saved_save(g_favorites);
        saved_publish(g_favorites);
        printf("[browser] %s %s favorites\n", normalized, found >= 0 ? "removed from" : "added to");
    }

    if (take_request(g_joined_request, value, sizeof(value)) && net_adr_normalize(value, 27016, normalized, sizeof(normalized)))
    {
        saved_push_front(g_recent, normalized);
        saved_save(g_recent);
        saved_publish(g_recent);
    }
}

void iw6_browser_frame()
{
    server_list_t* const list = serverlist_find(server_profile(game::IW6));

    if (!list)
        return;

    if (!g_saved_loaded && iw6_user_ready())
    {
        g_saved_loaded = true;
        saved_load(g_favorites, list);
        saved_load(g_recent, list);
        printf("[browser] %d favorite(s) and %d recent server(s) loaded\n", g_favorites.count, g_recent.count);
    }

    handle_requests(list);

    const char* const state = serverlist_searching(list) ? "searching" : "ready";

    if (strcmp(state, g_published_state))
    {
        set_dvar("iw6_sl_state", state);
        str_copy(g_published_state, sizeof(g_published_state), state);
    }

    const uint32_t revision = serverlist_revision(list);
    const uint64_t now = sceKernelGetProcessTime();

    if (revision == g_revision && g_published_count >= 0)
        return;

    if (now - g_last_publish < PUBLISH_SPACING_US)
        return;

    g_revision = revision;
    g_last_publish = now;
    publish(list);
}
