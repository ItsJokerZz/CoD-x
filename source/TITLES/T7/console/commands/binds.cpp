#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

static constexpr const char* BIND_COMMANDS[] = { "bind", "bind2", "unbind", "unbind2" };
static constexpr char KEYBOARD_COMPLETE[] = "ui_keyboard_complete";
static constexpr char KEYBOARD_CANCEL[] = "ui_keyboard_cancel";

static bool bind_command(const console_args_t& args, const char*)
{
    return t7_pad_binds_apply(args, t7_cmd::command_player());
}

static void keyboard_command(const console_args_t& args)
{
    t7_kbm_text_done(str_equals_nocase(args.argv[0], KEYBOARD_COMPLETE));
}

void t7_binds_commands_register()
{
    for (const char* const name : BIND_COMMANDS)
        t7_command_line(name, bind_command);

    t7_command_hidden(KEYBOARD_COMPLETE, keyboard_command);
    t7_command_hidden(KEYBOARD_CANCEL, keyboard_command);
    t7_command_game("bind2");
    t7_command_game("unbind2");
    t7_command_game(KEYBOARD_COMPLETE);
    t7_command_game(KEYBOARD_CANCEL);
}
