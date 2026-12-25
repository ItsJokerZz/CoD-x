#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr int COMMANDS_MAX = 64;
static constexpr int GAME_COMMANDS_MAX = 32;
static constexpr size_t GAME_ENTRY_SIZE = 0x28;
static constexpr size_t GAME_ENTRY_NEXT = 0;
static constexpr size_t GAME_ENTRY_NAME = 8;
static constexpr size_t GAME_ENTRY_FUNCTION = 0x20;
static constexpr size_t GAME_LINE_SIZE = 512;

struct registered_t
{
    const char*       name;
    console_handler_t handler;
    t7_line_t         line;
    bool              dvar;
};

static registered_t g_commands[COMMANDS_MAX] = {};
static int g_command_count = 0;
static const char* g_game_names[GAME_COMMANDS_MAX] = {};
static int g_game_name_count = 0;
static uint8_t g_game_entries[GAME_COMMANDS_MAX][GAME_ENTRY_SIZE] = {};
static int g_game_added = 0;

static void add_command(const char* name, console_handler_t handler, t7_line_t line, bool dvar)
{
    if (g_command_count < COMMANDS_MAX)
        g_commands[g_command_count++] = { name, handler, line, dvar };
    else
        log_error("commands", "%s could not be added, the command table is full.", name);
}

static const registered_t* find_command(const char* name)
{
    for (int i = 0; i < g_command_count; ++i)
        if (!strcasecmp(g_commands[i].name, name))
            return &g_commands[i];

    return nullptr;
}

void t7_command(const char* name, console_handler_t handler)
{
    add_command(name, handler, nullptr, false);
    console_command(name, handler);
}

void t7_command_hidden(const char* name, console_handler_t handler)
{
    add_command(name, handler, nullptr, false);
    console_command_hidden(name, handler);
}

void t7_command_line(const char* name, t7_line_t handler)
{
    add_command(name, nullptr, handler, false);
}

void t7_command_dvar(const char* name, t7_line_t handler)
{
    add_command(name, nullptr, handler, true);
}

void t7_command_game(const char* name)
{
    if (g_game_name_count < GAME_COMMANDS_MAX)
        g_game_names[g_game_name_count++] = name;
    else
        log_error("commands", "%s can't be bound to a key, the game's command table is full.", name);
}

void t7_command_lines(void (*each)(const char* name, void* user), void* user)
{
    for (int i = 0; i < g_command_count; ++i)
        if (g_commands[i].line && !g_commands[i].dvar)
            each(g_commands[i].name, user);
}

static const char* skip_spaces(const char* text)
{
    while (is_whitespace(*text))
        ++text;

    return text;
}

bool t7_commands_run(const char* line)
{
    line = skip_spaces(line);

    if (line[0] == '/' && line[1] != '/')
        ++line;

    console_args_t args;
    const bool tokens = console_tokenize(line, &args);

    if (!args.argc)
        return false;

    const int target = console_set_target(args);
    const registered_t* command = target ? find_command(args.argv[target]) : nullptr;

    if (command && command->dvar && command->line(args, ""))
        return true;

    command = find_command(args.argv[0]);

    if (!command)
        return false;

    if (command->line)
        return command->line(args, line[0] == '"' ? "" : skip_spaces(line + strlen(args.argv[0])));

    if (tokens)
        command->handler(args);

    return tokens;
}

bool t7_commands_run_as(const char* line, int player)
{
    const int previous = t7_cmd::g_command_player;

    t7_cmd::g_command_player = player >= 0 && player < LOCAL_PLAYERS ? player : 0;

    const bool handled = t7_commands_run(line);

    t7_cmd::g_command_player = previous;
    return handled;
}

static void run_game_command()
{
    t7_game_args_t args;

    if (!t7_game_args(&args))
        return;

    char line[GAME_LINE_SIZE] = {};
    size_t used = 0;

    for (int i = 0; i < args.count && used + 2 < sizeof(line); ++i)
    {
        const char* const value = args.values[i] ? args.values[i] : "";
        const bool quote = i && (!value[0] || strpbrk(value, " ;\t"));
        const int wrote = snprintf(line + used, sizeof(line) - used, quote ? " \"%s\"" : (i ? " %s" : "%s"), value);

        if (wrote < 0)
            break;

        used += (size_t)wrote;
    }

    const console_reply_t reply;

    t7_cmd::g_command_player = args.local >= 0 && args.local < LOCAL_PLAYERS ? args.local : 0;
    t7_commands_run(line);
    t7_cmd::g_command_player = -1;
}

static bool game_has(uintptr_t head, const char* name)
{
    for (uintptr_t entry = head; entry; entry = *(const uintptr_t*)(entry + GAME_ENTRY_NEXT))
    {
        const char* const text = *(const char* const*)(entry + GAME_ENTRY_NAME);

        if (text && !strcasecmp(text, name))
            return true;
    }

    return false;
}

void t7_commands_add_to_game()
{
    if (g_game_added >= g_game_name_count)
        return;

    uintptr_t* const head = (uintptr_t*)game_offset(t7_addr::console::cmd_functions);

    if (!*head)
        return;

    for (; g_game_added < g_game_name_count; ++g_game_added)
    {
        const char* const name = g_game_names[g_game_added];

        if (game_has(*head, name))
            continue;

        uint8_t* const entry = g_game_entries[g_game_added];

        *(uintptr_t*)(entry + GAME_ENTRY_NEXT) = *head;
        *(const char**)(entry + GAME_ENTRY_NAME) = name;
        *(void (**)())(entry + GAME_ENTRY_FUNCTION) = run_game_command;
        *head = (uintptr_t)entry;
    }
}
