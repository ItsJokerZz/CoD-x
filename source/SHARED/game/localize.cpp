#include "includes.hpp"

static constexpr int SECTION_NAME = 32;

static char g_sections[LOCALIZE_SECTIONS_MAX][SECTION_NAME];
static int g_section_count = 0;
static char* g_keys[LOCALIZE_KEYS_MAX];
static int g_key_count = 0;
static localize_entry_t (*g_entries)[LOCALIZE_KEYS_MAX] = nullptr;
static volatile int g_section = -1;
static int g_fallback = -1;

static int section_index(const char* name)
{
    for (int i = 0; i < g_section_count; ++i)
        if (!strcmp(g_sections[i], name))
            return i;

    return -1;
}

static int key_index(const char* name, size_t length)
{
    for (int i = 0; i < g_key_count; ++i)
        if (!strncmp(g_keys[i], name, length) && !g_keys[i][length])
            return i;

    if (g_key_count >= LOCALIZE_KEYS_MAX)
        return -1;

    char* const copy = (char*)codx_malloc(length + 1);

    if (!copy)
        return -1;

    memcpy(copy, name, length);
    copy[length] = 0;
    g_keys[g_key_count] = copy;

    return g_key_count++;
}

static int add_section(const char* name, size_t length)
{
    char text[SECTION_NAME];

    if (length >= sizeof(text))
        length = sizeof(text) - 1;

    memcpy(text, name, length);
    text[length] = 0;

    const int found = section_index(text);

    if (found >= 0 || g_section_count >= LOCALIZE_SECTIONS_MAX)
        return found;

    str_copy(g_sections[g_section_count], sizeof(g_sections[g_section_count]), text);

    return g_section_count++;
}

static void add_entry(int section, const char* line, size_t length)
{
    const char* const equals = (const char*)memchr(line, '=', length);

    if (!equals)
        return;

    const size_t key_length = (size_t)(equals - line);
    const size_t value_length = length - key_length - 1;
    const int key = key_index(line, key_length);

    if (key < 0)
        return;

    char* const value = (char*)codx_malloc(value_length + 1);

    if (!value)
        return;

    memcpy(value, equals + 1, value_length);
    value[value_length] = 0;

    g_entries[section][key].value = value;
    g_entries[section][key].name = g_keys[key];
}

bool localize_load(const char* text, const char* fallback_section)
{
    if (!g_entries)
        g_entries = (localize_entry_t (*)[LOCALIZE_KEYS_MAX])codx_calloc(LOCALIZE_SECTIONS_MAX, sizeof(*g_entries));

    if (!g_entries)
        return false;

    int section = -1;

    while (text && *text)
    {
        const char* end = text;

        while (*end && *end != '\n')
            ++end;

        size_t length = (size_t)(end - text);

        if (length && text[length - 1] == '\r')
            --length;

        if (length > 2 && text[0] == '[' && text[length - 1] == ']')
            section = add_section(text + 1, length - 2);
        else if (length && section >= 0)
            add_entry(section, text, length);

        text = *end ? end + 1 : end;
    }

    g_fallback = section_index(fallback_section);
    g_section = g_fallback;

    return g_fallback >= 0 && g_key_count > 0;
}

void localize_select(const char* section)
{
    const int found = section_index(section);

    g_section = found >= 0 ? found : g_fallback;
}

const char* localize_section()
{
    const int section = g_section;

    return section >= 0 ? g_sections[section] : "";
}

const localize_entry_t* localize_find(const char* name)
{
    const int section = g_section;

    if (!name || !name[0] || section < 0 || g_fallback < 0)
        return nullptr;

    for (int key = 0; key < g_key_count; ++key)
    {
        if (strcasecmp(g_keys[key], name))
            continue;

        const localize_entry_t* entry = &g_entries[section][key];

        if (!entry->value)
            entry = &g_entries[g_fallback][key];

        return entry->value ? entry : nullptr;
    }

    return nullptr;
}

int localize_section_count()
{
    return g_section_count;
}

int localize_key_count()
{
    return g_key_count;
}

int localize_entry_count()
{
    int entries = 0;

    for (int section = 0; section < g_section_count; ++section)
        for (int key = 0; key < g_key_count; ++key)
            if (g_entries[section][key].value)
                ++entries;

    return entries;
}
