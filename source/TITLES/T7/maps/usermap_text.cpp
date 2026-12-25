#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/maps/usermap_internal.hpp"

using namespace t7_usermap;

static constexpr char WORKSHOP_FILE[] = "workshop.json";
static constexpr size_t WORKSHOP_MAX = 4 * 1024 * 1024;

static constexpr const char* BB_TAGS[] = { "h1", "h2", "h3", "b", "i", "u", "s", "strike", "spoiler", "noparse", "code", "quote", "url", "img",
    "previewyoutube", "list", "olist", "*", "hr", "table", "tr", "th", "td" };

static constexpr const char* URL_PREFIXES[] = { "http://", "https://", "www." };
static constexpr int BB_TAG_SCAN = 512;
static constexpr int BB_LIST_DEPTH = 8;
static constexpr size_t DESCRIPTION_GROWTH = 64;

struct bb_tag_t
{
    char        name[16];
    bool        closing;
    bool        valued;
    const char* end;
};

static bool is_bb_tag(const char* name)
{
    for (const char* const tag : BB_TAGS)
        if (!strcmp(tag, name))
            return true;

    return false;
}

static bool read_bb_tag(const char* at, bb_tag_t* tag)
{
    const char* p = at + 1;

    tag->closing = *p == '/';

    if (tag->closing)
        ++p;

    size_t n = 0;

    while (n + 1 < sizeof(tag->name) && ((*p >= 'a' && *p <= 'z') || (*p >= 'A' && *p <= 'Z') || (*p >= '0' && *p <= '9') || *p == '*'))
    {
        tag->name[n++] = (char)(*p >= 'A' && *p <= 'Z' ? *p + 32 : *p);
        ++p;
    }

    tag->name[n] = 0;

    if (!n || !is_bb_tag(tag->name))
        return false;

    tag->valued = *p == '=';

    for (int i = 0; i < BB_TAG_SCAN && *p && *p != '\n'; ++i, ++p)
    {
        if (*p == ']')
        {
            tag->end = p + 1;
            return true;
        }
    }

    return false;
}

static const char* find_bb_closing(const char* from, const char* name)
{
    for (const char* p = from; *p; ++p)
    {
        bb_tag_t tag;

        if (p[0] == '[' && p[1] == '/' && read_bb_tag(p, &tag) && !strcmp(tag.name, name))
            return tag.end;
    }

    return nullptr;
}

static size_t url_length(const char* text, const char* at)
{
    if (at != text && at[-1] != ' ' && at[-1] != '\n' && at[-1] != '(' && at[-1] != ']' && at[-1] != ':')
        return 0;

    for (const char* const prefix : URL_PREFIXES)
    {
        if (strncasecmp(at, prefix, strlen(prefix)))
            continue;

        size_t n = 0;

        while (at[n] && at[n] != ' ' && at[n] != '\n' && at[n] != '[' && at[n] != '\r')
            ++n;

        return n;
    }

    return 0;
}

static void expand_bbcode(const char* in, char* out, size_t size)
{
    size_t used = 0;
    int upper = 0;
    int depth = 0;
    int numbers[BB_LIST_DEPTH] = {};

    const auto put = [&](char c)
    {
        if (used + 1 < size)
            out[used++] = c;
    };

    const auto text = [&](const char* s)
    {
        while (*s)
            put(*s++);
    };

    const auto line = [&]()
    {
        if (used && out[used - 1] != '\n')
            put('\n');
    };

    const auto paragraph = [&]()
    {
        if (!used)
            return;

        line();

        if (used < 2 || out[used - 2] != '\n')
            put('\n');
    };

    for (const char* at = in; *at;)
    {
        bb_tag_t tag;

        if (*at == '[' && read_bb_tag(at, &tag))
        {
            const char* next = tag.end;
            const char* const name = tag.name;
            bool block = true;

            if (!strcmp(name, "img") || !strcmp(name, "previewyoutube"))
            {
                block = false;

                if (!tag.closing && !tag.valued)
                {
                    const char* const close = find_bb_closing(next, name);
                    next = close ? close : next + strlen(next);
                }
            }
            else if (name[0] == 'h' && name[1] >= '1' && name[1] <= '3' && !name[2])
            {
                if (!tag.closing)
                {
                    paragraph();
                    ++upper;
                }
                else
                {
                    if (upper)
                        --upper;

                    line();
                }
            }
            else if (!strcmp(name, "list") || !strcmp(name, "olist"))
            {
                if (!tag.closing)
                {
                    if (depth < BB_LIST_DEPTH)
                        numbers[depth] = name[0] == 'o' ? 0 : -1;

                    ++depth;
                }
                else if (depth)
                {
                    --depth;
                }

                line();
            }
            else if (!strcmp(name, "*"))
            {
                line();

                const int level = depth > 0 && depth <= BB_LIST_DEPTH ? depth - 1 : -1;

                if (level >= 0 && numbers[level] >= 0)
                {
                    char number[16];

                    snprintf(number, sizeof(number), "%d. ", ++numbers[level]);
                    text(number);
                }
                else
                {
                    text("- ");
                }
            }
            else if (!strcmp(name, "hr"))
            {
                paragraph();
            }
            else if (!strcmp(name, "quote") || !strcmp(name, "code") || !strcmp(name, "table"))
            {
                line();
            }
            else if (!strcmp(name, "tr"))
            {
                if (tag.closing)
                    line();
            }
            else if (!strcmp(name, "td") || !strcmp(name, "th"))
            {
                if (tag.closing)
                    text("  ");

                block = false;
            }
            else
            {
                block = false;
            }

            if (block && *next == '\n')
                ++next;

            at = next;
            continue;
        }

        const size_t url = url_length(in, at);

        if (url)
        {
            at += url;
            continue;
        }

        const unsigned char c = (unsigned char)*at;

        if (c == 0xE2 && (unsigned char)at[1] == 0x80 && at[2])
        {
            const unsigned char d = (unsigned char)at[2];
            const char* const replacement = d == 0x98 || d == 0x99 ? "'" :
                                            d == 0x9C || d == 0x9D ? "\"" :
                                            d == 0x93 || d == 0x94 || d == 0xA2 ? "-" :
                                            d == 0xA6 ? "..." : nullptr;

            if (replacement)
            {
                text(replacement);
                at += 3;
                continue;
            }
        }

        if (c == 0xC2 && (unsigned char)at[1] == 0xA0)
        {
            put(' ');
            at += 2;
            continue;
        }

        if (c >= 0xF0)
        {
            ++at;

            while (((unsigned char)*at & 0xC0) == 0x80)
                ++at;

            continue;
        }

        if (c == '\t')
        {
            put(' ');
            ++at;
            continue;
        }

        if (c < 0x20 && c != '\n')
        {
            ++at;
            continue;
        }

        put(upper && c >= 'a' && c <= 'z' ? (char)(c - 32) : (char)c);
        ++at;
    }

    out[used] = 0;
}

static bool separator_line(const char* text, size_t length)
{
    if (length < 3)
        return false;

    for (size_t i = 0; i < length; ++i)
        if (text[i] != ' ' && !strchr("-=_~*#+.:|", text[i]))
            return false;

    return true;
}

static void tidy_lines(const char* in, char* out, size_t size)
{
    size_t used = 0;
    bool any = false;
    bool blank = false;

    for (const char* cursor = in; *cursor;)
    {
        const char* end = strchr(cursor, '\n');

        if (!end)
            end = cursor + strlen(cursor);

        const char* s = cursor;
        const char* e = end;

        cursor = *end ? end + 1 : end;

        while (s < e && *s == ' ')
            ++s;

        while (e > s && e[-1] == ' ')
            --e;

        if (s == e || separator_line(s, (size_t)(e - s)))
        {
            blank = any;
            continue;
        }

        if (any && used + 1 < size)
            out[used++] = '\n';

        if (any && blank && used + 1 < size)
            out[used++] = '\n';

        any = true;
        blank = false;

        bool space = false;

        for (const char* p = s; p < e && used + 1 < size; ++p)
        {
            if (*p == ' ' && space)
                continue;

            space = *p == ' ';
            out[used++] = *p;
        }
    }

    out[used] = 0;
}

static char* format_description(const char* raw)
{
    const char* const source = raw ? raw : "";
    const size_t room = strlen(source) * 2 + DESCRIPTION_GROWTH;
    char* const expanded = (char*)codx_malloc(room);
    char* const tidy = (char*)codx_malloc(room);

    if (!expanded || !tidy)
    {
        codx_free(expanded);
        codx_free(tidy);
        return nullptr;
    }

    expand_bbcode(source, expanded, room);
    tidy_lines(expanded, tidy, room);
    codx_free(expanded);

    char* const fitted = (char*)codx_realloc(tidy, strlen(tidy) + 1);

    return fitted ? fitted : tidy;
}

const char* t7_usermap::description_of(const usermap_t& map)
{
    return map.description ? map.description : "";
}

void t7_usermap::read_workshop(usermap_t* map, const char* dir)
{
    char path[320];
    size_t size = 0;
    char* raw = nullptr;

    snprintf(path, sizeof(path), "%s/%s", dir, WORKSHOP_FILE);

    uint8_t* const data = file_read_all(path, WORKSHOP_MAX, &size);

    if (data)
    {
        json_t json;
        char key[32];

        raw = (char*)codx_calloc(1, size + 1);
        json_init(&json, (const char*)data, size);

        if (json_object(&json))
        {
            while (json_member(&json, key, sizeof(key)))
            {
                bool read = false;

                if (!strcmp(key, "Title"))
                    read = json_string(&json, map->title, sizeof(map->title));
                else if (!strcmp(key, "Description") && raw)
                    read = json_string(&json, raw, size + 1);
                else if (!strcmp(key, "PublisherID"))
                    read = json_string(&json, map->ugc, sizeof(map->ugc));

                if (!read && !json_skip(&json))
                    break;
            }
        }

        codx_free(data);
    }

    map->description = format_description(raw);
    codx_free(raw);

    if (!numbers_only(map->ugc))
        map->ugc[0] = 0;

    if (!map->title[0])
        str_copy(map->title, sizeof(map->title), map->name);

    for (size_t i = 0; i + 1 < sizeof(map->title_caps) && map->title[i]; ++i)
        map->title_caps[i] = (char)toupper((unsigned char)map->title[i]);
}

struct name_text_t
{
    char        key[64];
    const char* value;
    const char* name;
};

static constexpr int NAME_TEXTS_MAX = 32;
static constexpr char MP_PREFIX[] = "mp_";

static name_text_t g_name_texts[NAME_TEXTS_MAX] = {};
static volatile int g_name_text_count = 0;
static volatile int g_name_text_lock = 0;

static constexpr char CAPS_SUFFIX[] = "_CAPS";

static bool key_is_title_caps(const char* key, const char* title_caps)
{
    const size_t length = strlen(key);
    const size_t suffix = sizeof(CAPS_SUFFIX) - 1;

    return length > suffix && !strcasecmp(key + length - suffix, CAPS_SUFFIX) && strlen(title_caps) == length - suffix && !strncasecmp(key, title_caps, length - suffix);
}

static bool key_names_map(const char* key, const usermap_t& map)
{
    const char* const short_name = map.name + sizeof(MP_PREFIX) - 1;

    return key_is_title_caps(key, map.title_caps) || (short_name[0] && !str_contains_nocase(key, "DESC") && str_contains_nocase(key, short_name));
}

const void* t7_usermaps_name_text(const char* key)
{
    if (!key || !key[0] || !g_maps || strlen(key) >= sizeof(g_name_texts[0].key))
        return nullptr;

    for (int i = 0; i < g_name_text_count; ++i)
        if (!strcasecmp(g_name_texts[i].key, key))
            return &g_name_texts[i].value;

    const usermap_t* found = nullptr;

    for (int i = 0; i < g_map_count && !found; ++i)
    {
        const usermap_t& map = g_maps[i];

        if (!map.mod && !map.deleted && map.title_caps[0] && !strncasecmp(map.name, MP_PREFIX, sizeof(MP_PREFIX) - 1) && key_names_map(key, map))
            found = &map;
    }

    if (!found)
        return nullptr;

    spin_lock(&g_name_text_lock);

    name_text_t* entry = nullptr;

    for (int i = 0; i < g_name_text_count && !entry; ++i)
        if (!strcasecmp(g_name_texts[i].key, key))
            entry = &g_name_texts[i];

    if (!entry && g_name_text_count < NAME_TEXTS_MAX)
    {
        entry = &g_name_texts[g_name_text_count];
        str_copy(entry->key, sizeof(entry->key), key);
        entry->value = found->title_caps;
        entry->name = entry->key;
        __sync_synchronize();
        g_name_text_count = g_name_text_count + 1;
    }

    spin_unlock(&g_name_text_lock);

    return entry ? &entry->value : nullptr;
}
