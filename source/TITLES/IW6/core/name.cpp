#include "TITLES/IW6/includes.hpp"

static constexpr size_t SIGNIN_STRIDE = 96;
static constexpr size_t SIGNIN_NAME = 5;
static constexpr size_t ELITE_STRIDE = 7148;
static constexpr size_t ELITE_CLAN_ABBREV = 682;
static constexpr size_t ELITE_USE_TAG = 687;
static constexpr size_t ELITE_TAG_TEXT = 688;
static constexpr uint8_t USERINFO_MODIFIED = 0x2;
static constexpr uint8_t NOT_PROFANITY[] = { 0x31, 0xC0, 0xC3 };
static constexpr uint8_t SKIP_CHARACTER_CHECK[] = { 0xEB, 0x4E };

using sign_in_t = char (*)(int64_t controller, void* error);
using elite_save_t = void (*)(int user);

static uintptr_t g_base = 0;
static void* Live_GetLocalClientName_s = nullptr;
static void* Live_SignInUser_s = nullptr;

const char* iw6_online_name(int controller)
{
    return (const char*)((uintptr_t)get_base_address() + iw6_addr::online::signinUsers + SIGNIN_STRIDE * (size_t)(int64_t)controller + SIGNIN_NAME);
}

static const char* Live_GetLocalClientName_d(int controller)
{
    const char* const chosen = iw_name_for(controller);
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const bool online_id = caller >= g_base + iw6_addr::online::LiveNp_Requests && caller < g_base + iw6_addr::online::LiveNp_Requests_end;

    if (chosen[0] && !online_id)
        return chosen;

    return iw6_online_name(controller);
}

static char Live_SignInUser_d(int64_t controller, void* error)
{
    const char result = ((sign_in_t)Live_SignInUser_s)(controller, error);
    const char* const chosen = iw_name_chosen();

    iw_name_show(chosen[0] ? chosen : iw6_online_name(iw_player_controller(0)));

    return result;
}

static uint8_t* elite_user(int user)
{
    return (uint8_t*)((uintptr_t)get_base_address() + iw6_addr::content::eliteUsers + ELITE_STRIDE * (size_t)user);
}

static void mark_userinfo_modified()
{
    uintptr_t thread = 0;

    __asm__ volatile("mov %%fs:0, %0" : "=r"(thread));

    const int64_t offset = *(const int64_t*)(g_base + iw6_addr::console::dvar_modifiedFlags);
    uint8_t* const flags = (uint8_t*)(thread + offset);

    flags[1] |= USERINFO_MODIFIED;
}

bool iw6_profile_ready()
{
    return elite_user(iw_player_controller(0))[0] != 0;
}

char* iw6_clan_tag(int user)
{
    return (char*)elite_user(user) + ELITE_CLAN_ABBREV;
}

void iw6_clan_tag_apply(int user, const char* tag)
{
    uint8_t* const elite = elite_user(user);

    str_copy((char*)elite + ELITE_CLAN_ABBREV, IW_CLAN_SIZE, tag);
    str_copy((char*)elite + ELITE_TAG_TEXT, IW_CLAN_SIZE, tag);
    elite[ELITE_USE_TAG] = tag[0] ? 1 : 0;

    if (elite[0])
    {
        ((elite_save_t)(g_base + iw6_addr::content::EliteUser_Save))(user);
        memcpy((void*)(g_base + iw6_addr::content::eliteUsersBackup + ELITE_STRIDE * (size_t)user), elite, ELITE_STRIDE);
    }

    mark_userinfo_modified();
}

bool iw6_name_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(Live_GetLocalClientName, g_base + iw6_addr::online::Live_GetLocalClientName);
    const bool sign_in = HOOK(Live_SignInUser, g_base + iw6_addr::online::Live_SignInUser);

    const bool profanity = patch_code(g_base + iw6_addr::online::Live_IsProfanity, NOT_PROFANITY, sizeof(NOT_PROFANITY));
    const bool characters = patch_code(g_base + iw6_addr::online::Keyboard_Update_characterCheck, SKIP_CHARACTER_CHECK, sizeof(SKIP_CHARACTER_CHECK));

    if (!profanity || !characters)
        log_warning("name", "names and text may still be filtered by the game");

    if (!hooked)
        log_warning("name", "the name command has no effect, the name lookup could not be hooked");

    if (!sign_in)
        log_warning("name", "signing in may put the PlayStation name back");

    return hooked && sign_in;
}
