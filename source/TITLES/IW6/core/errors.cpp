#include "TITLES/IW6/includes.hpp"

using com_error_t = void (*)(int code, const char* format, ...);
using sys_error_t = void (*)(const char* format, ...);
using add_text_t = void (*)(int client, const char* text);

static constexpr size_t ERROR_TEXT = 1024;
static constexpr size_t CBUF_TEXT = 200;
static constexpr int FRAMES_BETWEEN_STATES = 10;

struct state_dvar_t
{
    const char* name;
    int         seen;
};

static state_dvar_t g_states[] = {
    { "cl_ingame", -1 },
    { "sv_running", -1 },
    { "xblive_privatematch", -1 },
    { "onlinegame", -1 },
};

static void* Com_Error_s = nullptr;
static void* Sys_Error_s = nullptr;
static void* Cbuf_AddText_s = nullptr;

static char g_last_cbuf[CBUF_TEXT] = {};
static int32_t g_connection = -1;
static int g_repeats = 0;
static int g_frames = 0;

static void Com_Error_d(int code, const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    printf("[game] Com_Error code %d: %s (from +0x%llX)\n", code, text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
    ((com_error_t)Com_Error_s)(code, "%s", text);
}

static void Sys_Error_d(const char* format, ...)
{
    char text[ERROR_TEXT];
    va_list args;

    va_start(args, format);
    vsnprintf(text, sizeof(text), format ? format : "", args);
    va_end(args);

    printf("[game] Sys_Error: %s (from +0x%llX)\n", text, (unsigned long long)((uintptr_t)__builtin_return_address(0) - (uintptr_t)get_base_address()));
    ((sys_error_t)Sys_Error_s)("%s", text);
}

static void Cbuf_AddText_d(int client, const char* text)
{
    if (text && text[0] && strncmp(text, "set codx_", 9) && strncmp(text, "set iw6_sl_", 11))
    {
        char line[CBUF_TEXT];
        size_t used = 0;

        for (const char* at = text; *at && used + 1 < sizeof(line); ++at)
            line[used++] = (*at == '\n' || *at == '\r') ? ' ' : *at;

        while (used && line[used - 1] == ' ')
            --used;

        line[used] = 0;

        if (!used)
            ;
        else if (!strcmp(line, g_last_cbuf))
            ++g_repeats;
        else
        {
            if (g_repeats)
                printf("[game] cbuf: (last line repeated %d more times)\n", g_repeats);

            g_repeats = 0;
            str_copy(g_last_cbuf, sizeof(g_last_cbuf), line);
            printf("[game] cbuf %d: %s\n", client, line);
        }
    }

    ((add_text_t)Cbuf_AddText_s)(client, text);
}

void iw6_errors_frame()
{
    const int32_t connection = *(const int32_t*)((uintptr_t)get_base_address() + iw6_addr::client::connectionStatus);

    if (connection != g_connection)
    {
        printf("[game] client connection status %d -> %d\n", g_connection, connection);
        g_connection = connection;
    }

    if (++g_frames % FRAMES_BETWEEN_STATES || !iw6_console_ready())
        return;

    for (state_dvar_t& state : g_states)
    {
        if (!iw6_dvar_find(state.name))
            continue;

        const int now = iw6_dvar_on(state.name, false) ? 1 : 0;

        if (now == state.seen)
            continue;

        if (state.seen >= 0)
            printf("[game] %s is %d\n", state.name, now);

        state.seen = now;
    }
}

bool iw6_errors_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    const bool com = HOOK(Com_Error, base + iw6_addr::console::Com_Error);
    const bool sys = HOOK(Sys_Error, base + iw6_addr::console::Sys_Error);
    const bool cbuf = HOOK(Cbuf_AddText, base + iw6_addr::console::Cbuf_AddText);

    printf("[game] logging: Com_Error %s, Sys_Error %s, Cbuf lines %s, cl_ingame/sv_running/xblive_privatematch/onlinegame changes on\n",
           com ? "on" : "FAILED", sys ? "on" : "FAILED", cbuf ? "on" : "FAILED");

    return com && sys && cbuf;
}
