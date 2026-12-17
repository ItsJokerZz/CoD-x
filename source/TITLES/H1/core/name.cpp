#include "TITLES/H1/includes.hpp"

static constexpr char NAME_DVAR[] = "name";
static constexpr char DEFAULT_NAME[] = "Unknown Soldier";
static constexpr size_t NAME_LENGTH = 31;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;
static constexpr size_t LIVE_USER_STRIDE = 144;
static constexpr size_t LIVE_USER_NAME = 5;
static constexpr size_t LIVE_USER_NAME_SIZE = 32;

static constexpr size_t PROFILE_STRIDE = 4336;
static constexpr size_t PROFILE_CLAN_TAG = 678;
static constexpr size_t PROFILE_USE_ELITE_TAG = 683;
static constexpr size_t CLAN_TAG_SIZE = 5;
static constexpr int PROFILE_SAVE_NOW = 1;

using profile_save_t = void (*)(int user, int now);
using profile_update_dvars_t = void (*)(int user);

static constexpr uint8_t KEEP_CARETS[] = { 0x90, 0x90 };
static constexpr uint8_t NOT_PROFANITY[] = { 0x31, 0xC0, 0xC3 };
static constexpr uint8_t SKIP_CHARACTER_CHECK[] = { 0xEB, 0x4B };

static uintptr_t g_base = 0;
static char g_slots[2][NAME_LENGTH + 1] = {};
static volatile int g_current = 0;
static char g_seen[64] = {};
static uintptr_t g_dvar = 0;
static volatile bool g_ready = false;
static int g_frames = 0;
static char g_psn_published[LIVE_USER_NAME_SIZE] = {};

static void* CL_BuildUserinfo_s = nullptr;

static char* signed_in_name(int controller)
{
    return (char*)(g_base + h1_addr::online::liveUsers + LIVE_USER_STRIDE * (size_t)controller + LIVE_USER_NAME);
}

static unsigned g_lobby_refresh = 0;

static void refresh_lobby()
{
    char command[48];

    snprintf(command, sizeof(command), "xupdatepartystate\nset codx_lobby_refresh %u\n", ++g_lobby_refresh);
    iw_cbuf_add(command);
}

static void publish(const char* text)
{
    const int next = 1 - g_current;

    str_copy(g_slots[next], sizeof(g_slots[next]), text);
    __sync_synchronize();
    g_current = next;
}

static uint64_t CL_BuildUserinfo_d(HOOK_ARGS)
{
    const char* const chosen = g_slots[g_current];

    if (!chosen[0])
        return ((hook_passthrough_t)CL_BuildUserinfo_s)(HOOK_FORWARD);

    char* const psn = signed_in_name(0);
    char saved[LIVE_USER_NAME_SIZE];

    memcpy(saved, psn, sizeof(saved));
    str_copy(psn, LIVE_USER_NAME_SIZE, chosen);

    const uint64_t result = ((hook_passthrough_t)CL_BuildUserinfo_s)(HOOK_FORWARD);

    memcpy(psn, saved, sizeof(saved));
    return result;
}

static char g_clan_tag[LOCAL_PLAYERS][CLAN_TAG_SIZE] = {};
static volatile bool g_clan_pending[LOCAL_PLAYERS] = {};

static uint8_t* profile(int user)
{
    return (uint8_t*)(g_base + h1_addr::profile::gamerProfiles + PROFILE_STRIDE * (size_t)user);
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
    uint8_t* const data = profile(user);

    data[PROFILE_USE_ELITE_TAG] = 0;
    memset(data + PROFILE_CLAN_TAG, 0, CLAN_TAG_SIZE);
    str_copy((char*)(data + PROFILE_CLAN_TAG), CLAN_TAG_SIZE, tag);
    ((profile_update_dvars_t)(g_base + h1_addr::profile::GamerProfile_UpdateSystemDvars))(user);
    ((profile_save_t)(g_base + h1_addr::profile::GamerProfile_Save))(user, PROFILE_SAVE_NOW);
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
    return (const char*)(profile(0) + PROFILE_CLAN_TAG);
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

        if (!data_user_folder(h1_user_id(), folder, sizeof(folder)) || snprintf(marker, sizeof(marker), "%s/%s", folder, DEFAULT_CLAN_MARKER) >= (int)sizeof(marker) || file_exists(marker))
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

static char g_clan_published[CLAN_TAG_SIZE] = {};
static bool g_clan_published_once = false;

static void clan_publish_frame()
{
    char tag[CLAN_TAG_SIZE];
    char command[CLAN_LINE_SIZE + 32];
    size_t used = 0;

    for (const char* at = current_clan_tag(); *at && used + 1 < sizeof(tag); ++at)
        if (*at != '"' && *at != ';' && *at != '\\')
            tag[used++] = *at;

    tag[used] = 0;

    if (g_clan_published_once && !strcmp(tag, g_clan_published))
        return;

    g_clan_published_once = true;
    str_copy(g_clan_published, sizeof(g_clan_published), tag);
    snprintf(command, sizeof(command), "set codx_clan_tag \"%s\"\n", tag);
    iw_cbuf_add(command);
    refresh_lobby();
}

void h1_clanname_show(int player)
{
    char tag[CLAN_TAG_SIZE];

    str_copy(tag, sizeof(tag), (const char*)(profile(player) + PROFILE_CLAN_TAG));
    console_reply("clanname", "clan tag of player %d is \"%s\", change it with clanname <tag> (up to %d characters)", player + 1, tag, (int)CLAN_TAG_SIZE - 1);
}

bool h1_clanname_value(char* out, size_t size)
{
    if (!h1_name_ready())
    {
        out[0] = 0;
        return true;
    }

    str_copy(out, size < CLAN_TAG_SIZE ? size : CLAN_TAG_SIZE, (const char*)(profile(0) + PROFILE_CLAN_TAG));
    return true;
}

void h1_clanname_set(int player, const char* typed)
{
    clan_tag_text(g_clan_tag[player], CLAN_TAG_SIZE, typed);
    __sync_synchronize();
    g_clan_pending[player] = true;
}

static void set_dvar(const char* value)
{
    h1_dvar_set_string(NAME_DVAR, value);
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

static constexpr size_t PARTY_MEMBERS = 18;
static constexpr size_t PARTY_MEMBER_STRIDE = 656;
static constexpr size_t PARTY_MEMBER_NAME = 376;
static constexpr size_t PARTY_MEMBER_NAME_SIZE = 32;

static char g_party_written[PARTY_MEMBER_NAME_SIZE] = {};

static void party_name_frame()
{
    const char* const psn = signed_in_name(0);

    if (!psn[0])
        return;

    const char* const chosen = g_slots[g_current];
    const char* const wanted = chosen[0] ? chosen : psn;
    static const uintptr_t parties[] = { h1_addr::online::g_partyData, h1_addr::online::g_lobbyData };

    for (uintptr_t party : parties)
    {
        for (size_t member = 0; member < PARTY_MEMBERS; ++member)
        {
            char* const name = (char*)(g_base + party + PARTY_MEMBER_STRIDE * member + PARTY_MEMBER_NAME);

            if (!name[0] || !strcmp(name, wanted))
                continue;

            if (strcmp(name, psn) && (!g_party_written[0] || strcmp(name, g_party_written)))
                continue;

            memset(name, 0, PARTY_MEMBER_NAME_SIZE);
            str_copy(name, PARTY_MEMBER_NAME_SIZE, wanted);
        }
    }

    str_copy(g_party_written, sizeof(g_party_written), wanted);
}

void h1_name_frame()
{
    if (g_ready)
    {
        default_clan_frame();
        clan_frame();
        clan_publish_frame();
        party_name_frame();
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
    char psn[LIVE_USER_NAME_SIZE];

    str_copy(psn, sizeof(psn), signed_in_name(0));

    if (psn[0] && strcmp(psn, g_psn_published))
    {
        char line[LIVE_USER_NAME_SIZE + 32];

        str_copy(g_psn_published, sizeof(g_psn_published), psn);
        snprintf(line, sizeof(line), "set codx_psn_name \"%s\"\n", psn);
        iw_cbuf_add(line);
    }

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
    refresh_lobby();

    if (!next[0] && psn[0])
        set_dvar(psn);
}

bool h1_name_ready()
{
    return g_ready;
}

static uintptr_t local_member_name(hook_context_t* context)
{
    const char* const chosen = g_slots[g_current];
    const char* const name = (const char*)context->r15;
    const char* const psn = signed_in_name(0);
    static int logged = 0;

    if (logged < 6)
    {
        ++logged;
        printf("[name] lobby name lookup saw \"%s\", psn \"%s\", chosen \"%s\"\n", name ? name : "(null)", psn, chosen);
    }

    if (chosen[0] && name && psn[0] && !strcmp(name, psn))
    {
        context->r15 = (uint64_t)chosen;
        context->rax = strlen(chosen);
    }

    return 0;
}

bool h1_name_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool hooked = HOOK(CL_BuildUserinfo, g_base + h1_addr::online::CL_BuildUserinfo);

    if (!hook_mid("Lobby_GetMemberName", g_base + h1_addr::online::Lobby_GetMemberName_push, local_member_name))
        printf("[name] the lobby name lookup could not be hooked, the lobby shows the PSN name\n");
    const bool profanity = patch_code(g_base + h1_addr::online::Live_CheckProfanity, NOT_PROFANITY, sizeof(NOT_PROFANITY));
    const bool characters = patch_code(g_base + h1_addr::online::Keyboard_Update_characterCheck, SKIP_CHARACTER_CHECK, sizeof(SKIP_CHARACTER_CHECK));

    const bool carets = patch_code(g_base + h1_addr::profile::SetAndEnableCustomClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::SetAndEnableCustomClanTag_caretCheck2, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::ClearCustomClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::GamerProfile_CleanClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS))
        && patch_code(g_base + h1_addr::profile::GamerProfile_LoadClanTag_caretCheck, KEEP_CARETS, sizeof(KEEP_CARETS));

    if (!profanity || !characters || !carets)
        printf("[name] text checks: profanity filter %s, keyboard character check %s, clan tag colors %s\n", profanity ? "off" : "FAILED", characters ? "off" : "FAILED", carets ? "kept" : "FAILED");

    if (!hooked)
        printf("[name] the userinfo builder could not be hooked, the name dvar has no effect\n");

    return hooked;
}
