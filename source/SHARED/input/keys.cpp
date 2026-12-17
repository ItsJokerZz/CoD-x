#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/input/keys.hpp"

static constexpr size_t KEY_NAME_SIZE = 16;
static constexpr size_t KEY_NAME_NUMBER = 8;
static constexpr int KEY_NAMES_MAX = 512;
static constexpr int PRINTABLE_FIRST = 33;
static constexpr int PRINTABLE_LAST = 126;
static constexpr int KEY_QUOTE = 34;
static constexpr int KEY_SEMICOLON = 59;
static constexpr size_t COMMAND_MAX = 32;
static constexpr size_t TEXT_MAX = 1000;
static constexpr size_t LINE_MAX_LENGTH = TEXT_MAX + 64;
static constexpr int FRAMES_BEFORE_LOAD = 120;
static constexpr int FRAMES_BETWEEN_POLLS = 30;
static constexpr int FRAMES_AFTER_PUBLISH = 10;
static constexpr int BINDS_PER_COMMAND = 2;
static constexpr char BINDS_DVAR[] = "codx_kbm_binds";
static constexpr char ENTRY_END = ';';
static constexpr char WHEEL_COMMAND[] = "weapnext";
static constexpr const char* WHEEL_KEYS[] = { "MWHEELUP", "MWHEELDOWN" };

struct default_bind_t
{
    const char* key;
    const char* command;
};

static const default_bind_t DEFAULT_BINDS[] = {
    { "TAB", "togglescores" },
    { "ESCAPE", "togglemenu" },
    { "SPACE", "+gostand" },
    { "1", "weapnext" },
    { "2", "weapnext" },
    { "3", "+actionslot 3" },
    { "4", "+actionslot 4" },
    { "5", "+actionslot 2" },
    { "N", "+actionslot 1" },
    { "`", "toggleconsole" },
    { "A", "+moveleft" },
    { "C", "+togglecrouch" },
    { "D", "+moveright" },
    { "E", "+melee_zoom" },
    { "F", "+activate" },
    { "G", "+frag" },
    { "Q", "+smoke" },
    { "R", "+reload" },
    { "S", "+back" },
    { "T", "chatmodepublic" },
    { "W", "+forward" },
    { "Y", "chatmodeteam" },
    { "CTRL", "toggleprone" },
    { "SHIFT", "+breath_sprint" },
    { "F1", "vote yes" },
    { "F2", "vote no" },
    { "MOUSE1", "+attack" },
    { "MOUSE2", "+toggleads_throw" },
    { "MOUSE3", "+frag" },
    { "MWHEELUP", "weapnext" },
    { "MWHEELDOWN", "weapnext" }
};

static char g_commands[IW_KEY_COUNT][COMMAND_MAX] = {};
static char g_text[TEXT_MAX] = {};
static bool g_ready = false;
static bool g_changed = false;
static int g_wait = 0;
static int g_frames = 0;
static int g_quiet = 0;
static uintptr_t g_dvar = 0;

static bool printable(int key)
{
    return key >= PRINTABLE_FIRST && key <= PRINTABLE_LAST && key != KEY_QUOTE && key != KEY_SEMICOLON;
}

void iw_key_name(int key, char* out, size_t size)
{
    if (printable(key))
    {
        snprintf(out, size, "%c", (char)toupper(key));
        return;
    }

    const uintptr_t names = (uintptr_t)get_base_address() + g_iw->keyNames;

    for (int i = 0; i < KEY_NAMES_MAX; ++i)
    {
        const uintptr_t entry = names + (size_t)i * KEY_NAME_SIZE;

        if (!readable(entry, KEY_NAME_SIZE))
            break;

        const char* const name = *(const char* const*)entry;

        if (!name)
            break;

        if (*(const int32_t*)(entry + KEY_NAME_NUMBER) == key && readable((uintptr_t)name, 1))
        {
            snprintf(out, size, "%s", name);
            return;
        }
    }

    snprintf(out, size, "0x%02x", key);
}

int iw_key_from_name(const char* name)
{
    if (!name || !name[0])
        return -1;

    if (!name[1] && printable((unsigned char)name[0]))
        return tolower((unsigned char)name[0]);

    if (name[0] == '0' && (name[1] == 'x' || name[1] == 'X'))
    {
        const long value = strtol(name, nullptr, 16);

        return value > 0 && value < IW_KEY_COUNT ? (int)value : -1;
    }

    const uintptr_t names = (uintptr_t)get_base_address() + g_iw->keyNames;

    for (int i = 0; i < KEY_NAMES_MAX; ++i)
    {
        const uintptr_t entry = names + (size_t)i * KEY_NAME_SIZE;

        if (!readable(entry, KEY_NAME_SIZE))
            break;

        const char* const known = *(const char* const*)entry;

        if (!known)
            break;

        if (readable((uintptr_t)known, 1) && !strcasecmp(known, name))
        {
            const int32_t key = *(const int32_t*)(entry + KEY_NAME_NUMBER);

            return key > 0 && key < IW_KEY_COUNT ? key : -1;
        }
    }

    return -1;
}

static void set_command(int key, const char* command, size_t length)
{
    if (key <= 0 || key >= IW_KEY_COUNT)
        return;

    if (length >= COMMAND_MAX)
        length = COMMAND_MAX - 1;

    memcpy(g_commands[key], command, length);
    g_commands[key][length] = 0;
}

static void parse(const char* text)
{
    memset(g_commands, 0, sizeof(g_commands));

    while (text && *text)
    {
        while (*text == ENTRY_END || *text == ' ')
            ++text;

        const char* const end = strchr(text, ENTRY_END);
        const size_t length = end ? (size_t)(end - text) : strlen(text);
        const char* const space = (const char*)memchr(text, ' ', length);

        if (space && space > text)
        {
            char name[32];
            const size_t name_length = (size_t)(space - text) < sizeof(name) - 1 ? (size_t)(space - text) : sizeof(name) - 1;

            memcpy(name, text, name_length);
            name[name_length] = 0;

            const char* command = space + 1;

            while (*command == ' ' && command < text + length)
                ++command;

            if (command < text + length)
                set_command(iw_key_from_name(name), command, (size_t)(text + length - command));
        }

        text += length;
    }
}

static void load_defaults()
{
    memset(g_commands, 0, sizeof(g_commands));

    for (const default_bind_t& bind : DEFAULT_BINDS)
        set_command(iw_key_from_name(bind.key), bind.command, strlen(bind.command));
}

static bool fill_wheel()
{
    bool filled = false;

    for (const char* name : WHEEL_KEYS)
    {
        const int key = iw_key_from_name(name);

        if (key > 0 && key < IW_KEY_COUNT && !g_commands[key][0])
        {
            set_command(key, WHEEL_COMMAND, strlen(WHEEL_COMMAND));
            filled = true;
        }
    }

    return filled;
}

static void build(char* out, size_t size)
{
    size_t used = 0;

    out[0] = 0;

    for (int key = 1; key < IW_KEY_COUNT; ++key)
    {
        if (!g_commands[key][0])
            continue;

        char name[32];

        iw_key_name(key, name, sizeof(name));

        const int written = snprintf(out + used, size - used, "%s %s%c", name, g_commands[key], ENTRY_END);

        if (written < 0 || (size_t)written >= size - used)
        {
            out[used] = 0;
            printf("[kbm] too many keyboard and mouse binds to save, the last ones were left out\n");
            return;
        }

        used += (size_t)written;
    }
}

static void publish()
{
    build(g_text, sizeof(g_text));

    char line[LINE_MAX_LENGTH];

    snprintf(line, sizeof(line), "set %s \"%s\"\n", BINDS_DVAR, g_text);
    iw_cbuf_add(line);

    g_quiet = FRAMES_AFTER_PUBLISH;
    g_changed = true;
}

static bool read_dvar(char* out, size_t size)
{
    if (!g_dvar)
        g_dvar = iw_dvar_find(BINDS_DVAR);

    return g_dvar && iw_dvar_text(g_dvar, IW_DVAR_CURRENT, out, size);
}

void iw_keys_frame()
{
    char text[TEXT_MAX];

    if (!g_ready)
    {
        if (++g_wait < FRAMES_BEFORE_LOAD)
            return;

        g_ready = true;

        if (read_dvar(text, sizeof(text)) && text[0])
        {
            parse(text);

            if (fill_wheel())
            {
                publish();
                printf("[kbm] keyboard and mouse binds loaded from %s, the mouse wheel now switches weapons\n", IW_BINDS_FILE);
                return;
            }

            build(g_text, sizeof(g_text));
            printf("[kbm] keyboard and mouse binds loaded from %s\n", IW_BINDS_FILE);
            return;
        }

        load_defaults();
        publish();
        printf("[kbm] no saved keyboard and mouse binds, the PC defaults are used\n");
        return;
    }

    if (g_quiet > 0)
    {
        --g_quiet;
        return;
    }

    if (++g_frames < FRAMES_BETWEEN_POLLS)
        return;

    g_frames = 0;

    if (!read_dvar(text, sizeof(text)) || !strcmp(text, g_text))
        return;

    if (!text[0])
    {
        load_defaults();
        publish();
        printf("[kbm] keyboard and mouse binds restored to the PC defaults\n");
        return;
    }

    parse(text);
    build(g_text, sizeof(g_text));
    g_changed = true;
}

bool iw_keys_ready()
{
    return g_ready;
}

const char* iw_keys_text()
{
    return g_ready ? g_text : nullptr;
}

const char* iw_keys_command(int key)
{
    if (!g_ready || key <= 0 || key >= IW_KEY_COUNT || !g_commands[key][0])
        return nullptr;

    return g_commands[key];
}

void iw_keys_bind(int key, const char* command)
{
    if (key <= 0 || key >= IW_KEY_COUNT || !command || !command[0])
        return;

    int bound = 0;

    for (int other = 1; other < IW_KEY_COUNT; ++other)
        bound += other != key && !strcasecmp(g_commands[other], command);

    if (bound >= BINDS_PER_COMMAND)
    {
        for (int other = 1; other < IW_KEY_COUNT; ++other)
        {
            if (!strcasecmp(g_commands[other], command))
                g_commands[other][0] = 0;
        }
    }

    set_command(key, command, strlen(command));
    publish();
}

bool iw_keys_changed()
{
    const bool changed = g_changed;

    g_changed = false;

    return changed;
}
