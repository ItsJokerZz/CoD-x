#include "includes.hpp"

static constexpr char EXIT_TARGET[] = "exit";

void system_exit()
{
    printf("[system] quit: closing the game\n");
    overlay_add_line("closing the game");

    sceSystemServiceLoadExec(EXIT_TARGET, nullptr);
}

static void exit_command(const console_args_t& args)
{
    (void)args;

    system_exit();
}

static constexpr char APP_FOLDER[] = "/app0/";
static constexpr size_t RESTART_PATH_SIZE = 128;
static module_table_t g_restart_modules;

static void vid_restart_command(const console_args_t&)
{
    modules_collect(&g_restart_modules);

    const module_range_t* const game = module_find(g_restart_modules, get_base_address());

    if (!game || !game->name[0])
    {
        printf("[system] vid_restart: the game's executable was not found\n");
        overlay_add_line("vid_restart: the game's executable was not found");
        return;
    }

    static char path[RESTART_PATH_SIZE];
    snprintf(path, sizeof(path), "%s%s", APP_FOLDER, game->name);

    printf("[system] vid_restart: starting %s again\n", path);
    overlay_add_line("restarting the game");

    sceSystemServiceLoadExec(path, nullptr);
}

static bool launch_mp_value(char* out, size_t size)
{
    return snprintf(out, size, "%d", launch_mp_enabled() ? 1 : 0) > 0;
}

static void launch_mp_command(const console_args_t& args)
{
    const char* value = console_arg(args, 1);

    if (!value[0])
    {
        console_reply("launch_mp", "launch_mp is %d, 1 starts multiplayer when single player loads", launch_mp_enabled() ? 1 : 0);
        return;
    }

    const bool enabled = atoi(value) != 0;

    if (enabled != launch_mp_enabled() && !launch_mp_set(enabled))
        printf("[system] launch_mp could not be saved to config.cfg\n");

    if (g_iw)
        iw_cbuf_add(enabled ? "set codx_launch_mp 1\n" : "set codx_launch_mp 0\n");
}

static void player_command(const console_args_t& args)
{
    const char* value = console_arg(args, 1);
    char text[64];
    int64_t number = 0;

    if (!value[0])
    {
        snprintf(text, sizeof(text), "the console is for player %d", console_player() + 1);
    }
    else if (!parse_int(value, 1, LOCAL_PLAYERS, &number))
    {
        snprintf(text, sizeof(text), "player takes a number from 1 to %d", LOCAL_PLAYERS);
    }
    else
    {
        console_set_player((int)number - 1);
        snprintf(text, sizeof(text), "the console is for player %d now", (int)number);
    }

    printf("[system] %s\n", text);
    overlay_add_line(text);
}

static constexpr char DUMP_FOLDER[] = "dump";
static constexpr size_t DUMP_PATH_SIZE = 512;
static constexpr size_t DUMP_CHUNK = 4 * 1024 * 1024;
static constexpr size_t DUMP_STACK = 64 * 1024;

static char g_dump_source[DUMP_PATH_SIZE];
static volatile bool g_dump_busy = false;

static void* dump_thread(void*)
{
    char folder[DUMP_PATH_SIZE];
    char target[DUMP_PATH_SIZE];
    const char* slash = strrchr(g_dump_source, '/');
    const char* leaf = slash ? slash + 1 : g_dump_source;

    data_path(folder, sizeof(folder), DUMP_FOLDER);
    sceKernelMkdir(folder, 0777);
    snprintf(target, sizeof(target), "%s/%s", folder, leaf);

    const int in = open(g_dump_source, O_RDONLY);
    const int out = in >= 0 ? open(target, O_WRONLY | O_CREAT | O_TRUNC, 0666) : -1;
    uint8_t* const buffer = out >= 0 ? (uint8_t*)codx_malloc(DUMP_CHUNK) : nullptr;
    uint64_t total = 0;
    bool ok = buffer != nullptr;

    while (ok)
    {
        const ssize_t got = read(in, buffer, DUMP_CHUNK);

        if (got <= 0)
        {
            ok = got == 0;
            break;
        }

        ok = write(out, buffer, (size_t)got) == got;
        total += (uint64_t)got;
    }

    codx_free(buffer);

    if (out >= 0)
        close(out);

    if (in >= 0)
        close(in);

    char text[DUMP_PATH_SIZE + 96];

    if (in < 0)
        snprintf(text, sizeof(text), "dumpfile: %s can't be opened", g_dump_source);
    else if (out < 0)
        snprintf(text, sizeof(text), "dumpfile: %s can't be created", target);
    else
        snprintf(text, sizeof(text), "dumpfile: %s %s (%.1f MB) to %s", g_dump_source, ok ? "copied" : "stopped partway", (double)total / (1024.0 * 1024.0), target);

    printf("[system] %s\n", text);
    overlay_add_line(text);
    g_dump_busy = false;
    return nullptr;
}

static void dumpfile_command(const console_args_t& args)
{
    const char* path = console_arg(args, 1);

    if (!path[0])
    {
        overlay_add_line("dumpfile <path>: copies a file the game can read to /data/CoD-x/dump");
        return;
    }

    if (g_dump_busy)
    {
        overlay_add_line("dumpfile: a copy is still running");
        return;
    }

    snprintf(g_dump_source, sizeof(g_dump_source), "%s", path);
    g_dump_busy = true;

    ScePthread thread;

    if (!thread_start(&thread, dump_thread, "CoD-x dump", DUMP_STACK, true))
    {
        g_dump_busy = false;
        overlay_add_line("dumpfile: the copy thread could not start");
        return;
    }

    char text[DUMP_PATH_SIZE + 32];

    snprintf(text, sizeof(text), "dumpfile: copying %s", path);
    printf("[system] %s\n", text);
    overlay_add_line(text);
}

static void clear_command(const console_args_t&)
{
    overlay_clear();
    edit_history_clear();
    log_ring_clear();
}

void system_commands_register()
{
    console_command("clear", clear_command);
    console_command("quit", exit_command);
    console_command("vid_restart", vid_restart_command);
    console_command("player", player_command);
    console_command_value("launch_mp", launch_mp_command, launch_mp_value, "0");
    console_command("dumpfile", dumpfile_command);
}
