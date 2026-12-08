#include "TITLES/IW6/includes.hpp"

using cbuf_add_text_t = void (*)(int client, const char* text);

static constexpr int DRAIN_BUDGET = 8;
static constexpr int ASK_SLOTS = 4;
static constexpr size_t BUFFER_FIELDS = 16;

static cbuf_add_text_t g_add_text = nullptr;
static bool g_config_loaded = false;
static int g_config_waits = 0;
static constexpr int CONFIG_WAIT_TICKS = 1200;
static volatile int g_ask_lock = 0;
static char g_asks[ASK_SLOTS][CONSOLE_INSPECT_NAME];
static volatile int g_ask_count = 0;

bool iw6_console_ready()
{
    const uintptr_t slot = (uintptr_t)get_base_address() + iw6_addr::console::cmd_textArray;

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

    if (!iw6_dvar_find(name))
        target->each(name, true, target->user);
}

static void enumerate(console_entry_t each, void* user)
{
    enumerate_t target = { each, user };

    iw6_dvar_each(enumerate_dvar, &target);
    iw6_command_each(enumerate_command, &target);
}

static bool describe(const char* name, console_detail_t* out)
{
    return iw6_console_ready() && iw6_dvar_describe(name, out);
}

static bool inspect(const char* name, char* out, size_t size)
{
    return iw6_console_ready() && iw6_dvar_text(iw6_dvar_find(name), IW6_DVAR_CURRENT, out, size);
}

static void answer(const char* command)
{
    const char* const name = command[0] == '/' ? command + 1 : command;

    if (!name[0] || strchr(name, ' ') || strlen(name) >= CONSOLE_INSPECT_NAME)
        return;

    spin_lock(&g_ask_lock);

    if (g_ask_count < ASK_SLOTS)
    {
        str_copy(g_asks[g_ask_count], CONSOLE_INSPECT_NAME, name);
        g_ask_count = g_ask_count + 1;
    }

    spin_unlock(&g_ask_lock);
}

static void send(const char* command)
{
    char text[CONSOLE_LINE_MAX + 2];
    const int length = snprintf(text, sizeof(text), "%s\n", command);

    if (g_add_text && length > 0 && (size_t)length < sizeof(text))
        g_add_text(console_player(), text);
}

static void run_command(const char* command, void*)
{
    if (iw6_cheat_refused(command))
        return;

    answer(command);
    send(command);
}

static void execute(const char* line)
{
    console_split(line, run_command, nullptr);
}

static void answer_frame()
{
    while (g_ask_count)
    {
        char name[CONSOLE_INSPECT_NAME];
        char value[CONSOLE_INSPECT_VALUE];
        char text[CONSOLE_INSPECT_VALUE + CONSOLE_INSPECT_NAME + 16];

        spin_lock(&g_ask_lock);

        const bool any = g_ask_count > 0;

        if (any)
        {
            str_copy(name, sizeof(name), g_asks[0]);

            for (int i = 1; i < g_ask_count; ++i)
                memcpy(g_asks[i - 1], g_asks[i], CONSOLE_INSPECT_NAME);

            g_ask_count = g_ask_count - 1;
        }

        spin_unlock(&g_ask_lock);

        if (!any)
            break;

        if (!iw6_command_exists(name) && inspect(name, value, sizeof(value)))
        {
            snprintf(text, sizeof(text), "%s is \"%s\"", name, value);
            log_ring_add(LOG_KIND_CONSOLE, text);
        }
    }
}

void iw6_console_frame()
{
    console_service();
    edit_frame();
    answer_frame();
}

static void vstr_command(const console_args_t& args)
{
    if (args.argc != 2)
    {
        console_error("vstr", "usage: vstr <variablename>");
        return;
    }

    const uintptr_t dvar = iw6_dvar_find(console_arg(args, 1));

    if (!dvar)
    {
        console_error("vstr", "%s doesn't exist", console_arg(args, 1));
        return;
    }

    const int8_t type = *(const int8_t*)(dvar + IW6_DVAR_TYPE);

    if (type != IW6_DVAR_STRING && type != IW6_DVAR_ENUM)
    {
        console_error("vstr", "%s is not a string-based dvar", console_arg(args, 1));
        return;
    }

    char value[1024];

    if (iw6_dvar_text(dvar, IW6_DVAR_CURRENT, value, sizeof(value)) && value[0])
        console_push(value);
}

bool iw6_console_install()
{
    g_add_text = (cbuf_add_text_t)((uintptr_t)get_base_address() + iw6_addr::console::Cbuf_AddText);
    g_config_loaded = false;
    console_set_executor(execute);
    system_commands_register();
    console_command("vstr", vstr_command);
    console_set_inspector(inspect);
    console_set_enumerator(enumerate);
    console_set_describer(describe);

    printf("[console] commands go to the game's Cbuf_AddText; dvars and commands come from the game's own tables\n");

    return true;
}

void iw6_console_tick()
{
    if (!iw6_console_ready())
        return;

    if (!g_config_loaded && iw6_unlock_ready() && iw6_name_ready() && iw6_server_ready())
    {
        char path[256];
        const bool known = iw6_user_config(path, sizeof(path));

        if (known || ++g_config_waits >= CONFIG_WAIT_TICKS)
        {
            g_config_loaded = true;

            iw6_graphics_prepare();

            if (known)
                console_config_use(path);

            printf("[config] the command buffer is ready, config from %s\n", known ? path : "the title folder");
            console_config_run(nullptr);
            iw6_graphics_load();
            iw6_binds_load();
            boot_mark("config queued");
        }
    }

    if (console_pending())
        console_drain(DRAIN_BUDGET);
}

void iw6_console_remove()
{
    console_set_executor(nullptr);
    console_set_inspector(nullptr);
    console_set_enumerator(nullptr);
    console_set_describer(nullptr);
    g_add_text = nullptr;
}
