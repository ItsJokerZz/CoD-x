#include "TITLES/IW6/includes.hpp"

struct party_patch_t
{
    uintptr_t   address;
    size_t      size;
    const char* what;
};

static const party_patch_t PARTY_PATCHES[] = {
    { iw6_addr::party::PartyGo_sessionGate, 2, "start match session flag" },
    { iw6_addr::party::PartyGo_partyGate, 2, "start match party flag" },
    { iw6_addr::party::Party_Launch_gate1, 2, "launch gate 1" },
    { iw6_addr::party::Party_Launch_gate2, 2, "launch gate 2" },
    { iw6_addr::party::Party_Launch_gate3, 2, "launch gate 3" },
    { iw6_addr::party::Party_Launch_gate4, 2, "launch gate 4" },
};

static constexpr uint8_t NOPS[2] = { 0x90, 0x90 };
static constexpr uint8_t TASK_FAILURE_QUIET[] = { 0xE9, 0x3E, 0x01, 0x00, 0x00, 0x90 };
static constexpr uint8_t SHORT_JMP[] = { 0xEB };

static constexpr size_t DVAR_VALUE = 16;
static constexpr size_t SYNC_SLOT_INTS = 999;
static constexpr size_t SYNC_SLOT_READY = 998;
static constexpr size_t SYNC_ACTIVE = 244;

static uintptr_t g_base = 0;
static void* CL_SyncSlot_s = nullptr;
static void* NP_Tick_s = nullptr;
static void* Party_Update_s = nullptr;

using controller_t = int32_t (*)(int32_t index);

static volatile bool g_update_ran = false;
static bool g_noted = false;

static uint64_t Party_Update_d(HOOK_ARGS)
{
    g_update_ran = true;
    return ((hook_passthrough_t)Party_Update_s)(HOOK_FORWARD);
}

static void run_party_update(uintptr_t party, uint32_t controller, uint32_t time)
{
    ((hook_passthrough_t)Party_Update_s)(party, controller, time, 0, 0, 0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0, 0.0);
}

static uint64_t NP_Tick_d(HOOK_ARGS)
{
    g_update_ran = false;

    const uint64_t result = ((hook_passthrough_t)NP_Tick_s)(HOOK_FORWARD);

    if (!g_update_ran)
    {
        const uint32_t controller = (uint32_t)((controller_t)(g_base + iw6_addr::party::NP_GetController))(0);

        if (!g_noted)
        {
            g_noted = true;
            printf("[party] the network tick skips the party update without Demonware, CoD-x runs it (controller %u)\n", controller);
        }

        run_party_update(g_base + iw6_addr::party::Party_Main, controller, (uint32_t)a1);
        run_party_update(g_base + iw6_addr::party::Party_Lobby, controller, (uint32_t)a1);
    }

    return result;
}

static bool sv_running()
{
    const uintptr_t dvar = *(const uintptr_t*)(g_base + iw6_addr::server::sv_running);

    return dvar && *(const uint8_t*)(dvar + DVAR_VALUE);
}

static uint64_t CL_SyncSlot_d(HOOK_ARGS)
{
    const uint32_t client = (uint32_t)a1;

    if (a2 && a3 && sv_running() && *(const int32_t*)(a2 + SYNC_ACTIVE))
    {
        const int32_t* const slots = (const int32_t*)(g_base + iw6_addr::party::CL_SyncSlots);

        if (!slots[SYNC_SLOT_INTS * client + SYNC_SLOT_READY])
        {
            printf("[party] client %u sync slot was never set up on this local server, setting it up instead of dropping with EXE_TRANSMITERROR\n", client);
            a3 = 0;
        }
    }

    return ((hook_passthrough_t)CL_SyncSlot_s)(HOOK_FORWARD);
}

bool iw6_party_install()
{
    g_base = (uintptr_t)get_base_address();

    int applied = 0;

    for (const party_patch_t& patch : PARTY_PATCHES)
    {
        if (patch_code(g_base + patch.address, NOPS, patch.size))
            ++applied;
        else
            printf("[party] %s could not be patched\n", patch.what);
    }

    const bool quiet = patch_code(g_base + iw6_addr::party::LiveTask_failureCheck, TASK_FAILURE_QUIET, sizeof(TASK_FAILURE_QUIET));

    if (!quiet)
        printf("[party] the Demonware session task failure could not be quieted, a private match start shows XBOXLIVE_LIVEERROR\n");

    const bool members = patch_code(g_base + iw6_addr::party::SV_DirectConnect_partyCheck, SHORT_JMP, sizeof(SHORT_JMP)) &&
                         patch_code(g_base + iw6_addr::party::SV_DirectConnect_onlineCheck, SHORT_JMP, sizeof(SHORT_JMP));

    if (!members)
        printf("[party] the session member check could not be opened, the local server rejects players with EXE_ERR_UNREGISTERED_CONNECTION\n");

    const bool sync = HOOK(CL_SyncSlot, g_base + iw6_addr::party::CL_SyncSlot);
    const bool update = HOOK(Party_Update, g_base + iw6_addr::party::Party_Update);
    const bool tick = update && HOOK(NP_Tick, g_base + iw6_addr::party::NP_Tick);

    printf("[party] private match: %d of %d start match checks open, party update without Demonware %s, session task failures %s, session member check %s, local sync slot fix %s\n",
           applied, (int)(sizeof(PARTY_PATCHES) / sizeof(PARTY_PATCHES[0])), tick ? "on" : "FAILED", quiet ? "quiet" : "FAILED",
           members ? "open" : "FAILED", sync ? "on" : "FAILED");

    return sync && tick && quiet && members;
}
