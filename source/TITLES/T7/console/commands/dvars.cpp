#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr const char* SET_COMMANDS[] = { "sets", "setu" };

static bool echo_command(const console_args_t&, const char* text)
{
    log_console(text);
    return true;
}

static bool set_command(const console_args_t& args, const char* text)
{
    if (args.argc < 3)
    {
        log_error(args.argv[0], "usage: %s <variable> <value>", args.argv[0]);
        return true;
    }

    const char* value = text + strlen(args.argv[1]);

    while (is_whitespace(*value))
        ++value;

    t7_dvar_set(args.argv[1], value);
    return true;
}

static void vstr_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        log_error("vstr", "usage: vstr <variablename>");
        return;
    }

    const uintptr_t dvar = t7_dvar_find(args.argv[1]);

    if (!dvar)
    {
        log_error("vstr", "%s doesn't exist", args.argv[1]);
        return;
    }

    const char* const text = t7_dvar_text(args.argv[1]);

    if (!text)
        log_error("vstr", "%s is not a string-based dvar", args.argv[1]);
    else if (text[0])
        console_push_quiet(text);
}

static void run_dump(const char* command, const console_args_t& args)
{
    char line[CONSOLE_INSPECT_NAME];

    snprintf(line, sizeof(line), "%s %s", command, console_arg(args, 1));
    console_push_quiet(line);
}

static void dvarlist_command(const console_args_t& args)
{
    run_dump("dvarDump", args);
}

static void cmdlist_command(const console_args_t& args)
{
    run_dump("commandDump", args);
}

void t7_dvars_commands_register()
{
    t7_command_line("echo", echo_command);

    for (const char* const name : SET_COMMANDS)
        t7_command_line(name, set_command);

    t7_command("vstr", vstr_command);
    t7_command("dvarlist", dvarlist_command);
    t7_command("cmdlist", cmdlist_command);
    t7_command_game("vstr");
}
