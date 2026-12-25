#include "TITLES/H1/includes.hpp"

static constexpr size_t LIVE_USER_STRIDE = 144;
static constexpr size_t LIVE_USER_NAME = 5;
static constexpr size_t LIVE_USER_NAME_SIZE = 32;
static constexpr size_t PROFILE_STRIDE = 4336;
static constexpr size_t PROFILE_CLAN_TAG = 678;
static constexpr size_t PROFILE_USE_ELITE_TAG = 683;
static constexpr int PROFILE_SAVE_NOW = 1;
static constexpr size_t PARTY_MEMBERS = 18;
static constexpr size_t PARTY_MEMBER_STRIDE = 656;
static constexpr size_t PARTY_MEMBER_NAME = 376;
static constexpr size_t PARTY_MEMBER_NAME_SIZE = 32;
static constexpr size_t COMMAND_SIZE = 64;
static constexpr uint8_t KEEP_CARETS[] = { 0x90, 0x90 };
static constexpr uint8_t NOT_PROFANITY[] = { 0x31, 0xC0, 0xC3 };
static constexpr uint8_t SKIP_CHARACTER_CHECK[] = { 0xEB, 0x4B };

using profile_save_t = void (*)(int user, int now);
using profile_update_dvars_t = void (*)(int user);

static uintptr_t g_base = 0;
static unsigned g_lobby_refresh = 0;
static char g_psn_published[LIVE_USER_NAME_SIZE] = {};
static char g_clan_published[IW_CLAN_SIZE] = {};
static bool g_clan_published_once = false;
static char g_party_written[LOCAL_PLAYERS][PARTY_MEMBER_NAME_SIZE] = {};
static void* CL_BuildUserinfo_s = nullptr;

static char* signed_in_name(int controller)
{
    return (char*)((uintptr_t)get_base_address() + h1_addr::online::liveUsers + LIVE_USER_STRIDE * (size_t)controller + LIVE_USER_NAME);
}

static char* player_psn(int player)
{
    const int controller = iw_player_controller(player);

    return controller < 0 ? nullptr : signed_in_name(controller);
}

const char* h1_online_name(int controller)
{
    return signed_in_name(controller);
}

void h1_name_changed()
{
    char command[COMMAND_SIZE];

    snprintf(command, sizeof(command), "xupdatepartystate\nset codx_lobby_refresh %u\n", ++g_lobby_refresh);
    iw_cbuf_add(command);
}

static uint64_t CL_BuildUserinfo_d(HOOK_ARGS)
{
    char* names[LOCAL_PLAYERS] = {};
    char saved[LOCAL_PLAYERS][LIVE_USER_NAME_SIZE];

    for (int player = 0; player < LOCAL_PLAYERS; ++player)
    {
        const char* const chosen = iw_name_chosen(player);
        char* const psn = chosen[0] ? player_psn(player) : nullptr;

        if (!psn)
            continue;

        names[player] = psn;
        memcpy(saved[player], psn, LIVE_USER_NAME_SIZE);
        str_copy(psn, LIVE_USER_NAME_SIZE, chosen);
    }

    const uint64_t result = ((hook_passthrough_t)CL_BuildUserinfo_s)(HOOK_FORWARD);

    for (int player = 0; player < LOCAL_PLAYERS; ++player)
        if (names[player])
            memcpy(names[player], saved[player], LIVE_USER_NAME_SIZE);

    return result;
}

static uint8_t* profile(int user)
{
    return (uint8_t*)((uintptr_t)get_base_address() + h1_addr::profile::gamerProfiles + PROFILE_STRIDE * (size_t)user);
}

bool h1_profile_ready()
{
    return player_psn(0)[0] != 0;
}

char* h1_clan_tag(int user)
{
    return (char*)(profile(user) + PROFILE_CLAN_TAG);
}

void h1_clan_tag_apply(int user, const char* tag)
{
    uint8_t* const data = profile(user);

    data[PROFILE_USE_ELITE_TAG] = 0;
    memset(data + PROFILE_CLAN_TAG, 0, IW_CLAN_SIZE);
    str_copy((char*)(data + PROFILE_CLAN_TAG), IW_CLAN_SIZE, tag);
    ((profile_update_dvars_t)(g_base + h1_addr::profile::GamerProfile_UpdateSystemDvars))(user);
    ((profile_save_t)(g_base + h1_addr::profile::GamerProfile_Save))(user, PROFILE_SAVE_NOW);
}

static void clan_publish_frame()
{
    char tag[IW_CLAN_SIZE];
    char command[COMMAND_SIZE];
    size_t used = 0;

    for (const char* at = h1_clan_tag(iw_player_controller(0)); *at && used + 1 < sizeof(tag); ++at)
        if (*at != '"' && *at != ';' && *at != '\\')
            tag[used++] = *at;

    tag[used] = 0;

    if (g_clan_published_once && !strcmp(tag, g_clan_published))
        return;

    g_clan_published_once = true;
    str_copy(g_clan_published, sizeof(g_clan_published), tag);
    snprintf(command, sizeof(command), "set codx_clan_tag \"%s\"\n", tag);
    iw_cbuf_add(command);
    h1_name_changed();
}

static void psn_publish_frame()
{
    const char* const psn = player_psn(0);

    if (!psn[0] || !strncmp(psn, g_psn_published, sizeof(g_psn_published) - 1))
        return;

    char command[COMMAND_SIZE];

    str_copy(g_psn_published, sizeof(g_psn_published), psn);
    snprintf(command, sizeof(command), "set codx_psn_name \"%s\"\n", g_psn_published);
    iw_cbuf_add(command);
}

static void party_name_frame(int player)
{
    const char* const psn = player_psn(player);

    if (!psn || !psn[0])
        return;

    char* const written = g_party_written[player];
    const char* const chosen = iw_name_chosen(player);
    const char* const wanted = chosen[0] ? chosen : psn;
    static const uintptr_t parties[] = { h1_addr::online::g_partyData, h1_addr::online::g_lobbyData };

    for (uintptr_t party : parties)
    {
        for (size_t member = 0; member < PARTY_MEMBERS; ++member)
        {
            char* const name = (char*)(g_base + party + PARTY_MEMBER_STRIDE * member + PARTY_MEMBER_NAME);

            if (!name[0] || !strcmp(name, wanted))
                continue;

            if (strcmp(name, psn) && (!written[0] || strcmp(name, written)))
                continue;

            memset(name, 0, PARTY_MEMBER_NAME_SIZE);
            str_copy(name, PARTY_MEMBER_NAME_SIZE, wanted);
        }
    }

    str_copy(written, PARTY_MEMBER_NAME_SIZE, wanted);
}

void h1_name_frame()
{
    if (!iw_name_frame())
        return;

    clan_publish_frame();
    psn_publish_frame();

    for (int player = 0; player < LOCAL_PLAYERS; ++player)
        party_name_frame(player);
}

static uintptr_t local_member_name(hook_context_t* context)
{
    const char* const name = (const char*)context->r15;

    for (int player = 0; name && player < LOCAL_PLAYERS; ++player)
    {
        const char* const chosen = iw_name_chosen(player);
        const char* const psn = player_psn(player);

        if (!chosen[0] || !psn || !psn[0] || strcmp(name, psn))
            continue;

        context->r15 = (uint64_t)chosen;
        context->rax = strlen(chosen);
        break;
    }

    return 0;
}

bool h1_name_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(CL_BuildUserinfo, g_base + h1_addr::online::CL_BuildUserinfo);

    if (!hook_mid("Lobby_GetMemberName", g_base + h1_addr::online::Lobby_GetMemberName_push, local_member_name))
        log_warning("name", "the lobby may show the PSN name");

    const bool profanity = patch_code(g_base + h1_addr::online::Live_CheckProfanity, NOT_PROFANITY, sizeof(NOT_PROFANITY));
    const bool characters = patch_code(g_base + h1_addr::online::Keyboard_Update_characterCheck, SKIP_CHARACTER_CHECK, sizeof(SKIP_CHARACTER_CHECK));

    const bool carets = patch_code(g_base + h1_addr::profile::SetAndEnableCustomClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::SetAndEnableCustomClanTag_caretCheck2, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::ClearCustomClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::GamerProfile_CleanClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::GamerProfile_LoadClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS));

    if (!profanity || !characters || !carets)
        log_warning("name", "names and text may still be filtered by the game");

    if (!hooked)
        log_warning("name", "the name command has no effect, the userinfo could not be hooked");

    return hooked;
}
