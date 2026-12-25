#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/gsc/scripts.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include "TITLES/T7/workshop/internal.hpp"
#include "TITLES/T7/workshop/settings.hpp"
#include <algorithm>
#include <string>
#include <vector>

using namespace t7_workshop;
using namespace t7_usermap;

static constexpr int INSTALLS_MAX = 32;
static constexpr size_t LUA_ROOM = 256;
static constexpr size_t ROW_ROOM = 1024;
static constexpr size_t OWNED_ROOM = 256;
static constexpr char QUEUE_FILE[] = "/data/CoD-x/T7/downloads.txt";
static constexpr char STAGE_ROOT[] = "CoD-x/T7";
static constexpr size_t QUEUE_MAX = 256 * 1024;
static constexpr int QUEUE_FIELDS = 10;
static constexpr uint64_t RESUME_AFTER_US = 15ull * 1000 * 1000;
static constexpr uint64_t LOCAL_ID = 1ull << 63;

enum class install_state : uint8_t
{
    Waiting,
    Looking,
    Loading,
    Checking,
    Done,
    Failed,
    Stopped
};

struct install_t
{
    char          id[T7_WORKSHOP_ID];
    char          title[128];
    char          picture[WORKSHOP_URL_SIZE];
    uint64_t      size;
    uint32_t      subscribers;
    bool          mod;
    install_state state;
    int           permille;
    char          text[160];
    char          first[96];
    char          second[32];
    bool          named;
    bool          joining;
};

static install_t g_installs[INSTALLS_MAX] = {};
static int g_count = 0;
static bool g_changed = false;
static bool g_save = false;
static bool g_loaded = false;
static uint64_t g_resume_at = 0;
static int g_owned_generation = -1;

static const char* state_name(install_state state)
{
    switch (state)
    {
    case install_state::Waiting: return "waiting";
    case install_state::Looking: return "looking";
    case install_state::Loading: return "loading";
    case install_state::Checking: return "checking";
    case install_state::Done: return "done";
    case install_state::Stopped: return "stopped";
    default: return "failed";
    }
}

static bool owned_already(const char* id);

static install_t* find_install(const char* id)
{
    for (int i = 0; i < g_count; ++i)
        if (!strcmp(g_installs[i].id, id))
            return &g_installs[i];

    return nullptr;
}

static bool busy(const install_t& install)
{
    return install.state == install_state::Looking || install.state == install_state::Loading || install.state == install_state::Checking;
}

static void drop(int index)
{
    --g_count;
    memmove(&g_installs[index], &g_installs[index + 1], sizeof(install_t) * (size_t)(g_count - index));
    g_changed = true;
    g_save = true;
}

static bool make_space()
{
    if (g_count < INSTALLS_MAX)
        return true;

    for (int i = 0; i < g_count; ++i)
    {
        if (g_installs[i].state == install_state::Done || g_installs[i].state == install_state::Failed)
        {
            drop(i);
            return true;
        }
    }

    return false;
}

void t7_workshop::installs_add(const workshop_item_t& item)
{
    char id[T7_WORKSHOP_ID];

    snprintf(id, sizeof(id), "%llu", (unsigned long long)item.id);

    install_t* const known = find_install(id);

    if (known && (known->state == install_state::Waiting || busy(*known)))
        return;

    if (known)
        drop((int)(known - g_installs));

    if (!make_space())
        return;

    install_t& install = g_installs[g_count++];

    install = {};
    str_copy(install.id, sizeof(install.id), id);
    str_copy(install.title, sizeof(install.title), item.title);
    str_copy(install.picture, sizeof(install.picture), item.picture);
    install.size = item.size;
    install.subscribers = item.subscribers;
    install.mod = workshop_tagged(item, MOD_TAG);
    install.named = true;
    g_changed = true;
    g_save = true;
    log_info("workshop", "%s is added to the downloads", install.title);
}

uint64_t t7_workshop::installs_unnamed()
{
    for (int i = 0; i < g_count; ++i)
        if (!g_installs[i].named && !g_installs[i].picture[0])
            return strtoull(g_installs[i].id, nullptr, 10);

    return 0;
}

void t7_workshop::installs_describe(const workshop_item_t& item)
{
    char id[T7_WORKSHOP_ID];

    snprintf(id, sizeof(id), "%llu", (unsigned long long)item.id);

    install_t* const install = find_install(id);

    if (!install)
        return;

    install->named = true;

    if (!item.title[0])
        return;

    str_copy(install->title, sizeof(install->title), item.title);
    str_copy(install->picture, sizeof(install->picture), item.picture);
    install->subscribers = item.subscribers;
    g_changed = true;
    g_save = true;
}

const char* t7_workshop::installs_picture(const char* id)
{
    const install_t* const install = find_install(id);

    return install ? install->picture : "";
}

void t7_workshop::installs_again(const char* id)
{
    install_t* const install = find_install(id);

    if (!install || (install->state != install_state::Failed && install->state != install_state::Stopped))
        return;

    install->state = install_state::Waiting;
    install->joining = false;
    g_resume_at = 0;
    g_changed = true;
    g_save = true;
}

void t7_workshop::installs_remove(const char* id)
{
    install_t* const install = find_install(id);

    if (!install)
        return;

    if (busy(*install))
    {
        if (install->state != install_state::Checking)
            t7_download_cancel();

        return;
    }

    if (install->state != install_state::Done)
    {
        download_forget(STAGE_ROOT, USERMAPS_FOLDER, id);
        download_forget(STAGE_ROOT, MODS_FOLDER, id);
    }

    drop((int)(install - g_installs));
}

bool t7_workshop_next(t7_workshop_job_t* job)
{
    if (!g_loaded || (g_resume_at && sceKernelGetProcessTime() < g_resume_at))
        return false;

    g_resume_at = 0;

    for (int i = 0; i < g_count; ++i)
    {
        install_t& install = g_installs[i];

        if (install.state != install_state::Waiting)
            continue;

        if (owned_already(install.id))
        {
            install.state = install_state::Done;
            g_changed = true;
            g_save = true;
            continue;
        }

        install.state = install_state::Looking;
        install.permille = 0;
        install.text[0] = 0;
        g_changed = true;
        str_copy(job->id, sizeof(job->id), install.id);
        str_copy(job->title, sizeof(job->title), install.title);
        job->mod = install.mod;

        return true;
    }

    return false;
}

bool t7_workshop_listed(const t7_workshop_job_t& job, uint64_t size)
{
    if (!g_loaded || !job.id[0] || !numbers_only(job.id))
        return false;

    if (install_t* const known = find_install(job.id))
        drop((int)(known - g_installs));

    if (!make_space())
        return false;

    install_t& install = g_installs[g_count++];

    install = {};
    str_copy(install.id, sizeof(install.id), job.id);
    str_copy(install.title, sizeof(install.title), job.title);
    install.size = size;
    install.mod = job.mod;
    install.state = install_state::Loading;
    install.joining = true;
    g_changed = true;
    g_save = true;

    return true;
}

void t7_workshop_loading(const char* id, int permille, const char* text)
{
    install_t* const install = find_install(id);

    if (!install)
        return;

    install->state = install_state::Loading;
    install->permille = permille;
    str_copy(install->text, sizeof(install->text), text);
    g_changed = true;
}

void t7_workshop_checking(const char* id)
{
    install_t* const install = find_install(id);

    if (!install)
        return;

    install->state = install_state::Checking;
    install->permille = 1000;
    g_changed = true;
}

void t7_workshop_waits(const char* id)
{
    install_t* const install = find_install(id);

    if (!install)
        return;

    install->state = install_state::Waiting;
    g_changed = true;
}

void t7_workshop_ended(const char* id, const char* problem, const char* first, const char* second)
{
    install_t* const install = find_install(id);

    if (!install)
        return;

    g_changed = true;
    g_save = true;

    if (problem && !problem[0])
    {
        drop((int)(install - g_installs));
        return;
    }

    install->state = problem ? install_state::Failed : install_state::Done;
    str_copy(install->text, sizeof(install->text), problem ? problem : "");
    str_copy(install->first, sizeof(install->first), first ? first : "");
    str_copy(install->second, sizeof(install->second), second ? second : "");
}

struct owned_row_t
{
    uint64_t    id;
    const char* name;
    const char* title;
    const char* description;
    char        place[SANDBOX_PATH_SIZE + 64];
    bool        mod;
};

static uint64_t place_id(const char* place)
{
    return fnv1a64(place, strlen(place)) | LOCAL_ID;
}

static void add_row(std::vector<owned_row_t>& rows, const owned_row_t& row)
{
    for (const owned_row_t& known : rows)
        if (known.id == row.id)
            return;

    rows.push_back(row);
}

static bool listed_mod(const char* folder)
{
    for (int i = 0; i < g_map_count; ++i)
        if (g_maps[i].mod && !g_maps[i].deleted && !strcasecmp(g_maps[i].folder, folder))
            return true;

    return false;
}

static std::vector<owned_row_t> owned_rows()
{
    std::vector<owned_row_t> rows;
    const int script_mods = t7_gsc_scan_mods();

    for (int i = 0; i < g_map_count; ++i)
    {
        const usermap_t& map = g_maps[i];
        owned_row_t row = {};

        if (map.deleted)
            continue;

        snprintf(row.place, sizeof(row.place), "%s/%s", map.root, map.folder);
        row.id = map.ugc[0] && numbers_only(map.ugc) ? strtoull(map.ugc, nullptr, 10) : place_id(row.place);
        row.name = map.mod ? map.folder : map.id;
        row.title = map.title;
        row.description = description_of(map);
        row.mod = map.mod;
        add_row(rows, row);
    }

    for (int i = 0; i < script_mods; ++i)
    {
        owned_row_t row = {};
        bool raw = false;
        const char* const folder = t7_gsc_mod(i, &row.title, &row.description, &raw);

        if (listed_mod(folder))
            continue;

        str_copy(row.place, sizeof(row.place), t7_gsc_mod_place(i));
        row.name = folder;
        row.id = place_id(row.place);
        row.mod = true;
        add_row(rows, row);
    }

    return rows;
}

static bool owned_already(const char* id)
{
    const uint64_t wanted = strtoull(id, nullptr, 10);

    for (const owned_row_t& row : owned_rows())
        if (row.id == wanted)
            return true;

    return false;
}

bool t7_workshop::owned_local(uint64_t id)
{
    return (id & LOCAL_ID) != 0;
}

const char* t7_workshop::owned_description(uint64_t id)
{
    for (const owned_row_t& row : owned_rows())
        if (row.id == id)
            return row.description;

    return "";
}

static void owned_picture(const char* place, char* out, size_t size)
{
    char path[sizeof(owned_row_t::place) + 32];

    for (const char* const file : { "previewimage.png", "loadingimage.png" })
    {
        snprintf(path, sizeof(path), "%s/%s", place, file);

        if (strlen(path) < size && file_exists(path))
        {
            str_copy(out, size, path);
            return;
        }
    }
}

static void owned_title(const char* title, char* out, size_t size)
{
    str_copy(out, size, title);

    size_t used = strlen(out);

    if (used + 1 < size)
        return;

    while (used && ((uint8_t)out[used - 1] & 0xC0) == 0x80)
        --used;

    out[used ? used - 1 : 0] = 0;
}

void t7_workshop::owned_list(const char* text, uint32_t page, owned_kind_t kind, owned_page_t* out)
{
    std::vector<owned_row_t> shown;

    memset(out, 0, sizeof(*out));

    for (const owned_row_t& row : owned_rows())
        if ((kind == owned_kind_t::All || row.mod == (kind == owned_kind_t::Mods)) && (!text[0] || str_contains_nocase(row.title, text)))
            shown.push_back(row);

    std::sort(shown.begin(), shown.end(), [](const owned_row_t& a, const owned_row_t& b) { return strcasecmp(a.title, b.title) < 0; });
    out->total = (uint32_t)shown.size();

    for (size_t i = (size_t)(page ? page - 1 : 0) * PAGE_ITEMS; i < shown.size() && out->count < PAGE_ITEMS; ++i)
    {
        const owned_row_t& row = shown[i];
        owned_item_t& item = out->items[out->count++];

        item.id = row.id;
        item.mod = row.mod;
        owned_title(row.title, item.title, sizeof(item.title));
        owned_picture(row.place, item.picture, sizeof(item.picture));
    }
}

static bool send_owned()
{
    const std::vector<owned_row_t> rows = owned_rows();
    const size_t size = LUA_ROOM + rows.size() * OWNED_ROOM;
    char* const lua = (char*)codx_malloc(size);
    size_t used = 0;

    if (!lua)
        return false;

    lua[0] = 0;
    lua_text(lua, size, &used, "local w = rawget(_G, \"CoDxWorkshop\") if w ~= nil then w.Owned({");

    for (const owned_row_t& row : rows)
    {
        lua_text(lua, size, &used, "[\"%llu\"]={mod=%s,name=", (unsigned long long)row.id, row.mod ? "true" : "false");
        lua_quote(lua, size, &used, row.name);
        lua_text(lua, size, &used, "},");
    }

    lua_text(lua, size, &used, "}) end");

    const bool sent = lua_send(lua);

    codx_free(lua);

    return sent;
}

static void add_field(std::string& out, const char* text, char end)
{
    for (; *text; ++text)
        out += (uint8_t)*text < ' ' ? ' ' : *text;

    out += end;
}

static bool save_queue()
{
    std::string text;

    for (int i = 0; i < g_count; ++i)
    {
        const install_t& install = g_installs[i];
        const bool failed = install.state == install_state::Failed;
        char numbers[96];

        if (install.state == install_state::Done || install.joining)
            continue;

        snprintf(numbers, sizeof(numbers), "%d\t%llu\t%u\t%d\t", install.mod ? 1 : 0, (unsigned long long)install.size, (unsigned)install.subscribers, failed ? 1 : 0);
        add_field(text, install.id, '\t');
        text += numbers;
        add_field(text, install.title, '\t');
        add_field(text, install.picture, '\t');
        add_field(text, failed ? install.text : "", '\t');
        add_field(text, failed ? install.first : "", '\t');
        add_field(text, failed ? install.second : "", '\n');
    }

    if (text.empty())
        text = "\n";

    return file_write_atomic_async(QUEUE_FILE, text.data(), text.size());
}

static void load_line(char* line, install_state waiting)
{
    char* fields[QUEUE_FIELDS] = {};
    int count = 0;

    while (line && count < QUEUE_FIELDS)
    {
        char* const end = strchr(line, '\t');

        if (end)
            *end = 0;

        fields[count++] = line;
        line = end ? end + 1 : nullptr;
    }

    if (count != QUEUE_FIELDS || !fields[0][0] || !numbers_only(fields[0]) || g_count >= INSTALLS_MAX || find_install(fields[0]))
        return;

    install_t& install = g_installs[g_count++];

    install = {};
    str_copy(install.id, sizeof(install.id), fields[0]);
    install.mod = atoi(fields[1]) != 0;
    install.size = strtoull(fields[2], nullptr, 10);
    install.subscribers = (uint32_t)strtoul(fields[3], nullptr, 10);
    install.state = atoi(fields[4]) ? install_state::Failed : waiting;
    str_copy(install.title, sizeof(install.title), fields[5]);
    str_copy(install.picture, sizeof(install.picture), fields[6]);
    str_copy(install.text, sizeof(install.text), fields[7]);
    str_copy(install.first, sizeof(install.first), fields[8]);
    str_copy(install.second, sizeof(install.second), fields[9]);
}

static void load_queue()
{
    const install_state waiting = t7_workshop_setting(t7_workshop_setting_t::Resume) ? install_state::Waiting : install_state::Stopped;
    size_t size = 0;
    uint8_t* const data = file_read_all(QUEUE_FILE, QUEUE_MAX, &size);

    g_loaded = true;

    if (!data)
        return;

    std::string text((const char*)data, size);

    codx_free(data);

    for (char* line = text.data(); line;)
    {
        char* const end = strchr(line, '\n');

        if (end)
            *end = 0;

        load_line(line, waiting);
        line = end ? end + 1 : nullptr;
    }

    if (!g_count)
        return;

    g_changed = true;
    g_resume_at = sceKernelGetProcessTime() + RESUME_AFTER_US;
    log_info("workshop", "%d unfinished download(s) from last time", g_count);
}

void t7_workshop::installs_keep()
{
    if (!g_loaded && t7_console_config_applied())
        load_queue();

    if (g_loaded && g_save && save_queue())
        g_save = false;
}

static bool send_installs()
{
    const size_t size = LUA_ROOM + (size_t)g_count * ROW_ROOM;
    char* const lua = (char*)codx_malloc(size);
    size_t used = 0;

    if (!lua)
        return false;

    lua[0] = 0;
    lua_text(lua, size, &used, "local w = rawget(_G, \"CoDxWorkshop\") if w ~= nil then w.Installs({");

    for (int i = 0; i < g_count; ++i)
    {
        const install_t& install = g_installs[i];

        lua_text(lua, size, &used, "{id=\"%s\",mod=%s,state=\"%s\",permille=%d,title=", install.id, install.mod ? "true" : "false", state_name(install.state), install.permille);
        lua_quote(lua, size, &used, install.title);
        lua_text(lua, size, &used, ",text=");
        lua_quote(lua, size, &used, install.text);
        lua_text(lua, size, &used, ",first=");
        lua_quote(lua, size, &used, install.first);
        lua_text(lua, size, &used, ",second=");
        lua_quote(lua, size, &used, install.second);
        lua_text(lua, size, &used, "},");
    }

    lua_text(lua, size, &used, "}) end");

    const bool sent = lua_send(lua);

    codx_free(lua);

    return sent;
}

void t7_workshop::installs_publish(bool everything)
{
    if ((everything || g_owned_generation != g_generation) && send_owned())
        g_owned_generation = g_generation;

    if ((everything || g_changed) && send_installs())
        g_changed = false;
}
