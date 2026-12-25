#include "TITLES/T7/includes.hpp"
#include "SHARED/console/dvars.hpp"
#include "TITLES/T7/console/dvars.hpp"

EMBED_TEXT(t7_console_names, "source/data/T7/console_names.txt");

static constexpr int32_t DVAR_POOL_CAPACITY = 4096;
static constexpr size_t COMMAND_NAME = 8;
static constexpr int COMMAND_LIMIT = 4096;
static constexpr const char* SERVER_COMMANDS[] = { "fast_restart" };
static constexpr int EXTRAS_MAX = 64;
static constexpr int KNOWN_MAX = 4096;
static constexpr size_t KNOWN_TEXT = 128 * 1024;
static constexpr size_t HASH_NAME_SIZE = 12;
static constexpr int32_t SESSION_MODE_MASK = 0xF;
static constexpr int32_t SESSION_MODE_UNSET = 3;
static constexpr int32_t SESSION_MODE_FALLBACK = 1;

struct known_t
{
    uint32_t hash;
    uint32_t offset;
};

struct list_t
{
    console_entry_t each;
    void*           user;
    uintptr_t       pool;
    int32_t         count;
    const char*     extras[EXTRAS_MAX];
    bool            seen[EXTRAS_MAX];
    int             extra_count;
};

static known_t g_known[KNOWN_MAX];
static char g_known_text[KNOWN_TEXT];
static int g_known_count = 0;
static bool g_known_built = false;

static int known_order(const void* a, const void* b)
{
    const uint32_t left = ((const known_t*)a)->hash;
    const uint32_t right = ((const known_t*)b)->hash;

    return left < right ? -1 : left > right ? 1 : 0;
}

static void build_known()
{
    if (g_known_built)
        return;

    g_known_built = true;

    size_t used = 0;

    for (const char* at = t7_console_names; at && *at && g_known_count < KNOWN_MAX;)
    {
        const char* const end = strchr(at, '\n');
        size_t length = end ? (size_t)(end - at) : strlen(at);

        if (length && at[length - 1] == '\r')
            --length;

        if (length > 2 && (at[0] == 'v' || at[0] == 'c') && at[1] == ' ' && used + length < sizeof(g_known_text))
        {
            memcpy(g_known_text + used, at + 2, length - 2);
            g_known_text[used + length - 2] = 0;
            g_known[g_known_count].hash = t7_dvar_hash(g_known_text + used);
            g_known[g_known_count].offset = (uint32_t)used;
            ++g_known_count;
            used += length - 1;
        }

        if (!end)
            break;

        at = end + 1;
    }

    qsort(g_known, (size_t)g_known_count, sizeof(known_t), known_order);
}

static const char* known_name(uint32_t hash)
{
    int low = 0;
    int high = g_known_count - 1;

    while (low <= high)
    {
        const int middle = (low + high) / 2;

        if (g_known[middle].hash == hash)
            return g_known_text + g_known[middle].offset;

        if (g_known[middle].hash < hash)
            low = middle + 1;
        else
            high = middle - 1;
    }

    return nullptr;
}

void t7_dvar_label(uintptr_t dvar, char* out, size_t size)
{
    build_known();

    const uint32_t hash = *(const uint32_t*)dvar;
    const char* const known = known_name(hash);

    if (known)
        str_copy(out, size, known);
    else
        snprintf(out, size, "0x%08X", hash);
}

static bool server_command(uint32_t hash)
{
    for (const char* const name : SERVER_COMMANDS)
        if (t7_dvar_hash(name) == hash)
            return true;

    return false;
}

static bool dvar_listed(uintptr_t pool, int32_t count, const char* name)
{
    const uint32_t hash = t7_dvar_hash(name);

    if (server_command(hash) || !known_name(hash))
        return false;

    for (int32_t i = 0; i < count && i < DVAR_POOL_CAPACITY; ++i)
    {
        const uintptr_t dvar = pool + (uintptr_t)i * T7_DVAR_SIZE;

        if (*(const uint32_t*)dvar == hash && *(const int16_t*)(dvar + T7_DVAR_FLAGS) >= 0)
            return true;
    }

    return false;
}

static void each_game_command(void (*each)(const char* name, void* user), void* user)
{
    uintptr_t command = *(const uintptr_t*)game_offset(t7_addr::console::cmd_functions);

    for (int guard = 0; command && guard < COMMAND_LIMIT && readable(command, COMMAND_NAME + sizeof(uintptr_t)); ++guard)
    {
        const char* const name = *(const char* const*)(command + COMMAND_NAME);

        if (name && readable((uintptr_t)name, 1) && name[0])
            each(name, user);

        command = *(const uintptr_t*)command;
    }
}

struct search_t
{
    const char* name;
    bool        found;
};

static void match_command(const char* name, void* user)
{
    search_t* const search = (search_t*)user;

    if (!strcasecmp(name, search->name))
        search->found = true;
}

bool t7_game_command_exists(const char* name)
{
    search_t search = { name, false };

    each_game_command(match_command, &search);

    return search.found;
}

static void list_command(const char* name, void* user)
{
    list_t* const list = (list_t*)user;

    if (dvar_listed(list->pool, list->count, name))
        return;

    list->each(name, true, list->user);

    for (int i = 0; i < list->extra_count; ++i)
        if (!strcasecmp(name, list->extras[i]))
            list->seen[i] = true;
}

static void add_extra(const char* name, void* user)
{
    list_t* const list = (list_t*)user;

    if (list->extra_count < EXTRAS_MAX)
        list->extras[list->extra_count++] = name;
}

static void enumerate(console_entry_t each, void* user)
{
    build_known();

    const uintptr_t base = (uintptr_t)get_base_address();
    const int32_t count = *(const int32_t*)(base + t7_addr::console::g_dvarCount);
    const uintptr_t pool = base + t7_addr::console::s_dvarPool;

    for (int32_t i = 0; i < count && i < DVAR_POOL_CAPACITY; ++i)
    {
        const uintptr_t dvar = pool + (uintptr_t)i * T7_DVAR_SIZE;

        if (*(const int16_t*)(dvar + T7_DVAR_FLAGS) < 0)
            continue;

        const uint32_t hash = *(const uint32_t*)dvar;

        if (server_command(hash))
            continue;

        const char* const name = known_name(hash);

        if (name)
        {
            each(name, false, user);
            continue;
        }

        char hashed[HASH_NAME_SIZE];

        snprintf(hashed, sizeof(hashed), "0x%08X", hash);
        each(hashed, false, user);
    }

    list_t list = { each, user, pool, count, {}, {}, 0 };

    for (const char* const name : SERVER_COMMANDS)
        add_extra(name, &list);

    t7_command_lines(add_extra, &list);
    each_game_command(list_command, &list);

    for (int i = 0; i < list.extra_count; ++i)
        if (!list.seen[i] && !dvar_listed(pool, count, list.extras[i]))
            each(list.extras[i], true, user);
}

static uintptr_t mode_dvar(uintptr_t dvar)
{
    if (*(const int32_t*)(dvar + T7_DVAR_TYPE) != T7_DVAR_SESSION)
        return dvar;

    int32_t mode = *(const int32_t*)((uintptr_t)get_base_address() + t7_addr::console::sessionModeState) & SESSION_MODE_MASK;

    if (mode == SESSION_MODE_UNSET)
        mode = SESSION_MODE_FALLBACK;

    const uintptr_t slot = dvar + T7_DVAR_SESSION_DVARS + (uintptr_t)mode * sizeof(uintptr_t);
    const uintptr_t specific = readable(slot, sizeof(uintptr_t)) ? *(const uintptr_t*)slot : 0;

    return specific && readable(specific, T7_DVAR_SIZE) ? specific : dvar;
}

static int8_t shared_type(uintptr_t dvar)
{
    switch (*(const int32_t*)(dvar + T7_DVAR_TYPE))
    {
    case T7_DVAR_BOOL:
        return IW_DVAR_BOOL;
    case T7_DVAR_FLOAT:
        return IW_DVAR_FLOAT;
    case T7_DVAR_VEC2:
        return IW_DVAR_VEC2;
    case T7_DVAR_VEC3:
    case T7_DVAR_LINEAR_COLOR:
    case T7_DVAR_COLOR_XYZ:
    case T7_DVAR_COLOR_LAB:
        return IW_DVAR_VEC3;
    case T7_DVAR_VEC4:
        return IW_DVAR_VEC4;
    case T7_DVAR_INT:
        return IW_DVAR_INT;
    case T7_DVAR_ENUM:
        return IW_DVAR_ENUM;
    case T7_DVAR_STRING:
        return IW_DVAR_STRING;
    case T7_DVAR_COLOR:
        return IW_DVAR_COLOR;
    case T7_DVAR_INT64:
        return DVAR_INT64;
    case T7_DVAR_UINT64:
        return DVAR_UINT64;
    default:
        return -1;
    }
}

void t7_dvar_domain(uintptr_t dvar, char* out, size_t size)
{
    dvar_domain_text(shared_type(dvar), dvar + T7_DVAR_DOMAIN_MIN, out, size);
}

static void format_value(uintptr_t dvar, size_t slot, char* out, size_t size)
{
    out[0] = 0;
    dvar_value_text(shared_type(dvar), dvar + slot, dvar + T7_DVAR_DOMAIN_MIN, out, size);
}

static bool describe(const char* name, console_detail_t* out)
{
    if (!t7_console_ready())
        return false;

    const uintptr_t found = t7_dvar_find(name);

    if (!found || !readable(found, T7_DVAR_SIZE))
        return false;

    const uintptr_t dvar = mode_dvar(found);
    char current[CONSOLE_INSPECT_VALUE];

    if (!t7_dvar_read(name, out->value, sizeof(out->value)))
        format_value(dvar, T7_DVAR_CURRENT, out->value, sizeof(out->value));

    format_value(dvar, T7_DVAR_CURRENT, current, sizeof(current));
    format_value(dvar, T7_DVAR_LATCHED, out->latched, sizeof(out->latched));
    format_value(dvar, T7_DVAR_RESET, out->reset, sizeof(out->reset));
    out->has_latched = strcmp(current, out->latched) != 0;
    t7_dvar_domain(dvar, out->domain, sizeof(out->domain));

    return true;
}

static bool inspect(const char* name, char* out, size_t size)
{
    return t7_console_ready() && t7_dvar_read(name, out, size);
}

void t7_console_dvars_install()
{
    console_set_inspector(inspect);
    console_set_dictionary(t7_console_names);
    console_set_enumerator(enumerate);
    console_set_describer(describe);
}

void t7_console_dvars_remove()
{
    console_set_inspector(nullptr);
    console_set_dictionary(nullptr);
    console_set_enumerator(nullptr);
    console_set_describer(nullptr);
}
