#include "TITLES/T7/includes.hpp"

struct forced_t
{
    const char* name;
    const char* value;
    bool        number;
    bool        blocked;
    int         attempts;
    int         works;
};

static constexpr int FRAMES_BETWEEN_CHECKS = 120;
static constexpr int ATTEMPTS_MAX = 8;

static forced_t g_forced[] = {
    { "ui_supportURL", "github.com/ItsJokerZz/CoD-x/issues", false, false, 0, -1 },
    { "cg_ScoresPing_Interval", "1", true, false, 0, -1 },
};

static int g_frames = 0;

static bool holds(uintptr_t dvar, const char* value)
{
    const char* text = t7_dvar_checked(dvar);

    return text && !strcmp(text, value);
}

static void apply(forced_t& entry, uintptr_t base, uintptr_t dvar, int method)
{
    volatile uint8_t* const allowed = (volatile uint8_t*)(base + t7_addr::console::dvarMainThreadWriteAllowed);
    const uint8_t before = *allowed;

    if (method == 0)
    {
        *allowed = 1;

        if (entry.number)
            t7_dvar_set_int(dvar, atoi(entry.value));
        else
            t7_dvar_set_string(dvar, entry.value);

        *allowed = before;
        return;
    }

    if (method == 1)
    {
        *allowed = 1;
        t7_dvar_set(entry.name, entry.value);
        *allowed = before;
        return;
    }

    char line[256];

    snprintf(line, sizeof(line), "%s \"%s\"", entry.name, entry.value);
    console_push(line);
}

static void force(forced_t& entry, uintptr_t base)
{
    if (entry.blocked)
        return;

    const uintptr_t dvar = t7_dvar_find(entry.name);

    if (!dvar || !readable(dvar, T7_DVAR_FLAGS + sizeof(uint32_t)))
        return;

    if (holds(dvar, entry.value))
    {
        if (entry.works < 0 && entry.attempts)
            entry.works = (entry.attempts - 1) % 3;

        return;
    }

    if (*(const uint32_t*)(dvar + T7_DVAR_FLAGS) & T7_DVAR_PROTECTED)
    {
        entry.blocked = true;
        return;
    }

    if (entry.works >= 0)
    {
        apply(entry, base, dvar, entry.works);
        return;
    }

    if (entry.attempts >= ATTEMPTS_MAX)
    {
        entry.blocked = true;
        log_warning("support", "%s could not be set to %s.", entry.name, entry.value);
        return;
    }

    apply(entry, base, dvar, entry.attempts % 3);
    ++entry.attempts;
}

void t7_support_frame()
{
    if (++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    const uintptr_t base = (uintptr_t)get_base_address();

    for (forced_t& entry : g_forced)
        force(entry, base);
}
