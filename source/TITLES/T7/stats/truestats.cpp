#include "TITLES/T7/includes.hpp"

static constexpr int CONTROLLERS = LOCAL_PLAYERS;
static constexpr int ENTRIES_MAX = 1024;
static constexpr size_t MODE_MAX = 4;
static constexpr size_t FIELD_MAX = 40;
static constexpr size_t TEXT_MAX = 56 * 1024;
static constexpr char SEAL_LABEL[] = "true_values";
static constexpr char FILE_LEAF[] = "modified/true_values";
static constexpr char FOLDER_LEAF[] = "modified";
static constexpr char COMMAND_PREFIX[] = "codxtrue|";
static constexpr char FIELD_DVAR[] = "codx_true_field";
static constexpr char ORIGINAL_DVAR[] = "codx_true_orig";
static constexpr char SET_DVAR[] = "codx_true_set";
static constexpr int FRAMES_BETWEEN = 30;

struct true_entry_t
{
    char    mode[MODE_MAX];
    char    field[FIELD_MAX];
    int64_t original;
    int64_t set;
};

struct true_table_t
{
    true_entry_t entries[ENTRIES_MAX];
    int          count;
    bool         loaded;
    bool         dirty;
};

static true_table_t g_tables[CONTROLLERS];
static char g_text[TEXT_MAX];
static uint8_t g_sealed[TEXT_MAX + SEAL_OVERHEAD];
static int g_frames = 0;

static bool table_path(int controller, char* out, size_t size)
{
    return t7_user_file(controller, FILE_LEAF, out, size);
}

static void load_table(int controller)
{
    true_table_t& table = g_tables[controller];
    char path[300];
    size_t sealed_size = 0;
    size_t size = 0;

    table.count = 0;
    table.loaded = true;

    if (!table_path(controller, path, sizeof(path)) || !file_read(path, g_sealed, sizeof(g_sealed), &sealed_size) || !sealed_size)
        return;

    if (!seal_open(SEAL_LABEL, t7_user_id(controller), g_sealed, sealed_size, (uint8_t*)g_text, sizeof(g_text) - 1, &size))
    {
        log_warning("truestats", "The real stats of player %d could not be read, they cannot be restored.", controller + 1);
        return;
    }

    g_text[size] = 0;

    for (char* line = g_text; line && *line && table.count < ENTRIES_MAX;)
    {
        char* const next = strchr(line, '\n');

        if (next)
            *next = 0;

        true_entry_t entry = {};
        long long original = 0;
        long long set = 0;

        if (sscanf(line, "%3s %39s %lld %lld", entry.mode, entry.field, &original, &set) == 4)
        {
            entry.original = original;
            entry.set = set;
            table.entries[table.count++] = entry;
        }

        line = next ? next + 1 : nullptr;
    }
}

static void save_table(int controller)
{
    const true_table_t& table = g_tables[controller];
    char path[300];
    char folder[300];

    if (!table_path(controller, path, sizeof(path)))
        return;

    if (!table.count)
    {
        if (file_exists(path))
            file_remove(path);

        return;
    }

    size_t used = 0;

    for (int i = 0; i < table.count && used + 128 < sizeof(g_text); ++i)
    {
        const true_entry_t& entry = table.entries[i];
        used += (size_t)snprintf(g_text + used, sizeof(g_text) - used, "%s %s %lld %lld\n", entry.mode, entry.field, (long long)entry.original, (long long)entry.set);
    }

    const size_t packed = seal_pack(SEAL_LABEL, t7_user_id(controller), g_text, used, g_sealed, sizeof(g_sealed));

    if (!packed)
        return;

    if (t7_user_file(controller, FOLDER_LEAF, folder, sizeof(folder)))
        dir_make_all(folder);

    file_write_atomic(path, g_sealed, packed);
}

static true_entry_t* find_entry(true_table_t& table, const char* mode, const char* field)
{
    for (int i = 0; i < table.count; ++i)
        if (!strcmp(table.entries[i].mode, mode) && !strcmp(table.entries[i].field, field))
            return &table.entries[i];

    return nullptr;
}

static void mark(int controller, const char* mode, const char* field, int64_t original, int64_t set)
{
    true_table_t& table = g_tables[controller];
    true_entry_t* const found = find_entry(table, mode, field);

    if (found)
    {
        found->set = set;

        if (found->original == set)
        {
            *found = table.entries[--table.count];
        }

        table.dirty = true;
        return;
    }

    if (original == set || table.count >= ENTRIES_MAX)
        return;

    true_entry_t& entry = table.entries[table.count++];

    str_copy(entry.mode, sizeof(entry.mode), mode);
    str_copy(entry.field, sizeof(entry.field), field);
    entry.original = original;
    entry.set = set;
    table.dirty = true;
}

static void clear_mode(int controller, const char* mode)
{
    true_table_t& table = g_tables[controller];
    int removed = 0;

    for (int i = 0; i < table.count;)
    {
        if (!strcmp(table.entries[i].mode, mode))
        {
            table.entries[i] = table.entries[--table.count];
            ++removed;
        }
        else
        {
            ++i;
        }
    }

    table.dirty = true;
    log_info("truestats", "Restored %d real %s stat(s) of player %d.", removed, mode, controller + 1);
}

static int mode_count(int controller, const char* mode)
{
    const true_table_t& table = g_tables[controller];
    int count = 0;

    for (int i = 0; i < table.count; ++i)
        if (!strcmp(table.entries[i].mode, mode))
            ++count;

    return count;
}

static bool reply_entry(int controller, const char* mode, int wanted)
{
    const true_table_t& table = g_tables[controller];
    int seen = 0;

    for (int i = 0; i < table.count; ++i)
    {
        const true_entry_t& entry = table.entries[i];

        if (strcmp(entry.mode, mode))
            continue;

        if (seen++ != wanted)
            continue;

        char number[24];

        t7_dvar_set(FIELD_DVAR, entry.field);
        snprintf(number, sizeof(number), "%lld", (long long)entry.original);
        t7_dvar_set(ORIGINAL_DVAR, number);
        snprintf(number, sizeof(number), "%lld", (long long)entry.set);
        t7_dvar_set(SET_DVAR, number);
        return true;
    }

    return false;
}

bool t7_truestats_command(const char* text, bool* answer)
{
    if (answer)
        *answer = true;

    if (!text || strncmp(text, COMMAND_PREFIX, sizeof(COMMAND_PREFIX) - 1))
        return false;

    char command[16] = "";
    char mode[MODE_MAX] = "";
    char field[FIELD_MAX] = "";
    int controller = -1;
    long long original = 0;
    long long set = 0;
    const char* const body = text + sizeof(COMMAND_PREFIX) - 1;

    const int parsed = sscanf(body, "%15[^|]|%d|%3[^|]|%39[^|]|%lld|%lld", command, &controller, mode, field, &original, &set);

    if (parsed < 3 || controller < 0 || controller >= CONTROLLERS)
        return true;

    if (!g_tables[controller].loaded)
        load_table(controller);

    if (!strcmp(command, "mark") && parsed == 6)
        mark(controller, mode, field, original, set);
    else if (!strcmp(command, "clear"))
        clear_mode(controller, mode);
    else if (!strcmp(command, "has") && answer)
        *answer = mode_count(controller, mode) > 0;
    else if (!strcmp(command, "get") && answer)
        *answer = reply_entry(controller, mode, atoi(field));

    return true;
}

void t7_truestats_frame()
{
    if (++g_frames % FRAMES_BETWEEN)
        return;

    for (int controller = 0; controller < CONTROLLERS; ++controller)
    {
        if (!g_tables[controller].loaded && t7_user_id(controller))
            load_table(controller);

        if (g_tables[controller].dirty)
        {
            g_tables[controller].dirty = false;
            save_table(controller);
        }
    }
}
