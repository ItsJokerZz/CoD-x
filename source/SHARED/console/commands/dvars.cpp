#include "includes.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/commands/dvars.hpp"

static void vstr_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        log_info("vstr", "usage: vstr <variablename>");
        return;
    }

    const uintptr_t dvar = iw_dvar_find(console_arg(args, 1));

    if (!dvar)
    {
        log_info("vstr", "%s doesn't exist", console_arg(args, 1));
        return;
    }

    const int8_t type = *(const int8_t*)(dvar + iw_dvar_type_at());

    if (type != IW_DVAR_STRING && type != IW_DVAR_ENUM)
    {
        log_info("vstr", "%s is not a string-based dvar", console_arg(args, 1));
        return;
    }

    char value[1024];

    if (iw_dvar_text(dvar, IW_DVAR_CURRENT, value, sizeof(value)) && value[0])
        console_push(value);
}

static void echo_command(const console_args_t& args)
{
    char text[LINES_LEN];

    log_console(args.argc > 1 && console_join(args, 1, text, sizeof(text)) ? text : "");
}

static void run_dump(const char* command, const console_args_t& args)
{
    char line[LINES_LEN];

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

void iw_dvar_commands_register()
{
    console_command("echo", echo_command);
    console_command("dvarlist", dvarlist_command);
    console_command("cmdlist", cmdlist_command);
    console_command("vstr", vstr_command);
}
