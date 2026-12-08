#include "includes.hpp"
#include "SHARED/core/text.hpp"

static constexpr size_t PATH_BUFFER = 300;
static constexpr size_t FILE_TEXT = (size_t)ADDRESS_LIST_MAX * (ADDRESS_TEXT_MAX + ADDRESS_TAG_MAX + 3);

static int list_limit(const address_list_t* list)
{
    return list->max > 0 && list->max < ADDRESS_LIST_MAX ? list->max : ADDRESS_LIST_MAX;
}

int address_list_load(address_list_t* list)
{
    char path[PATH_BUFFER];
    char text[FILE_TEXT + 1];
    size_t got = 0;
    const int limit = list_limit(list);

    list->count = 0;

    if (!data_path(path, sizeof(path), list->file) || !file_read(path, text, sizeof(text) - 1, &got))
        return 0;

    text[got] = 0;

    for (char* line = text; *line && list->count < limit;)
    {
        char* next = line;

        while (*next && *next != '\n')
            ++next;

        const bool last = *next == 0;

        *next = 0;

        char* tag = line;

        while (*tag && !is_line_blank(*tag))
            ++tag;

        if (*tag)
            *tag++ = 0;

        while (is_line_blank(*tag))
            ++tag;

        size_t tag_length = 0;

        while (tag[tag_length] && !is_line_blank(tag[tag_length]))
            ++tag_length;

        tag[tag_length] = 0;

        char clean[ADDRESS_TEXT_MAX];

        if (net_adr_normalize(line, list->default_port, clean, sizeof(clean)) && address_list_find(list, clean) < 0)
        {
            str_copy(list->items[list->count], ADDRESS_TEXT_MAX, clean);
            str_copy(list->tags[list->count], ADDRESS_TAG_MAX, tag);
            ++list->count;
        }

        if (last)
            break;

        line = next + 1;
    }

    return list->count;
}

bool address_list_save(const address_list_t* list)
{
    char path[PATH_BUFFER];
    char text[FILE_TEXT];
    size_t used = 0;

    if (!data_path(path, sizeof(path), list->file))
        return false;

    for (int i = 0; i < list->count && used + ADDRESS_TEXT_MAX + ADDRESS_TAG_MAX + 3 < sizeof(text); ++i)
    {
        if (list->tags[i][0])
            used += (size_t)snprintf(text + used, sizeof(text) - used, "%s %s\n", list->items[i], list->tags[i]);
        else
            used += (size_t)snprintf(text + used, sizeof(text) - used, "%s\n", list->items[i]);
    }

    return file_write_atomic(path, text, used);
}

int address_list_find(const address_list_t* list, const char* address)
{
    for (int i = 0; i < list->count; ++i)
        if (!strcmp(list->items[i], address))
            return i;

    return -1;
}

bool address_list_add(address_list_t* list, const char* address, const char* tag)
{
    if (address_list_find(list, address) >= 0 || list->count >= list_limit(list))
        return false;

    str_copy(list->items[list->count], ADDRESS_TEXT_MAX, address);
    str_copy(list->tags[list->count], ADDRESS_TAG_MAX, tag ? tag : "");
    ++list->count;

    return true;
}

bool address_list_remove(address_list_t* list, const char* address)
{
    const int at = address_list_find(list, address);

    if (at < 0)
        return false;

    for (int i = at + 1; i < list->count; ++i)
    {
        memcpy(list->items[i - 1], list->items[i], ADDRESS_TEXT_MAX);
        memcpy(list->tags[i - 1], list->tags[i], ADDRESS_TAG_MAX);
    }

    --list->count;

    return true;
}

void address_list_promote(address_list_t* list, const char* address, const char* tag)
{
    const int limit = list_limit(list);
    int at = address_list_find(list, address);
    char kept[ADDRESS_TAG_MAX] = "";

    if (at >= 0)
        str_copy(kept, sizeof(kept), list->tags[at]);
    else
        at = list->count < limit ? list->count++ : limit - 1;

    for (int i = at; i > 0; --i)
    {
        memcpy(list->items[i], list->items[i - 1], ADDRESS_TEXT_MAX);
        memcpy(list->tags[i], list->tags[i - 1], ADDRESS_TAG_MAX);
    }

    str_copy(list->items[0], ADDRESS_TEXT_MAX, address);
    str_copy(list->tags[0], ADDRESS_TAG_MAX, tag && tag[0] ? tag : kept);
}

const char* address_list_tag(const address_list_t* list, const char* address)
{
    const int at = address_list_find(list, address);

    return at >= 0 ? list->tags[at] : "";
}

bool address_list_set_tag(address_list_t* list, const char* address, const char* tag)
{
    const int at = address_list_find(list, address);

    if (at < 0 || !tag || !strcmp(list->tags[at], tag))
        return false;

    str_copy(list->tags[at], ADDRESS_TAG_MAX, tag);

    return true;
}
