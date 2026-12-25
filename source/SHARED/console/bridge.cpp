#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/server.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/answers.hpp"
#include "SHARED/console/binds.hpp"
#include "SHARED/game/name.hpp"
#include "SHARED/game/players.hpp"
#include "SHARED/game/users.hpp"

static constexpr int DRAIN_BUDGET = 8;
static constexpr size_t BUFFER_FIELDS = 16;
static constexpr size_t PATH_BUFFER = 256;
static constexpr int CONFIG_WAIT_TICKS = 1200;

static iw_cbuf_add_text_t g_add_text = nullptr;
static bool g_config_loaded = false;
static int g_config_waits = 0;

bool iw_console_ready()
{
    const uintptr_t slot = (uintptr_t)get_base_address() + g_iw->cmd_textArray;

    return g_add_text && readable(slot, BUFFER_FIELDS) && *(const uint64_t*)slot != 0 && *(const int32_t*)(slot + sizeof(uint64_t)) > 0;
}

struct enumerate_t
{
    console_entry_t each;
    void*           user;
};

static void enumerate_dvar(const char* name, void* user)
{
    const enumerate_t* const target = (const enumerate_t*)user;

    target->each(name, false, target->user);
}

static void enumerate_command(const char* name, void* user)
{
    const enumerate_t* const target = (const enumerate_t*)user;

    if (!iw_dvar_find(name))
        target->each(name, true, target->user);
}

static void enumerate(console_entry_t each, void* user)
{
    enumerate_t target = { each, user };

    iw_dvar_each(enumerate_dvar, &target);
    iw_command_each(enumerate_command, &target);
}

static bool describe(const char* name, console_detail_t* out)
{
    return iw_console_ready() && iw_dvar_describe(name, out);
}

static bool inspect(const char* name, char* out, size_t size)
{
    return iw_console_ready() && iw_dvar_text(iw_dvar_find(name), IW_DVAR_CURRENT, out, size);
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
        g_add_text(iw_console_player(), text.c_str());
}

static void run_command(const char* command, void*)
{
    if (iw_cheat_refused(command) || iw_name_typed(command))
        return;

    console_answer_queue(command);
    send(command);
}

static void execute(const char* line)
{
    console_split(line, run_command, nullptr);
}

void iw_console_frame()
{
    console_service();
    edit_frame();
    console_answer_frame(iw_command_exists);
}

bool iw_console_install()
{
    g_add_text = (iw_cbuf_add_text_t)((uintptr_t)get_base_address() + g_iw->Cbuf_AddText);
    g_config_loaded = false;
    console_set_executor(execute);
    console_set_inspector(inspect);
    console_set_enumerator(enumerate);
    console_set_describer(describe);
    input_set_player_resolver(iw_player_of_user);

    return true;
}

static void load_config()
{
    char path[PATH_BUFFER];
    const bool known = iw_user_config(path, sizeof(path));

    if (!known && ++g_config_waits < CONFIG_WAIT_TICKS)
        return;

    g_config_loaded = true;

    if (g_iw->graphics_prepare)
        g_iw->graphics_prepare();

    if (known)
        console_config_use(path);

    console_config_run();
    g_iw->graphics_load();
    iw_binds_load();
}

void iw_console_tick()
{
    if (!iw_console_ready())
        return;

    if (!g_config_loaded && iw_name_ready() && iw_server_ready() && g_iw->unlock_ready())
        load_config();

    if (console_pending())
        console_drain(DRAIN_BUDGET);
}

void iw_console_remove()
{
    console_set_executor(nullptr);
    console_set_inspector(nullptr);
    console_set_enumerator(nullptr);
    console_set_describer(nullptr);
    g_add_text = nullptr;
}
