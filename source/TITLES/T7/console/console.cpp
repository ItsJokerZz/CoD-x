#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"
#include "SHARED/console/answers.hpp"
#include "TITLES/T7/console/colors.hpp"
#include "TITLES/T7/console/dvars.hpp"
#include "TITLES/T7/console/commands/commands.hpp"

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr int DRAIN_BUDGET = 8;
static constexpr int CONFIG_WAIT_TICKS = 1200;
static constexpr size_t CONFIG_PATH = 256;

static cbuf_add_text_t g_add_text = nullptr;
static bool g_config_loaded = false;
static bool g_config_applied = false;
static int g_config_waits = 0;

bool t7_console_ready()
{
    const uintptr_t buffer = game_offset(t7_addr::console::cmd_textArray);

    return g_add_text && readable(buffer, 16) && *(const uint64_t*)buffer != 0 && *(const int32_t*)(buffer + 8) > 0;
}

void t7_console_frame()
{
    console_service();
    t7_console_colors_frame();
    edit_frame();
    console_answer_frame(t7_game_command_exists);
}

static int target_client()
{
    const int player = console_player();

    if (player <= 0)
        return 0;

    const uintptr_t clients = (uintptr_t)get_base_address() + t7_addr::client::maxLocalClients;

    if (readable(clients, sizeof(int32_t)) && player < *(const int32_t*)clients)
        return player;

    log_info("console", "Player %d is not in a game yet, the command runs for player 1.", player + 1);

    return 0;
}

static void send(const char* command)
{
    const std::string text = std::string(command) + "\n";

    if (text.size() > CONSOLE_LINE_MAX)
    {
        log_warning("commands", "the game cannot run a command longer than %u characters", (unsigned)(CONSOLE_LINE_MAX - 1));
        return;
    }

    if (g_add_text)
        g_add_text(target_client(), text.c_str());
}

static void adopt_setting(const char* command)
{
    console_args_t args;

    if (!console_tokenize(command, &args) || args.argc < 2)
        return;

    const char* const verb = args.argv[0];
    int target = console_set_target(args);

    if (!target && (str_equals_nocase(verb, "reset") || str_equals_nocase(verb, "toggle") || str_equals_nocase(verb, "togglep")))
        target = 1;

    t7_graphics_adopt(console_arg(args, target));
    t7_cmd::note_typed_dvar(console_arg(args, target));
}

static void run_command(const char* command, void*)
{
    if (t7_commands_run(command))
        return;

    if (t7_cmd::cheat_refused(command))
        return;

    console_answer_queue(command);
    send(command);
    adopt_setting(command);
}

static void execute(const char* line)
{
    console_split(line, run_command, nullptr);
}

bool t7_console_install()
{
    g_add_text = (cbuf_add_text_t)game_offset(t7_addr::console::Cbuf_AddText);
    g_config_loaded = false;
    g_config_applied = false;
    g_config_waits = 0;
    console_set_executor(execute);
    t7_console_dvars_install();
    t7_commands_register();

    return true;
}

void t7_console_tick()
{
    if (!t7_console_ready())
        return;

    if (!g_config_loaded)
    {
        char path[CONFIG_PATH];
        const bool known = t7_user_config(path, sizeof(path));

        if (known || ++g_config_waits >= CONFIG_WAIT_TICKS)
        {
            g_config_loaded = true;

            if (known)
                console_config_use(path);

            console_config_run();
        }
    }

    if (console_pending())
        console_drain(DRAIN_BUDGET);
    else
        g_config_applied = g_config_loaded;
}

bool t7_console_config_applied()
{
    return g_config_applied;
}

bool t7_console_config_loaded()
{
    return g_config_loaded;
}

void t7_console_remove()
{
    console_set_executor(nullptr);
    t7_console_dvars_remove();
    g_add_text = nullptr;
}
