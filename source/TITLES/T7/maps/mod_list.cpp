#include "TITLES/T7/includes.hpp"

static bool usable(const char* name)
{
    return name[0] && name[0] != '.' && !strpbrk(name, "/\\\";");
}

bool t7_mods_has(const t7_mod_list_t& list, const char* name)
{
    for (int i = 0; i < list.count; ++i)
        if (!strcasecmp(list.names[i], name))
            return true;

    return false;
}

bool t7_mods_add(t7_mod_list_t* list, const char* name)
{
    if (list->count >= T7_MODS_MAX || !usable(name) || strlen(name) >= T7_MOD_NAME || t7_mods_has(*list, name))
        return false;

    str_copy(list->names[list->count++], T7_MOD_NAME, name);

    return true;
}

bool t7_mods_remove(t7_mod_list_t* list, const char* name)
{
    for (int i = 0; i < list->count; ++i)
    {
        if (strcasecmp(list->names[i], name))
            continue;

        memmove(list->names[i], list->names[i + 1], sizeof(list->names[0]) * (size_t)(list->count - i - 1));
        --list->count;

        return true;
    }

    return false;
}

bool t7_mods_same(const t7_mod_list_t& a, const t7_mod_list_t& b)
{
    if (a.count != b.count)
        return false;

    for (int i = 0; i < a.count; ++i)
        if (strcasecmp(a.names[i], b.names[i]))
            return false;

    return true;
}

void t7_mods_parse(const char* text, t7_mod_list_t* list)
{
    list->count = 0;

    while (text && *text)
    {
        const char* const end = strchr(text, T7_MODS_SEPARATOR);
        const size_t length = end ? (size_t)(end - text) : strlen(text);
        char name[T7_MOD_NAME];

        if (length < sizeof(name))
        {
            memcpy(name, text, length);
            name[length] = 0;
            t7_mods_add(list, name);
        }

        text = end ? end + 1 : nullptr;
    }
}

bool t7_mods_write(const t7_mod_list_t& list, char* out, size_t size)
{
    size_t used = 0;

    out[0] = 0;

    for (int i = 0; i < list.count; ++i)
    {
        const size_t length = strlen(list.names[i]);

        if (used + length + 2 > size)
            return false;

        if (used)
            out[used++] = T7_MODS_SEPARATOR;

        memcpy(out + used, list.names[i], length + 1);
        used += length;
    }

    return true;
}

void t7_mods_chosen(t7_mod_list_t* list)
{
    char text[T7_MODS_TEXT];

    if (!t7_dvar_read(T7_MODS_DVAR, text, sizeof(text)))
        text[0] = 0;

    t7_mods_parse(text, list);
}

void t7_mods_choose(const t7_mod_list_t& list)
{
    char text[T7_MODS_TEXT];

    t7_mods_write(list, text, sizeof(text));
    t7_dvar_set(T7_MODS_DVAR, text);
}

static void write_safe(const t7_mod_list_t& list, char* out, size_t size)
{
    t7_mod_list_t safe = {};

    for (int i = 0; i < list.count; ++i)
    {
        if (!download_safe_name(list.names[i]) || !t7_mods_add(&safe, list.names[i]))
            continue;

        if (!t7_mods_write(safe, out, size))
            --safe.count;
    }

    t7_mods_write(safe, out, size);
}

void t7_mods_share(char* out, size_t size)
{
    t7_mod_list_t list;

    t7_mods_chosen(&list);
    write_safe(list, out, size);
}

void t7_mods_clean(char* text, size_t size)
{
    t7_mod_list_t list;

    t7_mods_parse(text, &list);
    write_safe(list, text, size);
}

void t7_mods_shown(const char* text, char* out, size_t size)
{
    size_t used = 0;

    for (; *text && used + 3 < size; ++text)
    {
        out[used++] = *text == T7_MODS_SEPARATOR ? ',' : *text;

        if (*text == T7_MODS_SEPARATOR)
            out[used++] = ' ';
    }

    out[used] = 0;
}
