#include "includes.hpp"
#include "SHARED/download/internal.hpp"

using namespace download;

static constexpr char WEB_LIST_FILE[] = "manifest.json";
static constexpr size_t LIST_MAX = 4 * 1024 * 1024;
static constexpr int STATUS_OK = 200;
static constexpr size_t NAME_SIZE = 256;

bool download_safe_name(const char* name)
{
    if (!name[0] || name[0] == '/')
        return false;

    for (const char* c = name; *c; ++c)
        if ((uint8_t)*c < ' ' || strchr("\\:*?\"<>|", *c))
            return false;

    for (const char* part = name; part;)
    {
        const size_t size = strcspn(part, "/");

        if (!size || part[0] == '.')
            return false;

        part = part[size] ? part + size + 1 : nullptr;
    }

    return true;
}

static bool read_sha1(const char* text, uint8_t out[SHA1_SIZE])
{
    if (strlen(text) != SHA1_SIZE * 2)
        return false;

    for (size_t i = 0; i < SHA1_SIZE; ++i)
    {
        const int high = hex_digit(text[i * 2]);
        const int low = hex_digit(text[i * 2 + 1]);

        if (high < 0 || low < 0)
            return false;

        out[i] = (uint8_t)(high << 4 | low);
    }

    return true;
}

static bool read_rows(const char* text, size_t size, list_t* list)
{
    json_t json;
    size_t used = 0;

    list->files = (file_t*)codx_malloc(sizeof(file_t) * FILES_MAX);
    list->names = (char*)codx_malloc(size + 1);

    if (!list->files || !list->names)
        return false;

    json_init(&json, text, size);

    if (!json_array(&json))
        return false;

    while (json_item(&json))
    {
        char name[NAME_SIZE];
        char hash[SHA1_SIZE * 2 + 8] = "";
        int64_t length = 0;

        if (list->file_count == FILES_MAX || !json_array(&json) || !json_item(&json) || !json_string(&json, name, sizeof(name)) || !json_item(&json) || !json_integer(&json, &length) || length < 0)
            return false;

        file_t* const file = &list->files[list->file_count];

        memset(file, 0, sizeof(*file));

        if (json_item(&json))
        {
            if (!json_string(&json, hash, sizeof(hash)) || !read_sha1(hash, file->sha1))
                return false;

            file->hashed = true;

            while (json_item(&json))
                if (!json_skip(&json))
                    return false;
        }

        for (char* c = name; *c; ++c)
            if (*c == '\\')
                *c = '/';

        const size_t name_size = strlen(name) + 1;

        if (used + name_size > size + 1)
            return false;

        memcpy(list->names + used, name, name_size);
        file->name = list->names + used;
        file->size = (uint64_t)length;
        file->folder = !download_safe_name(name);
        used += name_size;

        if (file->folder)
            log_warning("download", "a file with an unusable name is left out");
        else
            list->size += file->size;

        ++list->file_count;
    }

    return list->file_count > 0;
}

static bool has_file(const list_t& list, const char* needs)
{
    if (!needs[0])
        return true;

    for (int i = 0; i < list.file_count; ++i)
    {
        const char* const slash = strrchr(list.files[i].name, '/');

        if (!strcasecmp(slash ? slash + 1 : list.files[i].name, needs))
            return true;
    }

    return false;
}

static download_error from_address(http_t* http, const char* base, const char* list_name, kind_t kind, list_t* list)
{
    char url[HTTP_URL_SIZE];

    if (snprintf(url, sizeof(url), "%s/%s", base, list_name) >= (int)sizeof(url))
        return download_error::NotThere;

    const int status = http_get(http, url);

    if (status != STATUS_OK)
    {
        log_warning("download", "%s answered %d", url, status);
        return status == HTTP_NO_ANSWER ? download_error::NoAnswer : download_error::NotThere;
    }

    size_t size = 0;
    char* const text = (char*)http_body(http, LIST_MAX, &size);
    const bool read = text && read_rows(text, size, list);

    codx_free(text);

    if (!read)
    {
        log_warning("download", "the file list at %s can't be read", url);
        return download_error::NotThere;
    }

    list->kind = kind;
    str_copy(list->base, sizeof(list->base), base);

    return download_error::None;
}

static bool skipped(const char* name)
{
    const size_t size = strlen(name);

    return size > 4 && (!strcasecmp(name + size - 4, ".dll") || !strcasecmp(name + size - 4, ".exe"));
}

static bool take_keys(steam_t* steam, const steam_item_t& details, list_t* list, uint64_t* code)
{
    return steam && steam_depot_key(steam, details.app, details.app, list->key) && steam_manifest_code(steam, details.app, details.app, details.manifest, code);
}

static download_error from_steam(http_t* http, download_item_t* item, list_t* list, net_stop_t stopped)
{
    steam_item_t details;

    const bool open = steam_item(http, item->workshop, &details);
    steam_t* steam = open ? nullptr : steam_open_account(http, stopped);

    if (!open && !(steam && steam_item_of(steam, item->workshop, &details)))
    {
        steam_close(steam);
        log_warning("download", "the Steam Workshop has no item %s, or it did not answer", item->workshop);
        return download_error::NotThere;
    }

    if (details.title[0])
        str_copy(item->title, sizeof(item->title), details.title);

    if (!steam_hosts(http, &list->hosts))
    {
        steam_close(steam);
        return download_error::NoAnswer;
    }

    uint64_t code = 0;

    if (open)
        steam = steam_open(http, stopped);

    bool answered = steam != nullptr;
    bool allowed = take_keys(steam, details, list, &code);

    steam_close(steam);

    if (!allowed && open)
    {
        steam = steam_open_account(http, stopped);
        answered = answered || steam;
        allowed = take_keys(steam, details, list, &code);
        steam_close(steam);
    }

    if (!answered)
        return download_error::NoAnswer;

    if (!allowed)
    {
        log_warning("download", "Steam does not hand out Workshop item %s to this account", item->workshop);
        return download_error::NotThere;
    }

    if (!depot_list(http, list->hosts, details.app, details.manifest, code, list->key, &list->chunks))
        return download_error::NoAnswer;

    list->kind = kind_t::Steam;
    list->depot = details.app;
    list->files = (file_t*)codx_malloc(sizeof(file_t) * list->chunks.file_count);

    if (!list->files)
        return download_error::Memory;

    memset(list->files, 0, sizeof(file_t) * list->chunks.file_count);
    list->file_count = (int)list->chunks.file_count;
    list->size = 0;

    for (int i = 0; i < list->file_count; ++i)
    {
        const depot_file_t& from = list->chunks.files[i];
        file_t& file = list->files[i];

        file.name = from.name;
        file.size = from.size;
        file.folder = from.folder || skipped(from.name) || !download_safe_name(from.name);

        if (!file.folder)
            list->size += file.size;
    }

    return download_error::None;
}

download_error download::find_list(http_t* http, download_item_t* item, list_t* list, net_stop_t stopped)
{
    download_error worst = download_error::NoSource;

    for (const kind_t kind : { kind_t::Share, kind_t::Web, kind_t::Steam })
    {
        const char* const from = kind == kind_t::Share ? item->share : kind == kind_t::Web ? item->web : item->workshop;

        if (!from[0])
            continue;

        if (stopped())
            return download_error::Cancelled;

        memset(list, 0, sizeof(*list));

        download_error error = kind == kind_t::Steam ? from_steam(http, item, list, stopped) : from_address(http, from, kind == kind_t::Share ? DOWNLOAD_LIST_FILE : WEB_LIST_FILE, kind, list);

        if (error == download_error::None && !has_file(*list, item->needs))
        {
            log_warning("download", "%s has no %s in it", from, item->needs);
            error = download_error::NotThere;
        }

        if (error == download_error::None)
        {
            item->size = list->size;
            log_info("download", "%s: %d files, %llu MB from %s", item->name, list->file_count, (unsigned long long)(list->size >> 20), kind == kind_t::Steam ? "the Steam Workshop" : from);
            return error;
        }

        list_free(list);
        worst = error;
    }

    return stopped() ? download_error::Cancelled : worst;
}

void download::list_free(list_t* list)
{
    for (int i = 0; i < list->file_count; ++i)
        codx_free(list->files[i].parts);

    codx_free(list->files);
    codx_free(list->names);
    depot_list_free(&list->chunks);
    secure_zero(list->key, sizeof(list->key));
    memset(list, 0, sizeof(*list));
}
