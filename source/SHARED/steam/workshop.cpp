#include "includes.hpp"
#include "SHARED/steam/workshop.hpp"

static constexpr char SEARCH_JOB[] = "PublishedFile.QueryFiles#1";
static constexpr char DETAILS_JOB[] = "PublishedFile.GetDetails#1";
static constexpr char PERSONAL_JOB[] = "PublishedFile.GetUserFiles#1";
static constexpr char PERSON_URL[] = "https://steamcommunity.com/miniprofile/%u/json";
static constexpr size_t ASK_SIZE = 512;
static constexpr size_t PERSON_MAX = 64 * 1024;
static constexpr uint64_t RESULT_OK = 1;
static constexpr uint64_t PREVIEW_PICTURE = 0;
static constexpr uint64_t TREND_DAYS = 7;
static constexpr int STATUS_OK = 200;

static void copy_text(const proto_field_t& field, char* out, size_t size)
{
    size_t used = 0;
    size_t read = 0;

    for (; read < field.size && used + 1 < size; ++read)
        if (field.data[read] >= ' ')
            out[used++] = (char)field.data[read];

    if (read < field.size)
    {
        while (used && ((uint8_t)out[used - 1] & 0xC0) == 0x80)
            --used;

        if (used && (uint8_t)out[used - 1] >= 0xC0)
            --used;
    }

    out[used] = 0;
}

static void copy_url(const proto_field_t& field, char* out, size_t size)
{
    out[0] = 0;

    if (field.size < size && field.size > 8 && !memcmp(field.data, "https://", 8))
    {
        memcpy(out, field.data, field.size);
        out[field.size] = 0;
    }
}

static void add_tag(workshop_item_t* item, const proto_field_t& field)
{
    proto_field_t name;
    char tag[48];

    if (!proto_find(field.data, field.size, 1, &name) || name.type != PROTO_BYTES)
        return;

    copy_text(name, tag, sizeof(tag));

    const size_t used = strlen(item->tags);

    if (used + strlen(tag) + 3 < sizeof(item->tags))
        snprintf(item->tags + used, sizeof(item->tags) - used, "%s%s,", used ? "" : ",", tag);
}

static void add_shot(workshop_item_t* item, const proto_field_t& field)
{
    proto_field_t url;

    if (item->shot_count == WORKSHOP_SHOTS_MAX || proto_find_number(field.data, field.size, 7, PREVIEW_PICTURE) != PREVIEW_PICTURE)
        return;

    if (!proto_find(field.data, field.size, 3, &url) || url.type != PROTO_BYTES)
        return;

    copy_url(url, item->shots[item->shot_count], WORKSHOP_URL_SIZE);

    if (item->shots[item->shot_count][0])
        ++item->shot_count;
}

static bool read_item(const proto_field_t& from, workshop_item_t* item, char* text, size_t* used)
{
    proto_in_t in = { from.data, from.data + from.size };
    proto_field_t field;
    uint64_t result = RESULT_OK;

    memset(item, 0, sizeof(*item));
    item->description = "";

    while (proto_next(&in, &field))
    {
        const bool bytes = field.type == PROTO_BYTES;

        switch (field.id)
        {
        case 1: result = field.value; break;
        case 2: item->id = field.value; break;
        case 3: item->author = field.value; break;
        case 8: item->size = field.value; break;
        case 20: item->updated = (uint32_t)field.value; break;
        case 39: item->subscribers = (uint32_t)field.value; break;

        case 11:
            if (bytes)
                copy_url(field, item->picture, sizeof(item->picture));
            break;

        case 16:
            if (bytes)
                copy_text(field, item->title, sizeof(item->title));
            break;

        case 17:
        case 18:
            if (bytes && !item->description[0])
            {
                memcpy(text + *used, field.data, field.size);
                text[*used + field.size] = 0;
                item->description = text + *used;
                *used += field.size + 1;
            }
            break;

        case 51:
            if (bytes)
                add_shot(item, field);
            break;

        case 52:
            if (bytes)
                add_tag(item, field);
            break;

        case 55:
            if (bytes)
            {
                item->votes_up = (uint32_t)proto_find_number(field.data, field.size, 2, 0);
                item->votes_down = (uint32_t)proto_find_number(field.data, field.size, 3, 0);
            }
            break;

        default:
            break;
        }
    }

    return result == RESULT_OK && item->id && item->title[0];
}

static bool ask_items(steam_t* steam, const char* job, const proto_out_t& ask, uint32_t item_field, workshop_page_t* page)
{
    const uint8_t* answer = nullptr;
    size_t size = 0;

    if (ask.full || !steam_call(steam, job, ask, &answer, &size))
        return false;

    page->items = (workshop_item_t*)codx_malloc(sizeof(workshop_item_t) * WORKSHOP_PAGE_MAX);
    page->text = (char*)codx_malloc(size + WORKSHOP_PAGE_MAX * 2);

    if (!page->items || !page->text)
    {
        workshop_page_free(page);
        return false;
    }

    proto_in_t in = { answer, answer + size };
    proto_field_t field;
    size_t used = 0;

    while (proto_next(&in, &field))
    {
        if (field.id == item_field && field.type == PROTO_BYTES && page->count < WORKSHOP_PAGE_MAX && read_item(field, &page->items[page->count], page->text, &used))
            ++page->count;
        else if (field.id == 1 && field.type == PROTO_VARINT)
            page->total = (uint32_t)field.value;
    }

    return true;
}

bool workshop_details(steam_t* steam, const uint64_t* ids, int count, workshop_page_t* page)
{
    uint8_t bytes[ASK_SIZE];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };

    memset(page, 0, sizeof(*page));

    for (int i = 0; i < count && i < WORKSHOP_PAGE_MAX; ++i)
        proto_fixed64(&ask, 1, ids[i]);

    for (const uint32_t wanted : { 2, 3, 6 })
        proto_number(&ask, wanted, 1);

    return ask_items(steam, DETAILS_JOB, ask, 1, page);
}

static bool ask_personal(steam_t* steam, const workshop_query_t& query, workshop_page_t* page)
{
    uint8_t bytes[ASK_SIZE];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };

    if (!steam->signed_in)
        return true;

    proto_fixed64(&ask, 1, steam->id);
    proto_number(&ask, 2, query.app);
    proto_number(&ask, 4, query.page);
    proto_number(&ask, 5, query.count < WORKSHOP_PAGE_MAX ? query.count : WORKSHOP_PAGE_MAX);
    proto_text(&ask, 6, query.sort == workshop_sort::Uploads ? "myfiles" : "mysubscriptions");

    if (query.tag && query.tag[0])
        proto_text(&ask, 10, query.tag);

    if (query.without && query.without[0])
        proto_text(&ask, 11, query.without);

    for (const uint32_t wanted : { 19, 20, 22 })
        proto_number(&ask, wanted, 1);

    return ask_items(steam, PERSONAL_JOB, ask, 3, page);
}

bool workshop_search(steam_t* steam, const workshop_query_t& query, workshop_page_t* page)
{
    uint8_t bytes[ASK_SIZE];
    proto_out_t ask = { bytes, sizeof(bytes), 0, false };

    memset(page, 0, sizeof(*page));

    if (query.sort == workshop_sort::Subscriptions || query.sort == workshop_sort::Uploads)
        return ask_personal(steam, query, page);

    proto_number(&ask, 1, (uint64_t)query.sort);
    proto_number(&ask, 2, query.page);
    proto_number(&ask, 3, query.count < WORKSHOP_PAGE_MAX ? query.count : WORKSHOP_PAGE_MAX);
    proto_number(&ask, 5, query.app);

    if (query.tag && query.tag[0])
        proto_text(&ask, 6, query.tag);

    if (query.without && query.without[0])
        proto_text(&ask, 7, query.without);

    if (query.text && query.text[0])
        proto_text(&ask, 11, query.text);

    if (query.sort == workshop_sort::Trending)
        proto_number(&ask, 14, TREND_DAYS);

    for (const uint32_t wanted : { 17, 18, 20 })
        proto_number(&ask, wanted, 1);

    return ask_items(steam, SEARCH_JOB, ask, 2, page);
}

void workshop_page_free(workshop_page_t* page)
{
    codx_free(page->items);
    codx_free(page->text);
    memset(page, 0, sizeof(*page));
}

bool workshop_tagged(const workshop_item_t& item, const char* tag)
{
    char wanted[64];

    snprintf(wanted, sizeof(wanted), ",%s,", tag);

    return strstr(item.tags, wanted) != nullptr;
}

static bool address_at(const char* text)
{
    return str_starts_with_nocase(text, "http://") || str_starts_with_nocase(text, "https://") || str_starts_with_nocase(text, "www.");
}

static const char* mark_at(const char* text, char* name, size_t size, bool* closes)
{
    static constexpr const char* names[] = { "b", "i", "u", "s", "h1", "h2", "h3", "h4", "p", "hr", "url", "img", "list", "olist", "*", "quote", "code", "noparse", "spoiler", "strike",
        "table", "tr", "th", "td", "previewyoutube", "dynamiclink", "color", "center", "emoticon", "sticker", "carousel", "video" };
    const char* p = text + 1;
    size_t length = 0;

    *closes = *p == '/';
    p += *closes ? 1 : 0;

    while (length + 1 < size && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '*'))
        name[length++] = ascii_lower(*p++);

    name[length] = 0;

    if (*p != ']' && *p != '=' && *p != ' ')
        return nullptr;

    for (const char* const known : names)
    {
        if (strcmp(known, name))
            continue;

        p += strcspn(p, "]\n");

        return *p == ']' ? p + 1 : nullptr;
    }

    return nullptr;
}

struct plain_text_t
{
    char*  out;
    size_t size;
    size_t used;
    int    breaks;
};

static void plain_break(plain_text_t* text)
{
    while (text->used && text->out[text->used - 1] == ' ')
        --text->used;

    if (text->breaks < 2)
        text->out[text->used++] = '\n';

    ++text->breaks;
}

static void plain_char(plain_text_t* text, char c)
{
    if (c == ' ' && (!text->used || text->out[text->used - 1] == ' ' || text->out[text->used - 1] == '\n'))
        return;

    text->out[text->used++] = c;
    text->breaks = c == ' ' ? text->breaks : 0;
}

void workshop_plain_text(const char* from, char* out, size_t size)
{
    static constexpr size_t ROOM = 4;
    plain_text_t text = { out, size, 0, 2 };

    while (*from && text.used + ROOM < size)
    {
        const uint8_t c = (uint8_t)*from;
        char mark[16];
        bool closes = false;
        const char* const after = c == '[' ? mark_at(from, mark, sizeof(mark), &closes) : nullptr;

        if (after)
        {
            const bool heading = mark[0] == 'h' || !strcmp(mark, "p") || !strcmp(mark, "tr");

            from = after;

            if (!strcmp(mark, "img") && !closes)
            {
                const char* const end = strstr(from, "[/");

                from = end ? end : from + strlen(from);
            }
            else if (!strcmp(mark, "*") && !closes)
            {
                if (!text.breaks)
                    plain_break(&text);

                plain_char(&text, '-');
                plain_char(&text, ' ');
            }
            else if (heading && !text.breaks)
            {
                plain_break(&text);
            }
        }
        else if (address_at(from))
        {
            from += strcspn(from, " \t\r\n[");
        }
        else if (c >= 0xF0)
        {
            ++from;

            while (((uint8_t)*from & 0xC0) == 0x80)
                ++from;
        }
        else
        {
            ++from;

            if (c == '\n')
                plain_break(&text);
            else if (c == ' ' || c == '\t')
                plain_char(&text, ' ');
            else if (c > ' ')
                plain_char(&text, (char)c);
        }
    }

    size_t used = text.used;

    if (*from)
    {
        while (used && ((uint8_t)out[used - 1] & 0xC0) == 0x80)
            --used;

        if (used && (uint8_t)out[used - 1] >= 0xC0)
            --used;
    }

    while (used && (out[used - 1] == ' ' || out[used - 1] == '\n'))
        --used;

    out[used] = 0;
}

bool steam_person_name(http_t* http, uint64_t id, char* out, size_t size)
{
    char url[96];
    char key[64];
    size_t length = 0;

    out[0] = 0;
    snprintf(url, sizeof(url), PERSON_URL, (unsigned)(uint32_t)id);

    if (http_get(http, url) != STATUS_OK)
        return false;

    char* const text = (char*)http_body(http, PERSON_MAX, &length);

    if (!text)
        return false;

    json_t json;

    json_init(&json, text, length);

    if (json_object(&json))
        while (json_member(&json, key, sizeof(key)))
            if (strcmp(key, "persona_name") || !json_string(&json, out, size))
                if (!json_skip(&json))
                    break;

    codx_free(text);

    return out[0] != 0;
}
