#include "TITLES/IW6/includes.hpp"
#include "SHARED/gsc/Titles.h"
#include "TITLES/IW6/gsc/Console.h"

bool iw6_gsc_names_build(NameSet* out);

static constexpr int OPCODE_BASE = 0x1D;
static constexpr uint32_t TOKEN_STRINGS = 38305;
static constexpr int OFFSET_SHIFT = 10;
static NameSet g_names;

static bool register_tables()
{
    if (!g_names.tokens.rows && !iw6_gsc_names_build(&g_names))
        return false;

    GscTitle title;

    title.title = Codename::IW6;
    title.platform = PS4;
    title.mode = Mode::MP;
    title.rows = Ops::Console;
    title.rowCount = sizeof(Ops::Console) / sizeof(Ops::Console[0]);
    title.base = OPCODE_BASE;
    title.names = &g_names;
    title.iw.known = true;
    title.iw.wideStrings = true;
    title.iw.shift = OFFSET_SHIFT;
    title.iw.strings = TOKEN_STRINGS;

    return GscRegisterTitle(title);
}

bool iw6_gsc_install()
{
    if (!register_tables())
    {
        printf("[gsc] the IW6 PS4 script tables were not registered\n");
        return false;
    }

    printf("[gsc] engine ready\n");
    return iw6_gsc_loader_install();
}
