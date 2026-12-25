#include "includes.hpp"
#include "SHARED/console/commands/dumpfile.hpp"

static constexpr char DUMP_FOLDER[] = "dump";
static constexpr size_t DUMP_PATH_SIZE = 512;
static constexpr size_t DUMP_CHUNK = 4 * 1024 * 1024;
static constexpr size_t DUMP_STACK = 64 * 1024;
static constexpr double BYTES_PER_MB = 1024.0 * 1024.0;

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

    const console_reply_t reply;

    if (in < 0)
        log_error("dumpfile", "%s can't be opened", g_dump_source);
    else if (out < 0)
        log_error("dumpfile", "%s can't be created", target);
    else if (!ok)
        log_error("dumpfile", "%s stopped partway at %.1f MB", g_dump_source, (double)total / BYTES_PER_MB);
    else
        log_info("dumpfile", "%s copied (%.1f MB) to %s", g_dump_source, (double)total / BYTES_PER_MB, target);

    g_dump_busy = false;
    return nullptr;
}

static void dumpfile_command(const console_args_t& args)
{
    const char* const path = console_arg(args, 1);

    if (!path[0])
    {
        log_info("dumpfile", "usage: dumpfile <path>, copies a file the game can read to /data/CoD-x/dump");
        return;
    }

    if (g_dump_busy)
    {
        log_warning("dumpfile", "a copy is still running");
        return;
    }

    snprintf(g_dump_source, sizeof(g_dump_source), "%s", path);
    g_dump_busy = true;

    ScePthread thread;

    if (!thread_start(&thread, dump_thread, "CoD-x dump", DUMP_STACK, true))
    {
        g_dump_busy = false;
        log_error("dumpfile", "the copy could not start");
        return;
    }

    log_info("dumpfile", "copying %s", path);
}

void dumpfile_command_register()
{
    console_command("dumpfile", dumpfile_command);
}
