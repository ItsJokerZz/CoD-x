#include "includes.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/commands/dvars.hpp"

static void vstr_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        console_error("vstr", "usage: vstr <variablename>");
        return;
    }

    const uintptr_t dvar = iw_dvar_find(console_arg(args, 1));

    if (!dvar)
    {
        console_error("vstr", "%s doesn't exist", console_arg(args, 1));
        return;
    }

    const int8_t type = *(const int8_t*)(dvar + iw_dvar_type_at());

    if (type != IW_DVAR_STRING && type != IW_DVAR_ENUM)
    {
        console_error("vstr", "%s is not a string-based dvar", console_arg(args, 1));
        return;
    }

    char value[1024];

    if (iw_dvar_text(dvar, IW_DVAR_CURRENT, value, sizeof(value)) && value[0])
        console_push(value);
}

void iw_dvar_commands_register()
{
    console_command("vstr", vstr_command);
}
