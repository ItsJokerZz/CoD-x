#include "TITLES/H1/includes.hpp"

struct party_patch_t
{
    uintptr_t   address;
    size_t      size;
    const char* what;
};

static const party_patch_t PARTY_PATCHES[] = {
    { h1_addr::party::PartyGo_privateGate, 2, "start match private match flag" },
    { h1_addr::party::PartyGo_partyGate, 2, "start match party flag" },
    { h1_addr::party::Party_Launch_gate1, 6, "launch gate 1" },
    { h1_addr::party::Party_Launch_gate2, 6, "launch gate 2" },
    { h1_addr::party::Party_Launch_gate3, 6, "launch gate 3" },
    { h1_addr::party::Party_Launch_gate4, 6, "launch gate 4" },
    { h1_addr::party::Party_Launch_gate5, 2, "launch gate 5" },
};

static constexpr uint8_t NOPS[6] = { 0x90, 0x90, 0x90, 0x90, 0x90, 0x90 };
static constexpr uint8_t CONNECT_NOW[] = { 0xE9, 0x85, 0x08, 0x00, 0x00, 0x90 };
static constexpr char ONLINE_DVAR[] = "onlinegame";
static constexpr char READY_DVAR[] = "virtualLobbyReady";
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr char ONLINE_COMMAND[] = "set onlinegame 1\n";
static constexpr char READY_COMMAND[] = "set virtualLobbyReady 1\n";
static constexpr int READY_RETRY_FRAMES = 60;

static constexpr uintptr_t PARTY_LAUNCH_PENDING = 0x32A8;
static constexpr uintptr_t PARTY_CONTROLLERS = 0x3234;

static constexpr int PARTY_MEMBERS = 18;
static constexpr size_t MEMBER_STRIDE = 0x290;
static constexpr size_t MEMBER_STATE = 0x128;
static constexpr uint8_t MEMBER_STATE_PRESENT = 5;
static constexpr size_t MEMBER_COSTUME_VALID = 0x1E8;
static constexpr size_t MEMBER_COSTUME = 0x1EA;
static constexpr size_t MEMBER_XUID = 0x380;
static constexpr size_t COSTUME_SIZE = 36;
static constexpr int LOCAL_CONTROLLERS = 2;
static constexpr size_t LIVE_USER_STRIDE = 0x90;
static constexpr size_t LIVE_USER_XUID = 0x28;

static int g_ready_wait = 0;
static void* Party_Update_s = nullptr;
static void* Party_Frame_s = nullptr;
static volatile bool g_update_ran = false;

using party_update_t = uint64_t (*)(uintptr_t party, const int32_t* controllers);
using party_frame_t = uint64_t (*)(uintptr_t party, int controller, int count);

static uint64_t Party_Update_d(HOOK_ARGS)
{
    g_update_ran = true;
    return ((hook_passthrough_t)Party_Update_s)(HOOK_FORWARD);
}

static uint64_t Party_Frame_d(uintptr_t party, int controller, int count)
{
    h1_join_party_tick();
    g_update_ran = false;
    const uint64_t result = ((party_frame_t)Party_Frame_s)(party, controller, count);

    if (!g_update_ran && party && *(const uint8_t*)(party + PARTY_LAUNCH_PENDING) && !iw_dvar_on(IN_GAME_DVAR, false))
    {
        int32_t controllers[2];
        memcpy(controllers, (const void*)(party + PARTY_CONTROLLERS), sizeof(controllers));
        ((party_update_t)((uintptr_t)get_base_address() + h1_addr::party::Party_Update))(party, controllers);
    }

    return result;
}

bool h1_party_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    int applied = 0;

    for (const party_patch_t& patch : PARTY_PATCHES)
    {
        if (patch_code(base + patch.address, NOPS, patch.size))
            ++applied;
        else
            printf("[party] %s could not be patched\n", patch.what);
    }

    const int total = (int)(sizeof(PARTY_PATCHES) / sizeof(PARTY_PATCHES[0]));
    const bool connect = patch_code(base + h1_addr::party::CL_CheckForResend_connectGate, CONNECT_NOW, sizeof(CONNECT_NOW));

    if (!connect)
        printf("[party] the connect gate could not be patched, connecting to a server waits for Demonware playlists\n");

    HOOK(Party_Update, base + h1_addr::party::Party_Update);

    if (!HOOK(Party_Frame, base + h1_addr::party::Party_Frame))
        printf("[party] the party tick could not be hooked, private matches and PC joins will not start\n");

    return applied == total && connect;
}

static void fill_costumes(uintptr_t base, uintptr_t party)
{
    for (int controller = 0; controller < LOCAL_CONTROLLERS; ++controller)
    {
        if (!*(const uint8_t*)(base + h1_addr::party::vlobbyCostumeValid + (size_t)controller * sizeof(int32_t)))
            continue;

        const uint64_t xuid = *(const uint64_t*)(base + h1_addr::online::liveUsers + LIVE_USER_STRIDE * (size_t)controller + LIVE_USER_XUID);

        if (!xuid)
            continue;

        const uint8_t* const costume = (const uint8_t*)(base + h1_addr::party::vlobbyCostume + COSTUME_SIZE * (size_t)controller);

        for (int index = 0; index < PARTY_MEMBERS; ++index)
        {
            const uintptr_t member = party + MEMBER_STRIDE * (size_t)index;

            if (*(const uint8_t*)(member + MEMBER_STATE) < MEMBER_STATE_PRESENT || *(const uint64_t*)(member + MEMBER_XUID) != xuid)
                continue;

            *(uint8_t*)(member + MEMBER_COSTUME_VALID) = 1;
            memcpy((void*)(member + MEMBER_COSTUME), costume, COSTUME_SIZE);
        }
    }
}

void h1_party_frame()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    fill_costumes(base, base + h1_addr::online::g_partyData);
    fill_costumes(base, base + h1_addr::online::g_lobbyData);

    if (g_ready_wait > 0)
    {
        --g_ready_wait;
        return;
    }

    if (!iw_dvar_on(ONLINE_DVAR, true))
    {
        iw_cbuf_add(ONLINE_COMMAND);
        g_ready_wait = READY_RETRY_FRAMES;
        return;
    }

    if (iw_dvar_on(IN_GAME_DVAR, false) || iw_dvar_on(READY_DVAR, false))
        return;

    iw_cbuf_add(READY_COMMAND);
    g_ready_wait = READY_RETRY_FRAMES;
}
