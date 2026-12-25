#include "TITLES/T7/includes.hpp"

static constexpr char QUIT_DVAR[] = "codx_quit";
static constexpr char QUIT_IDLE[] = "0";
static constexpr int FRAMES_BETWEEN_POLLS = 15;

static int g_frames = 0;

void t7_quit_frame()
{
    if (++g_frames % FRAMES_BETWEEN_POLLS)
        return;

    const char* const text = t7_dvar_checked(t7_dvar_find(QUIT_DVAR));

    if (!text || !text[0] || !strcmp(text, QUIT_IDLE))
        return;

    t7_dvar_set(QUIT_DVAR, QUIT_IDLE);

    system_exit();
}
