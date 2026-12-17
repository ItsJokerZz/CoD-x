#include "TITLES/IW6/includes.hpp"

static constexpr char NAME_DVAR[] = "name";
static constexpr size_t NAME_LENGTH = 31;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;
static constexpr size_t SIGNIN_STRIDE = 96;
static constexpr size_t SIGNIN_NAME = 5;

using set_string_t = void (*)(uintptr_t dvar, const char* value);
using sign_in_t = char (*)(int64_t controller, void* error);

static uintptr_t g_base = 0;
static char g_slots[2][NAME_LENGTH + 1] = {};
static volatile int g_current = 0;
static char g_seen[64] = {};
static uintptr_t g_dvar = 0;
static volatile bool g_ready = false;
static int g_frames = 0;

static constexpr uint8_t NOT_PROFANITY[] = { 0x31, 0xC0, 0xC3 };
static constexpr uint8_t SKIP_CHARACTER_CHECK[] = { 0xEB, 0x4E };

static void* Live_GetLocalClientName_s = nullptr;
static void* Live_SignInUser_s = nullptr;

static const char* signed_in_name(int controller)
{
    return (const char*)(g_base + iw6_addr::online::signinUsers + SIGNIN_STRIDE * (size_t)(int64_t)controller + SIGNIN_NAME);
}

static void publish(const char* text)
{
    const int next = 1 - g_current;

    str_copy(g_slots[next], sizeof(g_slots[next]), text);
    __sync_synchronize();
    g_current = next;
}

static const char* Live_GetLocalClientName_d(int controller)
{
    const char* const chosen = g_slots[g_current];
    const uintptr_t caller = (uintptr_t)__builtin_return_address(0);
    const bool online_id = caller >= g_base + iw6_addr::online::LiveNp_Requests && caller < g_base + iw6_addr::online::LiveNp_Requests_end;

    if (controller == 0 && chosen[0] && !online_id)
        return chosen;

    return signed_in_name(controller);
}

static void set_dvar(const char* value)
{
    ((set_string_t)(g_base + iw6_addr::console::Dvar_SetString))(g_dvar, value);
    str_copy(g_seen, sizeof(g_seen), value);
}

static char Live_SignInUser_d(int64_t controller, void* error)
{
    const char result = ((sign_in_t)Live_SignInUser_s)(controller, error);
    const char* const chosen = g_slots[g_current];

    if (g_dvar && (int)controller == 0)
        set_dvar(chosen[0] ? chosen : signed_in_name(0));

    return result;
}

static void keep_text(char* out, size_t size, const char* text)
{
    size_t used = 0;

    for (const char* at = text; *at && used + 1 < size && used < NAME_LENGTH; ++at)
    {
        if ((unsigned char)*at < 32 || *at == '"' || *at == '\\')
            continue;

        out[used++] = *at;
    }

    out[used] = 0;
}

static void save(const char* value)
{
    char path[256];
    char line[NAME_LENGTH + 16];

    snprintf(line, sizeof(line), "%s \"%s\"", NAME_DVAR, value);

    if (!iw6_user_config(path, sizeof(path)) || !console_config_set_in(path, NAME_DVAR, line))
        printf("[name] the name could not be saved to config.cfg\n");
}

static constexpr size_t ELITE_STRIDE = 7148;
static constexpr size_t ELITE_CLAN_ABBREV = 682;
static constexpr size_t ELITE_USE_TAG = 687;
static constexpr size_t ELITE_TAG_TEXT = 688;
static constexpr size_t CLAN_TAG_SIZE = 5;
static constexpr uint8_t USERINFO_MODIFIED = 0x2;

using elite_save_t = void (*)(int user);

static char g_clan_tag[LOCAL_PLAYERS][CLAN_TAG_SIZE] = {};
static volatile bool g_clan_pending[LOCAL_PLAYERS] = {};

static uint8_t* elite_user(int user)
{
    return (uint8_t*)(g_base + iw6_addr::content::eliteUsers + ELITE_STRIDE * (size_t)user);
}

static void clan_tag_text(char* out, size_t size, const char* text)
{
    size_t used = 0;

    for (const char* at = text; *at && used + 1 < size; ++at)
    {
        if ((unsigned char)*at < 32 || *at == '"' || *at == '\\' || *at == '[' || *at == ']')
            continue;

        out[used++] = *at;
    }

    out[used] = 0;
}

static void mark_userinfo_modified()
{
    uintptr_t thread = 0;

    __asm__ volatile("mov %%fs:0, %0" : "=r"(thread));

    const int64_t offset = *(const int64_t*)(g_base + iw6_addr::console::dvar_modifiedFlags);
    uint8_t* const flags = (uint8_t*)(thread + offset);

    flags[1] |= USERINFO_MODIFIED;
}

static void apply_clan_tag(int user, const char* tag)
{
    uint8_t* const elite = elite_user(user);

    str_copy((char*)elite + ELITE_CLAN_ABBREV, CLAN_TAG_SIZE, tag);
    str_copy((char*)elite + ELITE_TAG_TEXT, CLAN_TAG_SIZE, tag);
    elite[ELITE_USE_TAG] = tag[0] ? 1 : 0;

    if (elite[0])
    {
        ((elite_save_t)(g_base + iw6_addr::content::EliteUser_Save))(user);
        memcpy((void*)(g_base + iw6_addr::content::eliteUsersBackup + ELITE_STRIDE * (size_t)user), elite, ELITE_STRIDE);
    }

    mark_userinfo_modified();
}

static void clan_frame()
{
    for (int user = 0; user < LOCAL_PLAYERS; ++user)
    {
        if (!g_clan_pending[user])
            continue;

        __sync_synchronize();
        apply_clan_tag(user, g_clan_tag[user]);
        g_clan_pending[user] = false;

        if (g_clan_tag[user][0])
            console_reply("clanname", "clan tag of player %d is now \"%s\"", user + 1, g_clan_tag[user]);
        else
            console_reply("clanname", "clan tag of player %d cleared", user + 1);
    }
}

static constexpr char DEFAULT_CLAN_TAG[] = "xCoD";
static constexpr char CLAN_KEY[] = "clanname";
static constexpr char DEFAULT_CLAN_MARKER[] = "clan_default";
static constexpr size_t DEFAULT_CLAN_PATH = 256;
static constexpr int DEFAULT_CLAN_DELAY = 600;
static constexpr int CLAN_SAVE_CHECK = 60;
static constexpr size_t CLAN_LINE_SIZE = 32;

static bool g_default_clan_done = false;
static int g_default_clan_frames = 0;
static char g_clan_saved[CLAN_TAG_SIZE] = {};

static const char* current_clan_tag()
{
    return (const char*)elite_user(0) + ELITE_CLAN_ABBREV;
}

static void save_clan_tag(const char* tag)
{
    char line[CLAN_LINE_SIZE];

    str_copy(g_clan_saved, sizeof(g_clan_saved), tag);
    snprintf(line, sizeof(line), "%s \"%s\"", CLAN_KEY, tag);

    if (!console_config_set(CLAN_KEY, line))
        printf("[name] the clan tag could not be saved to config.cfg\n");
}

static void default_clan_frame()
{
    if (!g_default_clan_done)
    {
        if (++g_default_clan_frames < DEFAULT_CLAN_DELAY || !(elite_user(0)[0]))
            return;

        g_default_clan_done = true;
        str_copy(g_clan_saved, sizeof(g_clan_saved), current_clan_tag());

        char folder[DEFAULT_CLAN_PATH];
        char marker[DEFAULT_CLAN_PATH];

        if (!data_user_folder(iw6_user_id(), folder, sizeof(folder)) || snprintf(marker, sizeof(marker), "%s/%s", folder, DEFAULT_CLAN_MARKER) >= (int)sizeof(marker) || file_exists(marker))
            return;

        str_copy(g_clan_tag[0], CLAN_TAG_SIZE, DEFAULT_CLAN_TAG);
        __sync_synchronize();
        g_clan_pending[0] = true;
        save_clan_tag(DEFAULT_CLAN_TAG);
        file_write(marker, "1", 1);
        printf("[name] first load with CoD-x, clan tag set to %s\n", DEFAULT_CLAN_TAG);
        return;
    }

    if (g_clan_pending[0] || ++g_default_clan_frames % CLAN_SAVE_CHECK)
        return;

    char tag[CLAN_TAG_SIZE];

    str_copy(tag, sizeof(tag), current_clan_tag());

    if (strcmp(tag, g_clan_saved))
        save_clan_tag(tag);
}

void iw6_clanname_show(int player)
{
    char tag[CLAN_TAG_SIZE];

    str_copy(tag, sizeof(tag), (const char*)elite_user(player) + ELITE_CLAN_ABBREV);
    console_reply("clanname", "clan tag of player %d is \"%s\", change it with clanname <tag> (up to %d characters)", player + 1, tag, (int)CLAN_TAG_SIZE - 1);
}

bool iw6_clanname_value(char* out, size_t size)
{
    if (!iw6_name_ready())
    {
        out[0] = 0;
        return true;
    }

    str_copy(out, size < CLAN_TAG_SIZE ? size : CLAN_TAG_SIZE, (const char*)elite_user(0) + ELITE_CLAN_ABBREV);
    return true;
}

void iw6_clanname_set(int player, const char* typed)
{
    clan_tag_text(g_clan_tag[player], CLAN_TAG_SIZE, typed);
    __sync_synchronize();
    g_clan_pending[player] = true;
}

bool iw6_name_ready()
{
    return g_ready;
}

void iw6_name_frame()
{
    if (g_ready)
    {
        default_clan_frame();
        clan_frame();
    }

    if (!g_ready)
    {
        if (!iw_console_ready())
            return;

        g_dvar = iw_dvar_find(NAME_DVAR);

        if (!g_dvar)
            return;

        iw_dvar_text(g_dvar, IW_DVAR_CURRENT, g_seen, sizeof(g_seen));
        __sync_synchronize();
        g_ready = true;
        return;
    }

    if (++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    char text[64];
    char next[NAME_LENGTH + 1];

    if (!iw_dvar_text(g_dvar, IW_DVAR_CURRENT, text, sizeof(text)) || !strcmp(text, g_seen))
        return;

    str_copy(g_seen, sizeof(g_seen), text);
    keep_text(next, sizeof(next), text);

    const char* const psn = signed_in_name(0);

    if (!strcmp(next, psn))
        next[0] = 0;

    if (!strcmp(next, g_slots[g_current]))
        return;

    publish(next);
    save(next);

    if (!next[0] && psn[0])
        set_dvar(psn);

    printf("[name] name is \"%s\"\n", next[0] ? next : psn);
}

bool iw6_name_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(Live_GetLocalClientName, g_base + iw6_addr::online::Live_GetLocalClientName);
    const bool sign_in = HOOK(Live_SignInUser, g_base + iw6_addr::online::Live_SignInUser);

    const bool profanity = patch_code(g_base + iw6_addr::online::Live_IsProfanity, NOT_PROFANITY, sizeof(NOT_PROFANITY));
    const bool characters = patch_code(g_base + iw6_addr::online::Keyboard_Update_characterCheck, SKIP_CHARACTER_CHECK, sizeof(SKIP_CHARACTER_CHECK));

    if (!profanity || !characters)
        printf("[name] text checks could not be turned off: profanity filter %s, keyboard character check %s\n", profanity ? "off" : "FAILED", characters ? "off" : "FAILED");

    if (!hooked)
        printf("[name] the local name lookup could not be hooked, the name dvar has no effect\n");

    if (!sign_in)
        printf("[name] the sign-in could not be hooked, signing in puts the PlayStation name back\n");

    return hooked && sign_in;
}
