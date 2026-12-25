#include "includes.hpp"
#include "SHARED/console/answers.hpp"

static constexpr int ASK_SLOTS = 4;

static volatile int g_ask_lock = 0;
static volatile int g_ask_count = 0;
static char g_asks[ASK_SLOTS][CONSOLE_INSPECT_NAME];

void console_answer_queue(const char* command)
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

static bool take_ask(char* name, size_t size)
{
    spin_lock(&g_ask_lock);

    const bool any = g_ask_count > 0;

    if (any)
    {
        str_copy(name, size, g_asks[0]);

        for (int i = 1; i < g_ask_count; ++i)
            memcpy(g_asks[i - 1], g_asks[i], CONSOLE_INSPECT_NAME);

        g_ask_count = g_ask_count - 1;
    }

    spin_unlock(&g_ask_lock);

    return any;
}

static void show_domain(char* text)
{
    char line[LINES_LEN];

    for (char* next = nullptr; text && *text; text = next)
    {
        char* const end = strchr(text, '\n');

        next = end ? end + 1 : nullptr;

        if (end)
            *end = 0;

        snprintf(line, sizeof(line), "   %s", text);
        log_console(line);
    }
}

void console_answer_frame(console_known_t is_command)
{
    static console_detail_t detail;
    char name[CONSOLE_INSPECT_NAME];

    while (g_ask_count && take_ask(name, sizeof(name)))
    {
        if (is_command(name))
            continue;

        if (!console_describe(name, &detail))
        {
            output_unknown_command(name);
            continue;
        }

        char line[LINES_LEN];

        snprintf(line, sizeof(line), "\"%s\" is: \"%s^7\" default: \"%s^7\"", name, detail.value, detail.reset);
        log_console(line);

        if (detail.has_latched)
        {
            snprintf(line, sizeof(line), "latched: \"%s^7\"", detail.latched);
            log_console(line);
        }

        show_domain(detail.domain);
    }
}
