#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"
#include "TITLES/T7/ui/images.hpp"
#include "TITLES/T7/workshop/internal.hpp"

using namespace t7_workshop;
using namespace t7_usermap;

static constexpr char COMMAND_DVAR[] = "codx_workshop_ask";
static constexpr char LUA_HEAD[] = "local w = rawget(_G, \"CoDxWorkshop\") if w ~= nil then ";
static constexpr size_t COMMAND_SIZE = 1024;
static constexpr size_t TEXT_SIZE = 96;
static constexpr size_t LUA_SIZE = 32 * 1024;
static constexpr size_t DESCRIPTION_MAX = 8000;
static constexpr int FRAMES_BETWEEN = 4;
static constexpr int FIELDS_MAX = 6;
static constexpr int PEOPLE_MAX = 128;
static constexpr int PEOPLE_WANTED_MAX = 2 * PAGE_ITEMS;
static constexpr int PAGES_MAX = 32;
static constexpr int PICTURES_AT_ONCE = 6;
static constexpr int SEARCH_TRIES = 2;
static constexpr unsigned IDLE_US = 25 * 1000;
static constexpr uint64_t KEEP_SESSION_US = 20ull * 1000 * 1000;
static constexpr uint64_t CLOSE_DELAY_US = 1000 * 1000;
static constexpr uint64_t MB = 1024 * 1024;

struct wanted_t
{
    uint32_t      serial;
    uint32_t      asked;
    bool          maps;
    bool          mods;
    workshop_sort sort;
    uint32_t      page;
    char          text[TEXT_SIZE];
    bool          installed;
    owned_page_t  owned;
};

struct kept_page_t
{
    uint32_t        number;
    workshop_page_t page;
};

struct person_t
{
    uint64_t id;
    char     name[64];
    bool     sent;
};

static volatile int g_lock = 0;
static volatile bool g_stop = false;
static volatile int g_running = 0;
static thread_t g_thread = {};
static wanted_t g_wanted = {};
static wanted_t g_found_for = {};
static workshop_page_t g_found = {};
static bool g_found_ready = false;
static bool g_found_failed = false;
static uint64_t g_people_wanted[PEOPLE_WANTED_MAX] = {};
static person_t g_people[PEOPLE_MAX] = {};
static int g_person_next = 0;
static uint64_t g_name_wanted = 0;
static workshop_item_t g_named = {};
static bool g_named_ready = false;

static kept_page_t g_pages[PAGES_MAX] = {};
static uint32_t g_pages_asked = 0;
static char* g_unsent = nullptr;
static bool g_open = false;
static bool g_started = false;
static bool g_stopping = false;
static bool g_everything = false;
static bool g_settings_asked = false;
static uint64_t g_closed_at = 0;
static int g_frames = 0;
static char g_commands[COMMAND_SIZE] = "";
static char* g_command = nullptr;

static char* take_part(char** text, char end)
{
    char* const part = *text;
    char* const stop = strchr(part, end);

    if (stop)
        *stop = 0;

    *text = stop ? stop + 1 : nullptr;

    return part;
}

static bool stopped()
{
    return g_stop;
}

static bool search(http_t* http, steam_t** steam, const wanted_t& wanted, workshop_page_t* page)
{
    workshop_query_t query = {};

    query.app = WORKSHOP_APP;
    query.sort = wanted.sort;
    query.page = wanted.page;
    query.count = PAGE_ITEMS;
    query.text = wanted.text;
    query.tag = wanted.mods && !wanted.maps ? MOD_TAG : "";
    query.without = wanted.maps && !wanted.mods ? MOD_TAG : "";

    for (int i = 0; i < SEARCH_TRIES && !stopped(); ++i)
    {
        if (!*steam)
            *steam = steam_open_best(http, stopped);

        if (*steam && workshop_search(*steam, query, page))
            return true;

        steam_close(*steam);
        *steam = nullptr;
    }

    return false;
}

static workshop_item_t owned_item(const owned_item_t& owned)
{
    workshop_item_t item = {};

    item.id = owned.id;
    item.description = "";
    str_copy(item.title, sizeof(item.title), owned.title);
    str_copy(item.picture, sizeof(item.picture), owned.picture);
    snprintf(item.tags, sizeof(item.tags), ",%s,", owned.mod ? MOD_TAG : "");

    return item;
}

static bool read_details(http_t* http, steam_t** steam, const uint64_t* ids, int count, workshop_page_t* details)
{
    for (int i = 0; count && i < SEARCH_TRIES && !stopped(); ++i)
    {
        if (!*steam)
            *steam = steam_open_best(http, stopped);

        if (*steam && workshop_details(*steam, ids, count, details))
            return true;

        steam_close(*steam);
        *steam = nullptr;
    }

    return false;
}

static void read_name(http_t* http, steam_t** steam, uint64_t id)
{
    workshop_page_t details = {};

    g_named = {};

    if (read_details(http, steam, &id, 1, &details) && details.count > 0)
        g_named = details.items[0];

    g_named.id = id;
    g_named.description = "";
    workshop_page_free(&details);
    __atomic_store_n(&g_named_ready, true, __ATOMIC_RELEASE);
}

static bool read_installed(http_t* http, steam_t** steam, const wanted_t& wanted, workshop_page_t* page)
{
    uint64_t ids[PAGE_ITEMS];
    int count = 0;
    workshop_page_t details = {};

    for (int i = 0; i < wanted.owned.count; ++i)
        if (!owned_local(wanted.owned.items[i].id))
            ids[count++] = wanted.owned.items[i].id;

    read_details(http, steam, ids, count, &details);

    page->items = (workshop_item_t*)codx_malloc(sizeof(workshop_item_t) * PAGE_ITEMS);

    if (!page->items)
    {
        workshop_page_free(&details);
        return false;
    }

    page->total = wanted.owned.total;
    page->text = details.text;
    details.text = nullptr;

    for (int i = 0; i < wanted.owned.count; ++i)
    {
        workshop_item_t& item = page->items[page->count++];

        item = owned_item(wanted.owned.items[i]);

        for (int j = 0; j < details.count; ++j)
            if (details.items[j].id == wanted.owned.items[i].id)
                item = details.items[j];
    }

    workshop_page_free(&details);

    return true;
}

static bool known_person(uint64_t id)
{
    for (const person_t& person : g_people)
        if (person.id == id)
            return true;

    return false;
}

static uint64_t person_wanted()
{
    uint64_t found = 0;

    spin_lock(&g_lock);

    for (const uint64_t id : g_people_wanted)
        if (!found && id && !known_person(id))
            found = id;

    spin_unlock(&g_lock);

    return found;
}

static void keep_person(uint64_t id, const char* name)
{
    spin_lock(&g_lock);

    person_t& person = g_people[g_person_next];

    g_person_next = (g_person_next + 1) % PEOPLE_MAX;
    person.id = id;
    person.sent = false;
    str_copy(person.name, sizeof(person.name), name);
    spin_unlock(&g_lock);
}

static void* search_thread(void*)
{
    http_t* const http = http_create(stopped);
    steam_t* steam = nullptr;
    uint32_t done = 0;
    uint32_t changes = steam_account_changes();
    uint64_t used_at = 0;

    while (http && !stopped())
    {
        if (steam && changes != steam_account_changes())
        {
            steam_close(steam);
            steam = nullptr;
        }

        changes = steam_account_changes();

        if (__atomic_load_n(&g_wanted.serial, __ATOMIC_ACQUIRE) != done)
        {
            spin_lock(&g_lock);

            const wanted_t wanted = g_wanted;

            spin_unlock(&g_lock);

            workshop_page_t page = {};
            const bool answered = wanted.installed ? read_installed(http, &steam, wanted, &page) : search(http, &steam, wanted, &page);

            done = wanted.serial;
            used_at = sceKernelGetProcessTime();

            spin_lock(&g_lock);

            workshop_page_t old = g_found;

            g_found = page;
            g_found_for = wanted;
            g_found_failed = !answered;
            g_found_ready = true;
            memmove(g_people_wanted + PAGE_ITEMS, g_people_wanted, sizeof(g_people_wanted) - PAGE_ITEMS * sizeof(g_people_wanted[0]));
            memset(g_people_wanted, 0, PAGE_ITEMS * sizeof(g_people_wanted[0]));

            for (int i = 0; i < page.count && i < PAGE_ITEMS; ++i)
                g_people_wanted[i] = page.items[i].author;

            spin_unlock(&g_lock);
            workshop_page_free(&old);

            continue;
        }

        if (const uint64_t id = __atomic_load_n(&g_name_wanted, __ATOMIC_ACQUIRE); id && !__atomic_load_n(&g_named_ready, __ATOMIC_ACQUIRE))
        {
            read_name(http, &steam, id);
            used_at = sceKernelGetProcessTime();

            continue;
        }

        if (const uint64_t id = person_wanted())
        {
            char name[64];

            steam_person_name(http, id, name, sizeof(name));

            if (!stopped())
                keep_person(id, name);

            continue;
        }

        if (steam && time_since(sceKernelGetProcessTime(), used_at) > KEEP_SESSION_US)
        {
            steam_close(steam);
            steam = nullptr;
        }

        sceKernelUsleep(IDLE_US);
    }

    steam_close(steam);
    http_free(http);
    __sync_fetch_and_sub(&g_running, 1);

    return nullptr;
}

static bool start()
{
    g_stop = false;
    __sync_fetch_and_add(&g_running, 1);

    if (!thread_begin(&g_thread, search_thread, "codx_workshop"))
    {
        __sync_fetch_and_sub(&g_running, 1);
        log_error("workshop", "The Workshop could not start: out of memory");

        return false;
    }

    pictures_start();

    return true;
}

static void free_pages()
{
    for (kept_page_t& kept : g_pages)
    {
        workshop_page_free(&kept.page);
        kept = {};
    }
}

static void clean_up()
{
    thread_end(&g_thread);
    t7_images_forget_web();
    pictures_free();
    workshop_page_free(&g_found);
    free_pages();
    codx_free(g_unsent);
    g_unsent = nullptr;
    g_found_ready = false;
    memset(g_people, 0, sizeof(g_people));
    memset(g_people_wanted, 0, sizeof(g_people_wanted));
}

static net_text_t count_text(uint32_t count)
{
    net_text_t out;

    if (count >= 1000000)
        snprintf(out.text, sizeof(out.text), "%u.%uM", count / 1000000, count % 1000000 / 100000);
    else if (count >= 1000)
        snprintf(out.text, sizeof(out.text), "%u.%uK", count / 1000, count % 1000 / 100);
    else
        snprintf(out.text, sizeof(out.text), "%u", count);

    return out;
}

static net_text_t size_text(uint64_t size)
{
    net_text_t out;

    if (size >= 1024 * MB)
        snprintf(out.text, sizeof(out.text), "%llu.%02llu GB", (unsigned long long)(size / (1024 * MB)), (unsigned long long)(size % (1024 * MB) * 100 / (1024 * MB)));
    else if (size >= MB)
        snprintf(out.text, sizeof(out.text), "%llu MB", (unsigned long long)((size + MB / 2) / MB));
    else
        snprintf(out.text, sizeof(out.text), "%llu KB", (unsigned long long)((size + 1023) / 1024));

    return out;
}

static net_text_t date_text(uint32_t seconds)
{
    net_text_t out;
    const int64_t days = seconds / 86400 + 719468;
    const int64_t era = days / 146097;
    const int64_t day_of_era = days - era * 146097;
    const int64_t year_of_era = (day_of_era - day_of_era / 1460 + day_of_era / 36524 - day_of_era / 146096) / 365;
    const int64_t day_of_year = day_of_era - (365 * year_of_era + year_of_era / 4 - year_of_era / 100);
    const int64_t month_part = (5 * day_of_year + 2) / 153;
    const int64_t day = day_of_year - (153 * month_part + 2) / 5 + 1;
    const int64_t month = month_part < 10 ? month_part + 3 : month_part - 9;
    const int64_t year = year_of_era + era * 400 + (month <= 2 ? 1 : 0);

    snprintf(out.text, sizeof(out.text), "%04d-%02d-%02d", (int)year, (int)month, (int)day);

    return out;
}

bool t7_workshop::lua_send(const char* lua)
{
    if (!t7_lua_state() || !t7_lua_try_lock())
        return false;

    t7_lua_run(lua);
    t7_lua_unlock();

    return true;
}

static bool flush_unsent()
{
    if (!g_unsent)
        return true;

    if (!lua_send(g_unsent))
        return false;

    codx_free(g_unsent);
    g_unsent = nullptr;

    return true;
}

static char* begin_lua(size_t* used)
{
    char* const lua = (char*)codx_malloc(LUA_SIZE);

    *used = 0;

    if (lua)
    {
        lua[0] = 0;
        lua_text(lua, LUA_SIZE, used, "%s", LUA_HEAD);
    }

    return lua;
}

static void send_lua(char* lua, size_t* used)
{
    lua_text(lua, LUA_SIZE, used, " end");
    g_unsent = lua;
    flush_unsent();
}

static const workshop_item_t* page_item(const char* id)
{
    const uint64_t number = strtoull(id, nullptr, 10);

    for (const kept_page_t& kept : g_pages)
        for (int i = 0; i < kept.page.count; ++i)
            if (kept.page.items[i].id == number)
                return &kept.page.items[i];

    return nullptr;
}

static uint32_t distance(uint32_t a, uint32_t b)
{
    return a > b ? a - b : b - a;
}

static uint32_t keep_page(const wanted_t& wanted, const workshop_page_t& page)
{
    if (g_pages_asked != wanted.asked)
    {
        free_pages();
        g_pages_asked = wanted.asked;
    }

    kept_page_t* slot = nullptr;

    for (kept_page_t& kept : g_pages)
    {
        if (kept.number == wanted.page || !kept.number)
        {
            slot = &kept;
            break;
        }

        if (!slot || distance(kept.number, wanted.page) > distance(slot->number, wanted.page))
            slot = &kept;
    }

    const uint32_t dropped = slot->number == wanted.page ? 0 : slot->number;

    workshop_page_free(&slot->page);
    slot->number = wanted.page;
    slot->page = page;

    return dropped;
}

static void send_page()
{
    bool ready = false;
    bool failed = false;
    bool current = false;
    wanted_t wanted = {};
    workshop_page_t page = {};

    spin_lock(&g_lock);

    if (g_found_ready)
    {
        ready = true;
        failed = g_found_failed;
        wanted = g_found_for;
        current = wanted.asked == g_wanted.asked;
        page = g_found;
        g_found = {};
        g_found_ready = false;
    }

    spin_unlock(&g_lock);

    if (!ready)
        return;

    if (!current || failed)
        workshop_page_free(&page);

    if (!current)
        return;

    const uint32_t dropped = failed ? 0 : keep_page(wanted, page);
    size_t used = 0;
    char* const lua = begin_lua(&used);

    if (!lua)
        return;

    lua_text(lua, LUA_SIZE, &used, "w.Page({serial=%u,failed=%s,total=%u,page=%u,", wanted.asked, failed ? "true" : "false", page.total, wanted.page);

    if (dropped)
        lua_text(lua, LUA_SIZE, &used, "dropped=%u,", dropped);

    lua_text(lua, LUA_SIZE, &used, "items={");

    for (int i = 0; i < page.count; ++i)
    {
        const workshop_item_t& item = page.items[i];
        const uint64_t votes = (uint64_t)item.votes_up + item.votes_down;
        const bool unknown = !item.size && !item.updated;
        char id[T7_WORKSHOP_ID];
        char title[WORKSHOP_TITLE_SIZE];

        snprintf(id, sizeof(id), "%llu", (unsigned long long)item.id);
        workshop_plain_text(item.title, title, sizeof(title));
        lua_text(lua, LUA_SIZE, &used, "{id=\"%s\",author=\"%llu\",mod=%s,size=\"%s\",subscribers=\"%s\",updated=\"%s\",shots=%d,", id, (unsigned long long)item.author, workshop_tagged(item, MOD_TAG) ? "true" : "false", size_text(item.size).text, count_text(item.subscribers).text, date_text(item.updated).text, item.shot_count);

        if (unknown)
            lua_text(lua, LUA_SIZE, &used, "unknown=true,");

        if (votes)
            lua_text(lua, LUA_SIZE, &used, "positive=%d,votes=\"%s\",", (int)(((uint64_t)item.votes_up * 100 + votes / 2) / votes), count_text((uint32_t)votes).text);

        lua_text(lua, LUA_SIZE, &used, "title=");
        lua_quote(lua, LUA_SIZE, &used, title[0] ? title : id);
        lua_text(lua, LUA_SIZE, &used, "},");
    }

    lua_text(lua, LUA_SIZE, &used, "}})");
    send_lua(lua, &used);

    if (failed)
        log_warning("workshop", "The Steam Workshop did not answer");
}

static void send_people()
{
    size_t used = 0;
    char* lua = nullptr;

    spin_lock(&g_lock);

    for (person_t& person : g_people)
    {
        if (!person.id || person.sent)
            continue;

        person.sent = true;

        if (!person.name[0])
            continue;

        if (!lua)
            lua = begin_lua(&used);

        if (!lua)
            break;

        lua_text(lua, LUA_SIZE, &used, "w.Person(\"%llu\",", (unsigned long long)person.id);
        lua_quote(lua, LUA_SIZE, &used, person.name);
        lua_text(lua, LUA_SIZE, &used, ") ");
    }

    spin_unlock(&g_lock);

    if (lua)
        send_lua(lua, &used);
}

static void send_pictures()
{
    size_t used = 0;
    char* lua = nullptr;
    char key[PICTURE_KEY];

    for (int i = 0; i < PICTURES_AT_ONCE && pictures_take(key, sizeof(key)); ++i)
    {
        if (!lua)
            lua = begin_lua(&used);

        if (!lua)
            return;

        lua_text(lua, LUA_SIZE, &used, "w.Picture(\"%s\") ", key);
    }

    if (lua)
        send_lua(lua, &used);
}

static const char* shot_address(const workshop_item_t& item, int index)
{
    if (!index)
        return item.picture;

    return index <= item.shot_count ? item.shots[index - 1] : "";
}

static void want_shot(const workshop_item_t& item, const char* id, int index)
{
    char key[PICTURE_KEY];

    snprintf(key, sizeof(key), "%s_%d", id, index);
    pictures_want(key, shot_address(item, index), SHOT_WIDTH, SHOT_HEIGHT);
}

static void send_details(const char* id)
{
    const workshop_item_t* const item = page_item(id);
    char* const text = item ? (char*)codx_malloc(DESCRIPTION_MAX) : nullptr;
    size_t used = 0;
    char* const lua = text ? begin_lua(&used) : nullptr;

    if (lua)
    {
        workshop_plain_text(item->description[0] ? item->description : owned_description(item->id), text, DESCRIPTION_MAX);
        lua_text(lua, LUA_SIZE, &used, "w.Details(\"%s\",", id);
        lua_quote(lua, LUA_SIZE, &used, text);
        lua_text(lua, LUA_SIZE, &used, ")");
        want_shot(*item, id, 0);

        for (int i = 0; item->shot_count && i <= item->shot_count; ++i)
        {
            char key[PICTURE_KEY];

            snprintf(key, sizeof(key), "%s_s%d", id, i);
            pictures_want(key, shot_address(*item, i), STRIP_WIDTH, STRIP_HEIGHT);
        }

        send_lua(lua, &used);
    }

    codx_free(text);
}

static void want_pictures(char* ids)
{
    pictures_forget_waiting(false);

    while (ids)
    {
        const char* const id = take_part(&ids, ',');
        const workshop_item_t* const item = page_item(id);

        pictures_want(id, item ? item->picture : installs_picture(id), CARD_WIDTH, CARD_HEIGHT);
    }
}

static void show_people_again()
{
    spin_lock(&g_lock);

    for (person_t& person : g_people)
        person.sent = false;

    spin_unlock(&g_lock);
}

static void take_command(char* line)
{
    char none[1] = "";
    char* fields[FIELDS_MAX] = { none, none, none, none, none, none };

    for (int i = 0; i < FIELDS_MAX && line; ++i)
        fields[i] = take_part(&line, '\t');

    if (!strcmp(fields[0], "open"))
    {
        g_open = true;
        g_everything = true;
        g_pages_asked = 0;
        pictures_again();
        show_people_again();
    }
    else if (!strcmp(fields[0], "close"))
    {
        g_open = false;
        g_closed_at = sceKernelGetProcessTime();
    }
    else if (!strcmp(fields[0], "find"))
    {
        static owned_page_t owned;
        const uint32_t asked = (uint32_t)strtoul(fields[1], nullptr, 10);
        const uint32_t page = (uint32_t)strtoul(fields[4], nullptr, 10);
        const bool installed = !strcmp(fields[2], "installed");

        if (installed)
            owned_list(fields[5], page, (owned_kind_t)atoi(fields[3]), &owned);

        if (asked != g_wanted.asked)
            pictures_forget_waiting(true);

        spin_lock(&g_lock);
        ++g_wanted.serial;
        g_wanted.asked = asked;
        g_wanted.maps = strcmp(fields[2], "mods") != 0;
        g_wanted.mods = strcmp(fields[2], "maps") != 0;
        g_wanted.sort = (workshop_sort)strtoul(fields[3], nullptr, 10);
        g_wanted.page = page;
        g_wanted.installed = installed;

        if (installed)
            g_wanted.owned = owned;

        str_copy(g_wanted.text, sizeof(g_wanted.text), fields[5]);
        spin_unlock(&g_lock);
    }
    else if (!strcmp(fields[0], "details"))
    {
        send_details(fields[1]);
    }
    else if (!strcmp(fields[0], "shot"))
    {
        if (const workshop_item_t* const item = page_item(fields[1]))
            want_shot(*item, fields[1], atoi(fields[2]));
    }
    else if (!strcmp(fields[0], "install"))
    {
        if (const workshop_item_t* const item = page_item(fields[1]))
            installs_add(*item);
    }
    else if (!strcmp(fields[0], "pictures"))
    {
        want_pictures(fields[1]);
    }
    else if (!strcmp(fields[0], "again"))
    {
        installs_again(fields[1]);
    }
    else if (!strcmp(fields[0], "settings"))
    {
        g_settings_asked = true;
    }
    else if (!strcmp(fields[0], "set"))
    {
        settings_set(fields[1], fields[2]);
        g_settings_asked = true;
    }
    else if (!strcmp(fields[0], "account"))
    {
        account_ask(fields[1]);
    }
    else if (!strcmp(fields[0], "remove"))
    {
        installs_remove(fields[1]);
    }
}

static void take_commands()
{
    if (!g_command && t7_dvar_read(COMMAND_DVAR, g_commands, sizeof(g_commands)) && g_commands[0])
    {
        t7_dvar_set(COMMAND_DVAR, "");
        g_command = g_commands;
    }

    while (g_command && flush_unsent())
        take_command(take_part(&g_command, '\n'));
}

static void name_installs()
{
    if (__atomic_load_n(&g_named_ready, __ATOMIC_ACQUIRE))
    {
        installs_describe(g_named);
        __atomic_store_n(&g_name_wanted, 0, __ATOMIC_RELEASE);
        __atomic_store_n(&g_named_ready, false, __ATOMIC_RELEASE);
    }

    if (!g_name_wanted)
        __atomic_store_n(&g_name_wanted, installs_unnamed(), __ATOMIC_RELEASE);
}

void t7_workshop_frame()
{
    if (++g_frames < FRAMES_BETWEEN)
        return;

    g_frames = 0;
    account_frame();
    installs_keep();

    if (!flush_unsent())
        return;

    take_commands();

    if (g_open && t7_lobby_in_level())
    {
        g_open = false;
        g_closed_at = sceKernelGetProcessTime();
    }

    if (g_stopping)
    {
        if (g_running || !pictures_ended() || account_running())
            return;

        clean_up();
        g_stopping = false;
        g_started = false;
    }

    if (!g_open)
    {
        if (g_started && time_since(sceKernelGetProcessTime(), g_closed_at) > CLOSE_DELAY_US)
        {
            g_stop = true;
            pictures_stop();
            account_stop();
            g_stopping = true;
        }

        return;
    }

    if (!g_started)
        g_started = start();

    if (flush_unsent())
        account_publish(g_everything);

    if ((g_settings_asked || g_everything) && settings_publish(g_everything))
        g_settings_asked = false;

    name_installs();
    installs_publish(g_everything);
    g_everything = false;

    if (flush_unsent())
        send_page();

    if (flush_unsent())
        send_people();

    if (flush_unsent())
        send_pictures();
}
