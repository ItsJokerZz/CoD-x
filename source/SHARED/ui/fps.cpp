#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/ui/fps.hpp"

static constexpr char FPS_DVAR[] = "cg_drawFPS";
static constexpr int HISTORY = 32;
static constexpr uint32_t DVAR_SAVED = 0x1;
static constexpr uint64_t MICROSECONDS = 1000000ull;
static constexpr int32_t FPS_CHOICE_COUNT = 2;

static const char* FPS_CHOICES[] = { "Off", "On" };

static uintptr_t g_dvar = 0;
static uint64_t g_last = 0;
static uint64_t g_history[HISTORY] = {};
static int g_index = 0;
static int g_count = 0;

static void measure()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (g_last && now > g_last)
    {
        g_history[g_index] = now - g_last;
        g_index = (g_index + 1) % HISTORY;

        if (g_count < HISTORY)
            ++g_count;
    }

    g_last = now;
}

static bool find_dvar()
{
    const uintptr_t dvar = iw_dvar_find(FPS_DVAR);

    if (!dvar)
        return false;

    const bool choices = *(const int8_t*)(dvar + iw_dvar_type_at()) == IW_DVAR_ENUM;

    if (!choices && g_iw->dvar_hashed)
        return false;

    *(uint32_t*)(dvar + iw_dvar_flags_at()) |= DVAR_SAVED;

    if (choices)
    {
        *(int32_t*)(dvar + IW_DVAR_DOMAIN_COUNT) = FPS_CHOICE_COUNT;
        *(const char***)(dvar + IW_DVAR_DOMAIN_STRINGS) = FPS_CHOICES;
    }

    g_dvar = dvar;
    return true;
}

bool iw_fps_text(char* out, size_t size)
{
    measure();

    if (!g_dvar && !find_dvar())
        return false;

    for (const size_t slot : { IW_DVAR_CURRENT, IW_DVAR_LATCHED, IW_DVAR_RESET })
        if (*(const int32_t*)(g_dvar + slot) >= FPS_CHOICE_COUNT)
            *(int32_t*)(g_dvar + slot) = 1;

    if (!*(const int32_t*)(g_dvar + IW_DVAR_CURRENT) || !g_count)
        return false;

    uint64_t total = 0;

    for (int i = 0; i < g_count; ++i)
        total += g_history[i];

    if (!total)
        return false;

    snprintf(out, size, "%d", (int)((double)MICROSECONDS * g_count / (double)total + 0.5));
    return true;
}
