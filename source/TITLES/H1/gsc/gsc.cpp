#include "TITLES/H1/includes.hpp"
#include "SHARED/gsc/Titles.h"
#include "TITLES/H1/gsc/Console.h"

bool h1_gsc_names_build(NameSet* out);

EMBED_RODATA(h1_vlobby_gsc, "source/data/H1/vlobby.gsc");

static constexpr int OPCODE_BASE = 0x1D;
static constexpr uint32_t TOKEN_STRINGS = 42989;
static constexpr int OFFSET_SHIFT = 10;
static constexpr size_t PRECACHE_SIZE = 0x4000;
static constexpr uintptr_t SCR_LEVEL_ID = 0x20;
static constexpr uint8_t VLOBBY_ACTIVE = 1;

using load_internal_t = int32_t (*)(const char* name, void* precache, int32_t flags);
using exec_internal_t = uint64_t (*)(int32_t handle, uint32_t level, uint32_t params);

static NameSet g_names;
static uintptr_t g_base = 0;
static char g_precache[PRECACHE_SIZE];

static void* Scr_LoadScriptInternal_s = nullptr;
static void* Scr_ExecThreadInternal_s = nullptr;

static bool register_tables()
{
    if (!g_names.tokens.rows && !h1_gsc_names_build(&g_names))
        return false;

    GscTitle title;

    title.title = Codename::H1;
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

bool h1_scripts_blocked()
{
    return (*(const uint8_t*)(g_base + h1_addr::gsc::vlobbyFlags) & VLOBBY_ACTIVE) != 0;
}

static const iw_gsc_builtin_t BUILTINS[] = {
    { "scripts/codx/vlobby", h1_vlobby_gsc, h1_vlobby_gsc_end, h1_scripts_blocked },
};

int32_t h1_load_script(const char* name)
{
    return ((load_internal_t)Scr_LoadScriptInternal_s)(name, g_precache, 0);
}

uint16_t h1_exec_thread(int32_t handle, uint32_t params)
{
    const uint32_t level = *(const uint32_t*)(g_base + h1_addr::gsc::scrVarPub + SCR_LEVEL_ID);
    return (uint16_t)((exec_internal_t)Scr_ExecThreadInternal_s)(handle, level, params);
}

static int32_t Scr_LoadScriptInternal_d(const char* name, void* precache, int32_t flags)
{
    const uintptr_t from = (uintptr_t)__builtin_return_address(0);
    const int32_t loaded = ((load_internal_t)Scr_LoadScriptInternal_s)(name, precache, flags);

    if (from == g_base + h1_addr::gsc::GScr_LoadScripts_gameTypeLoaded)
        iw_gsc_load_scripts();

    return loaded;
}

static uint64_t Scr_ExecThreadInternal_d(int32_t handle, uint32_t level, uint32_t params)
{
    const uintptr_t from = (uintptr_t)__builtin_return_address(0);

    if (from == g_base + h1_addr::gsc::G_InitGame_initStructsReturn)
        iw_gsc_run_main();
    else if (from == g_base + h1_addr::gsc::G_InitGame_startGameTypeReturn)
        iw_gsc_run_init();

    return ((exec_internal_t)Scr_ExecThreadInternal_s)(handle, level, params);
}

bool h1_gsc_install()
{
    g_base = (uintptr_t)get_base_address();

    if (!register_tables())
    {
        printf("[gsc] the MWR PS4 script tables were not registered\n");
        return false;
    }

    if (!iw_gsc_loader_install())
        return false;

    iw_gsc_set_builtins(BUILTINS, (int)(sizeof(BUILTINS) / sizeof(BUILTINS[0])));

    const bool load = HOOK(Scr_LoadScriptInternal, g_base + h1_addr::gsc::Scr_LoadScriptInternal);
    const bool exec = load && HOOK(Scr_ExecThreadInternal, g_base + h1_addr::gsc::Scr_ExecThreadInternal);

    if (!exec)
        printf("[gsc] the MWR script loader could not be hooked, custom scripts stay off\n");

    return exec;
}
