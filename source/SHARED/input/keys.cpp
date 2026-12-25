#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/input/keys.hpp"
#include <vector>

static constexpr size_t KEY_NAME_SIZE = 16;
static constexpr size_t KEY_NAME_NUMBER = 8;
static constexpr int KEY_NAMES_MAX = 512;
static constexpr int PRINTABLE_FIRST = 33;
static constexpr int PRINTABLE_LAST = 126;
static constexpr int KEY_QUOTE = 34;
static constexpr int KEY_SEMICOLON = 59;
static constexpr size_t PART_MAX = 1000;
static constexpr size_t DVAR_TEXT_MAX = 4096;
static constexpr size_t DVAR_NAME_MAX = 32;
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

using parts_t = std::vector<std::string>;

static const char* g_commands[IW_KEY_COUNT] = {};
static parts_t* g_parts = nullptr;
static parts_t* g_seen = nullptr;
static int g_dvars = 0;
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

bool iw_key_is_pad(int key)
{
    return (key >= 1 && key <= 6) || (key >= 14 && key <= 25) || (key >= 28 && key <= 31);
}

void iw_keys_dvar(int part, char* out, size_t size)
{
    if (part)
        snprintf(out, size, "%s%d", BINDS_DVAR, part + 1);
    else
        snprintf(out, size, "%s", BINDS_DVAR);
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

    g_commands[key] = length ? text_keep(command, length) : nullptr;
}

static void parse_part(const char* text)
{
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

static void parse(const parts_t& parts)
{
    memset(g_commands, 0, sizeof(g_commands));

    for (const std::string& part : parts)
        parse_part(part.c_str());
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

        if (key > 0 && key < IW_KEY_COUNT && !g_commands[key])
        {
            set_command(key, WHEEL_COMMAND, strlen(WHEEL_COMMAND));
            filled = true;
        }
    }

    return filled;
}

static void build(parts_t& parts)
{
    parts.clear();

    for (int key = 1; key < IW_KEY_COUNT; ++key)
    {
        if (!g_commands[key])
            continue;

        char name[32];

        iw_key_name(key, name, sizeof(name));

        const std::string entry = std::string(name) + " " + g_commands[key] + ENTRY_END;

        if (parts.empty() || parts.back().size() + entry.size() > PART_MAX)
            parts.emplace_back();

        parts.back() += entry;
    }
}

static void publish()
{
    build(*g_parts);

    const int count = (int)g_parts->size();
    const int last = g_dvars > count ? g_dvars : count + 1;

    for (int part = 0; part < last; ++part)
    {
        char name[DVAR_NAME_MAX];

        iw_keys_dvar(part, name, sizeof(name));
        iw_cbuf_add((std::string("set ") + name + " \"" + (part < count ? (*g_parts)[(size_t)part] : std::string()) + "\"\n").c_str());
    }

    *g_seen = *g_parts;
    g_dvars = last;
    g_quiet = FRAMES_AFTER_PUBLISH;
    g_changed = true;
}

static bool read_dvars(parts_t& parts)
{
    if (!g_dvar)
        g_dvar = iw_dvar_find(BINDS_DVAR);

    if (!g_dvar)
        return false;

    char text[DVAR_TEXT_MAX];
    uintptr_t dvar = g_dvar;

    while (dvar && iw_dvar_text(dvar, IW_DVAR_CURRENT, text, sizeof(text)) && text[0])
    {
        char name[DVAR_NAME_MAX];

        parts.emplace_back(text);
        iw_keys_dvar((int)parts.size(), name, sizeof(name));
        dvar = iw_dvar_find(name);
    }

    if (g_dvars < (int)parts.size())
        g_dvars = (int)parts.size();

    return true;
}

void iw_keys_frame()
{
    if (console_pending())
        return;

    parts_t parts;

    if (!g_ready)
    {
        if (++g_wait < FRAMES_BEFORE_LOAD)
            return;

        g_parts = new parts_t;
        g_seen = new parts_t;
        g_ready = true;

        if (read_dvars(parts) && !parts.empty())
        {
            parse(parts);

            if (fill_wheel())
            {
                publish();
                return;
            }

            build(*g_parts);
            *g_seen = parts;
            return;
        }

        load_defaults();
        publish();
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

    if (!read_dvars(parts) || parts == *g_seen)
        return;

    if (parts.empty())
    {
        load_defaults();
        publish();
        log_info("kbm", "keyboard and mouse binds restored to the PC defaults");
        return;
    }

    parse(parts);
    build(*g_parts);
    *g_seen = parts;
    g_changed = true;
}

bool iw_keys_ready()
{
    return g_ready;
}

int iw_keys_parts()
{
    return g_ready ? (int)g_parts->size() : 0;
}

const char* iw_keys_part(int part)
{
    return (*g_parts)[(size_t)part].c_str();
}

const char* iw_keys_command(int key)
{
    if (!g_ready || key <= 0 || key >= IW_KEY_COUNT)
        return nullptr;

    return g_commands[key];
}

void iw_keys_bind(int key, const char* command)
{
    if (key <= 0 || key >= IW_KEY_COUNT || !command || !command[0])
        return;

    int bound = 0;

    for (int other = 1; other < IW_KEY_COUNT; ++other)
        bound += other != key && g_commands[other] && !strcasecmp(g_commands[other], command);

    if (bound >= BINDS_PER_COMMAND)
    {
        for (int other = 1; other < IW_KEY_COUNT; ++other)
        {
            if (g_commands[other] && !strcasecmp(g_commands[other], command))
                g_commands[other] = nullptr;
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
