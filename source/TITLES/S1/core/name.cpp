#include "TITLES/S1/includes.hpp"

static constexpr size_t LIVE_USER_STRIDE = 120;
static constexpr size_t LIVE_USER_NAME = 5;
static constexpr size_t PROFILE_STRIDE = 4164;
static constexpr size_t PROFILE_CLAN_TAG = 670;
static constexpr uint8_t NOT_PROFANITY[] = { 0x31, 0xC0, 0xC3 };
static constexpr uint8_t SKIP_CHARACTER_CHECK[] = { 0xEB, 0x52 };
static constexpr uint8_t KEEP_CARETS[] = { 0x90, 0x90 };

using set_use_elite_tag_t = void (*)(int user, char use);
using profile_save_t = void (*)(int user);

static uintptr_t g_base = 0;
static void* Live_GetLocalClientName_s = nullptr;

const char* s1_online_name(int controller)
{
    return (const char*)((uintptr_t)get_base_address() + s1_addr::online::liveUsers + LIVE_USER_STRIDE * (size_t)(int64_t)controller + LIVE_USER_NAME);
}

static const char* Live_GetLocalClientName_d(int controller)
{
    const char* const chosen = iw_name_for(controller);
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const bool online_id = caller >= g_base + s1_addr::online::LiveNp_Requests && caller < g_base + s1_addr::online::LiveNp_Requests_end;

    if (chosen[0] && !online_id)
        return chosen;

    return s1_online_name(controller);
}

bool s1_profile_ready()
{
    return s1_online_name(iw_player_controller(0))[0] != 0;
}

char* s1_clan_tag(int user)
{
    return (char*)((uintptr_t)get_base_address() + s1_addr::profile::gamerProfiles + PROFILE_STRIDE * (size_t)user + PROFILE_CLAN_TAG);
}

void s1_clan_tag_apply(int user, const char* tag)
{
    ((set_use_elite_tag_t)(g_base + s1_addr::profile::GamerProfile_SetUseEliteClanTag))(user, 0);
    str_copy(s1_clan_tag(user), IW_CLAN_SIZE, tag);
    ((profile_save_t)(g_base + s1_addr::profile::GamerProfile_Save))(user);
}

bool s1_name_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(Live_GetLocalClientName, g_base + s1_addr::online::Live_GetLocalClientName);

    const bool profanity = patch_code(g_base + s1_addr::online::Live_CheckProfanity, NOT_PROFANITY, sizeof(NOT_PROFANITY));
    const bool characters = patch_code(g_base + s1_addr::online::Keyboard_Update_characterCheck, SKIP_CHARACTER_CHECK, sizeof(SKIP_CHARACTER_CHECK));
    const bool carets = patch_code(g_base + s1_addr::profile::GamerProfile_CleanClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS));

    if (!profanity || !characters || !carets)
        log_warning("name", "names and text may still be filtered by the game");

    if (!hooked)
        log_warning("name", "the name command has no effect, the name lookup could not be hooked");

    return hooked;
}
