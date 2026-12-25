#include "includes.hpp"

static constexpr int SECTION_NAME = 32;
static constexpr int SECTIONS_MAX = 16;
static constexpr int KEY_BLOCK = 128;

struct localize_key_t
{
    char*            name;
    localize_entry_t entries[SECTIONS_MAX];
};

struct key_block_t
{
    localize_key_t keys[KEY_BLOCK];
    key_block_t*   next;
};

static char g_sections[SECTIONS_MAX][SECTION_NAME];
static int g_section_count = 0;
static key_block_t* g_first = nullptr;
static key_block_t* g_last = nullptr;
static int g_last_used = KEY_BLOCK;
static volatile int g_section = -1;
static int g_fallback = -1;

static int section_index(const char* name)
{
    for (int i = 0; i < g_section_count; ++i)
        if (!strcmp(g_sections[i], name))
            return i;

    return -1;
}

static int used_in(const key_block_t* block)
{
    return block == g_last ? g_last_used : KEY_BLOCK;
}

static localize_key_t* key_named(const char* name, size_t length)
{
    for (key_block_t* block = g_first; block; block = block->next)
        for (int i = 0; i < used_in(block); ++i)
            if (!strncmp(block->keys[i].name, name, length) && !block->keys[i].name[length])
                return &block->keys[i];

    if (g_last_used >= KEY_BLOCK)
    {
        key_block_t* const block = (key_block_t*)codx_calloc(1, sizeof(key_block_t));

        if (!block)
            return nullptr;

        if (g_last)
            g_last->next = block;
        else
            g_first = block;

        g_last = block;
        g_last_used = 0;
    }

    char* const copy = (char*)codx_malloc(length + 1);

    if (!copy)
        return nullptr;

    memcpy(copy, name, length);
    copy[length] = 0;
    g_last->keys[g_last_used].name = copy;

    return &g_last->keys[g_last_used++];
}

static int add_section(const char* name, size_t length)
{
    char text[SECTION_NAME];

    if (length >= sizeof(text))
        length = sizeof(text) - 1;

    memcpy(text, name, length);
    text[length] = 0;

    const int found = section_index(text);

    if (found >= 0 || g_section_count >= SECTIONS_MAX)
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
    localize_key_t* const key = key_named(line, key_length);

    if (!key)
        return;

    char* const value = (char*)codx_malloc(value_length + 1);

    if (!value)
        return;

    const char* const source = equals + 1;
    size_t written = 0;

    for (size_t i = 0; i < value_length; ++i)
    {
        if (source[i] == '\\' && i + 1 < value_length && source[i + 1] == 'n')
        {
            value[written++] = '\n';
            ++i;
            continue;
        }

        value[written++] = source[i];
    }

    value[written] = 0;

    key->entries[section].value = value;
    key->entries[section].name = key->name;
}

bool localize_load(const char* text, const char* fallback_section)
{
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

    return g_fallback >= 0 && g_first;
}

void localize_select(const char* section)
{
    const int found = section_index(section);

    g_section = found >= 0 ? found : g_fallback;
}

struct localize_yes_t
{
    const char* text;
    const char* sections;
};

static const localize_yes_t YES_WORDS[] = {
    { "YES", "english" },
    { "OUI", "french" },
    { "JA", "german" },
    { "S\xC3\x8C", "italian" },
    { "S\xC3\xAC", "italian" },
    { "S\xC3\x8D", "spanish mexicanspanish" },
    { "S\xC3\xAD", "spanish mexicanspanish" },
    { "SIM", "portuguese" },
    { "TAK", "polish" },
    { "\xD0\x94\xD0\x90", "russian" },
    { "\xD0\x94\xD0\xB0", "russian" },
    { "ANO", "czech" },
    { "\xE3\x81\xAF\xE3\x81\x84", "japanese" },
    { "\xEC\x98\x88", "korean" },
    { "\xEB\x84\xA4", "korean" },
    { "\xE6\x98\xAF", "traditionalchinese simplifiedchinese" },
};

static bool word_in_list(const char* list, const char* word)
{
    const size_t length = strlen(word);

    for (const char* at = list; at && *at;)
    {
        if (!strncmp(at, word, length) && (at[length] == ' ' || !at[length]))
            return true;

        at = strchr(at, ' ');
        at = at ? at + 1 : nullptr;
    }

    return false;
}

const char* localize_section_for_yes(const char* yes, const char* fallback)
{
    if (!yes)
        return fallback;

    for (const localize_yes_t& word : YES_WORDS)
    {
        if (strcasecmp(yes, word.text))
            continue;

        if (fallback && word_in_list(word.sections, fallback))
            return fallback;

        static char first[SECTION_NAME];
        const char* const space = strchr(word.sections, ' ');
        const size_t length = space ? (size_t)(space - word.sections) : strlen(word.sections);

        if (length >= sizeof(first))
            return fallback;

        memcpy(first, word.sections, length);
        first[length] = 0;
        return first;
    }

    return fallback;
}

const localize_entry_t* localize_find(const char* name)
{
    const int section = g_section;

    if (!name || !name[0] || section < 0 || g_fallback < 0)
        return nullptr;

    for (const key_block_t* block = g_first; block; block = block->next)
        for (int i = 0; i < used_in(block); ++i)
        {
            const localize_key_t& key = block->keys[i];

            if (strcasecmp(key.name, name))
                continue;

            const localize_entry_t* const entry = &key.entries[key.entries[section].value ? section : g_fallback];

            return entry->value ? entry : nullptr;
        }

    return nullptr;
}
