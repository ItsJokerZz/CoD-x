#include "includes.hpp"
#include "SHARED/console/commands/log.hpp"

static constexpr char STRICT_NAME[] = "codx_log_strict";

struct dump_t
{
    bool        commands;
    const char* filter;
    int         count;
};

static bool strict_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", log_strict_enabled() ? 1 : 0) > 0;
}

static void strict_command(const console_args_t& args)
{
    log_set_strict(parse_bool_or(console_arg(args, 1), !log_strict_enabled()));
    log_info("log", "%s is \"%d\"", STRICT_NAME, log_strict_enabled() ? 1 : 0);
}

static void dump_entry(const char* name, bool command, void* user)
{
    dump_t* const dump = (dump_t*)user;

    if (command != dump->commands || (dump->filter[0] && !str_contains_nocase(name, dump->filter)))
        return;

    static console_detail_t detail;
    char line[LINES_LEN];

    ++dump->count;

    if (command)
        str_copy(line, sizeof(line), name);
    else
        snprintf(line, sizeof(line), "%s \"%s\"", name, console_describe(name, &detail) ? detail.value : "");

    log_console(line);
}

static void run_dump(const console_args_t& args, bool commands)
{
    dump_t dump = { commands, console_arg(args, 1), 0 };
    char line[LINES_LEN];

    log_console(commands ? "================================ COMMAND DUMP =====================================" : "================================ DVAR DUMP ========================================");
    console_enumerate(dump_entry, &dump);
    snprintf(line, sizeof(line), "%d %s", dump.count, commands ? "commands" : "dvars");
    log_console(line);
    log_console(commands ? "================================ END COMMAND DUMP =================================" : "================================ END DVAR DUMP ====================================");
}

static void dvar_dump_command(const console_args_t& args)
{
    run_dump(args, false);
}

static void command_dump_command(const console_args_t& args)
{
    run_dump(args, true);
}

void log_commands_register()
{
    console_command_value(STRICT_NAME, strict_command, strict_value, "0");
    console_command("dvarDump", dvar_dump_command);
    console_command("commandDump", command_dump_command);
}
