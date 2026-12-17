#include "TITLES/S1/includes.hpp"

static constexpr char NAME_DVAR[] = "name";
static constexpr char DEFAULT_NAME[] = "Unknown Soldier";
static constexpr size_t NAME_LENGTH = 31;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;
static constexpr size_t LIVE_USER_STRIDE = 120;
static constexpr size_t LIVE_USER_NAME = 5;
static constexpr size_t PROFILE_STRIDE = 4164;
static constexpr size_t PROFILE_CLAN_TAG = 670;
static constexpr size_t CLAN_TAG_SIZE = 5;

using set_string_t = void (*)(uintptr_t dvar, const char* value);
using set_use_elite_tag_t = void (*)(int user, char use);
using profile_save_t = void (*)(int user);

static uintptr_t g_base = 0;
static char g_slots[2][NAME_LENGTH + 1] = {};
static volatile int g_current = 0;
static char g_seen[64] = {};
static uintptr_t g_dvar = 0;
static volatile bool g_ready = false;
static int g_frames = 0;

static constexpr uint8_t NOT_PROFANITY[] = { 0x31, 0xC0, 0xC3 };
static constexpr uint8_t SKIP_CHARACTER_CHECK[] = { 0xEB, 0x52 };
static constexpr uint8_t KEEP_CARETS[] = { 0x90, 0x90 };

static void* Live_GetLocalClientName_s = nullptr;

static const char* signed_in_name(int controller)
{
    return (const char*)(g_base + s1_addr::online::liveUsers + LIVE_USER_STRIDE * (size_t)(int64_t)controller + LIVE_USER_NAME);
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
    const bool online_id = caller >= g_base + s1_addr::online::LiveNp_Requests && caller < g_base + s1_addr::online::LiveNp_Requests_end;

    if (controller == 0 && chosen[0] && !online_id)
        return chosen;

    return signed_in_name(controller);
}

static void set_dvar(const char* value)
{
    ((set_string_t)(g_base + s1_addr::console::Dvar_SetString))(g_dvar, value);
    str_copy(g_seen, sizeof(g_seen), value);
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
    char line[NAME_LENGTH + 16];

    snprintf(line, sizeof(line), "%s \"%s\"", NAME_DVAR, value);

    if (!console_config_set(NAME_DVAR, line))
        printf("[name] the name could not be saved to config.cfg\n");
}

static char g_clan_tag[LOCAL_PLAYERS][CLAN_TAG_SIZE] = {};
static volatile bool g_clan_pending[LOCAL_PLAYERS] = {};

static char* profile_clan_tag(int user)
{
    return (char*)(g_base + s1_addr::profile::gamerProfiles + PROFILE_STRIDE * (size_t)user + PROFILE_CLAN_TAG);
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

static void apply_clan_tag(int user, const char* tag)
{
    ((set_use_elite_tag_t)(g_base + s1_addr::profile::GamerProfile_SetUseEliteClanTag))(user, 0);
    str_copy(profile_clan_tag(user), CLAN_TAG_SIZE, tag);
    ((profile_save_t)(g_base + s1_addr::profile::GamerProfile_Save))(user);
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
    return profile_clan_tag(0);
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
        if (++g_default_clan_frames < DEFAULT_CLAN_DELAY || !(signed_in_name(0)[0]))
            return;

        g_default_clan_done = true;
        str_copy(g_clan_saved, sizeof(g_clan_saved), current_clan_tag());

        char folder[DEFAULT_CLAN_PATH];
        char marker[DEFAULT_CLAN_PATH];

        if (!data_user_folder(s1_user_id(), folder, sizeof(folder)) || snprintf(marker, sizeof(marker), "%s/%s", folder, DEFAULT_CLAN_MARKER) >= (int)sizeof(marker) || file_exists(marker))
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

void s1_clanname_show(int player)
{
    char tag[CLAN_TAG_SIZE];

    str_copy(tag, sizeof(tag), profile_clan_tag(player));
    console_reply("clanname", "clan tag of player %d is \"%s\", change it with clanname <tag> (up to %d characters)", player + 1, tag, (int)CLAN_TAG_SIZE - 1);
}

bool s1_clanname_value(char* out, size_t size)
{
    if (!s1_name_ready())
    {
        out[0] = 0;
        return true;
    }

    str_copy(out, size < CLAN_TAG_SIZE ? size : CLAN_TAG_SIZE, profile_clan_tag(0));
    return true;
}

void s1_clanname_set(int player, const char* typed)
{
    clan_tag_text(g_clan_tag[player], CLAN_TAG_SIZE, typed);
    __sync_synchronize();
    g_clan_pending[player] = true;
}

bool s1_name_ready()
{
    return g_ready;
}

void s1_name_frame()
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

        str_copy(g_seen, sizeof(g_seen), DEFAULT_NAME);
        __sync_synchronize();
        g_ready = true;
        return;
    }

    if (++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    char text[64];
    char next[NAME_LENGTH + 1];
    const char* const psn = signed_in_name(0);

    if (!iw_dvar_text(g_dvar, IW_DVAR_CURRENT, text, sizeof(text)))
        return;

    if (!strcmp(text, g_seen))
    {
        if (!g_slots[g_current][0] && psn[0] && strcmp(text, psn))
            set_dvar(psn);

        return;
    }

    str_copy(g_seen, sizeof(g_seen), text);
    keep_text(next, sizeof(next), text);

    if (!strcmp(next, psn) || !strcmp(next, DEFAULT_NAME))
        next[0] = 0;

    if (!strcmp(next, g_slots[g_current]))
        return;

    publish(next);
    save(next);

    if (!next[0] && psn[0])
        set_dvar(psn);
}

bool s1_name_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(Live_GetLocalClientName, g_base + s1_addr::online::Live_GetLocalClientName);

    const bool profanity = patch_code(g_base + s1_addr::online::Live_CheckProfanity, NOT_PROFANITY, sizeof(NOT_PROFANITY));
    const bool characters = patch_code(g_base + s1_addr::online::Keyboard_Update_characterCheck, SKIP_CHARACTER_CHECK, sizeof(SKIP_CHARACTER_CHECK));
    const bool carets = patch_code(g_base + s1_addr::profile::GamerProfile_CleanClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS));

    if (!profanity || !characters || !carets)
        printf("[name] text checks: profanity filter %s, keyboard character check %s, clan tag colors %s\n", profanity ? "off" : "FAILED", characters ? "off" : "FAILED", carets ? "kept" : "FAILED");

    if (!hooked)
        printf("[name] the local name lookup could not be hooked, the name dvar has no effect\n");

    return hooked;
}
