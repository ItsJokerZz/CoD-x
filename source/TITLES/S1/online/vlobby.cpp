#include "TITLES/S1/includes.hpp"

using cbuf_add_text_t = void (*)(int controller, const char* text);

static constexpr char ONLINE_DVAR[] = "onlinegame";
static constexpr char READY_DVAR[] = "virtualLobbyReady";
static constexpr char IN_GAME_DVAR[] = "cl_ingame";
static constexpr char READY_COMMAND[] = "set virtualLobbyReady 1\n";
static constexpr int READY_RETRY_FRAMES = 60;

static int g_ready_wait = 0;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

using party_get_t = uint8_t* (*)(uint64_t unused);
using member_valid_t = bool (*)(uint8_t* party, int member);
using controller_for_xuid_t = int32_t (*)(uint64_t xuid);
using class_info_t = void (*)(int controller, uint8_t* out);
using costume_t = uint8_t (*)(int controller, uint8_t* present, uint8_t* costume);
using calling_card_t = int32_t (*)(int controller);

static constexpr size_t PARTY_ACTIVE = 17344;
static constexpr size_t MEMBER_STRIDE = 896;
static constexpr int PARTY_MEMBERS = 18;
static constexpr size_t MEMBER_XUID = 1144;
static constexpr size_t MEMBER_CLASS = 868;
static constexpr size_t MEMBER_CALLING_CARD = 344;
static constexpr size_t MEMBER_COSTUME_PRESENT = 912;
static constexpr size_t MEMBER_COSTUME = 914;
static constexpr size_t MEMBER_COSTUME_SIZE = 26;
static constexpr int CONTROLLERS = 4;

static void fill_members(uint8_t* party)
{
    if (!party || !*(const int32_t*)(party + PARTY_ACTIVE))
        return;

    for (int i = 0; i < PARTY_MEMBERS; ++i)
    {
        if (!((member_valid_t)(base() + s1_addr::vlobby::Party_MemberIsValid))(party, i))
            continue;

        uint8_t* const member = party + MEMBER_STRIDE * (size_t)i;
        const int32_t controller = ((controller_for_xuid_t)(base() + s1_addr::vlobby::Live_ControllerForXuid))(*(const uint64_t*)(member + MEMBER_XUID));

        if (controller < 0 || controller >= CONTROLLERS)
            continue;

        ((class_info_t)(base() + s1_addr::vlobby::Live_GetClassInfo))(controller, member + MEMBER_CLASS);
        *(int32_t*)(member + MEMBER_CALLING_CARD) = ((calling_card_t)(base() + s1_addr::vlobby::LiveStorage_GetCallingCard))(controller);

        uint8_t present = 0;
        uint8_t costume[MEMBER_COSTUME_SIZE] = {};
        ((costume_t)(base() + s1_addr::vlobby::CL_GetCostume))(controller, &present, costume);

        if (present)
        {
            member[MEMBER_COSTUME_PRESENT] = 1;
            memcpy(member + MEMBER_COSTUME, costume, sizeof(costume));
        }
    }
}

static void fill_local_members()
{
    uint8_t* const party = ((party_get_t)(base() + s1_addr::vlobby::Party_GetActive))(0);
    uint8_t* const lobby = (uint8_t*)(base() + s1_addr::vlobby::lobbySession);

    fill_members(party);

    if (lobby != party)
        fill_members(lobby);
}

static void* VirtualLobby_Members_s = nullptr;

static uint64_t VirtualLobby_Members_d(HOOK_ARGS)
{
    fill_local_members();

    return ((hook_passthrough_t)VirtualLobby_Members_s)(HOOK_FORWARD);
}

static void keep_menus_ready()
{
    if (g_ready_wait > 0)
    {
        --g_ready_wait;
        return;
    }

    if (!iw_dvar_on(ONLINE_DVAR, false) || iw_dvar_on(IN_GAME_DVAR, false) || iw_dvar_on(READY_DVAR, false))
        return;

    ((cbuf_add_text_t)(base() + s1_addr::console::Cbuf_AddText))(0, READY_COMMAND);
    g_ready_wait = READY_RETRY_FRAMES;
}

void s1_vlobby_frame()
{
    keep_menus_ready();
}

bool s1_vlobby_install()
{
    const bool members = HOOK(VirtualLobby_Members, base() + s1_addr::vlobby::VirtualLobby_Members);

    if (!members)
        log_warning("vlobby", "the virtual lobby character may disappear, the party update could not be hooked");

    return members;
}
