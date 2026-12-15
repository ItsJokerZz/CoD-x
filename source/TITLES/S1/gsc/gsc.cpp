#include "TITLES/S1/includes.hpp"
#include "SHARED/gsc/Titles.h"
#include "TITLES/S1/gsc/Console.h"

bool s1_gsc_names_build(NameSet* out);

static constexpr int OPCODE_BASE = 0x1D;
static constexpr uint32_t TOKEN_STRINGS = 0xA7DC;
static constexpr int OFFSET_SHIFT = 10;
static NameSet g_names;

static bool register_tables()
{
    if (!g_names.tokens.rows && !s1_gsc_names_build(&g_names))
        return false;

    GscTitle title;

    title.title = Codename::S1;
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

static constexpr size_t VLOBBY_RUNNING = 1;
static constexpr size_t VLOBBY_LOADING = 2;

bool s1_scripts_blocked()
{
    const uint8_t* const vlobby = (const uint8_t*)((uintptr_t)get_base_address() + s1_addr::vlobby::vlobbyFlags);

    return vlobby[VLOBBY_LOADING] || vlobby[VLOBBY_RUNNING];
}

bool s1_gsc_install()
{
    if (!register_tables())
    {
        printf("[gsc] the AW PS4 script tables were not registered\n");
        return false;
    }

    return iw_gsc_loader_install();
}
