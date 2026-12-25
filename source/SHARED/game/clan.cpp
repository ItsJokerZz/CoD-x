#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/clan.hpp"
#include "SHARED/game/name.hpp"
#include "SHARED/game/players.hpp"
#include "SHARED/game/users.hpp"

static constexpr char CLAN_KEY[] = "clanname";
static constexpr char DEFAULT_MARKER[] = "clan_default";
static constexpr size_t PATH_BUFFER = 256;
static constexpr size_t LINE_SIZE = 32;
static constexpr int DEFAULT_DELAY = 600;
static constexpr int JOIN_DELAY = 120;
static constexpr int SAVE_CHECK = 60;

static char g_tags[LOCAL_PLAYERS][IW_CLAN_SIZE] = {};
static volatile bool g_pending[LOCAL_PLAYERS] = {};
static char g_saved[LOCAL_PLAYERS][IW_CLAN_SIZE] = {};
static char g_joined_tag[IW_CLAN_SIZE] = {};
static bool g_has_joined_tag = false;
static bool g_default_done[LOCAL_PLAYERS] = {};
static int g_frames[LOCAL_PLAYERS] = {};

static void clean_text(char* out, size_t size, const char* text)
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

static void apply_frame()
{
    for (int user = 0; user < LOCAL_PLAYERS; ++user)
    {
        const int controller = iw_player_controller(user);

        if (!g_pending[user] || controller < 0)
            continue;

        __sync_synchronize();
        g_iw->clan_tag_apply(controller, g_tags[user]);
        g_pending[user] = false;
        log_info("clanname", "clan tag of player %d is now \"%s\"", user + 1, g_tags[user]);
    }
}

static const char* tag_of(int player)
{
    const int controller = iw_player_controller(player);

    return g_iw->clan_tag(controller < 0 ? 0 : controller);
}

static void save_tag(int player, const char* tag)
{
    char line[LINE_SIZE];
    char path[PATH_BUFFER];

    str_copy(g_saved[player], IW_CLAN_SIZE, tag);
    snprintf(line, sizeof(line), "%s \"%s\"", CLAN_KEY, tag);

    const bool saved = player ? iw_player_config(player, path, sizeof(path)) && console_config_set_in(path, CLAN_KEY, line) : console_config_set(CLAN_KEY, line);

    if (!saved)
        log_warning("clanname", "the clan tag could not be saved to config.cfg");
}

static void set_tag(int player, const char* tag)
{
    str_copy(g_tags[player], IW_CLAN_SIZE, tag);
    __sync_synchronize();
    g_pending[player] = true;
}

static void set_default(int player)
{
    char folder[PATH_BUFFER];
    char marker[PATH_BUFFER];

    str_copy(g_saved[player], IW_CLAN_SIZE, tag_of(player));

    if (player && g_has_joined_tag)
    {
        str_copy(g_saved[player], IW_CLAN_SIZE, g_joined_tag);
        set_tag(player, g_joined_tag);
        return;
    }

    if (!data_user_folder(iw_controller_user(iw_player_controller(player)), folder, sizeof(folder)) || snprintf(marker, sizeof(marker), "%s/%s", folder, DEFAULT_MARKER) >= (int)sizeof(marker) || file_exists(marker))
        return;

    set_tag(player, IW_CLAN_DEFAULT);
    save_tag(player, IW_CLAN_DEFAULT);
    file_write(marker, "1", 1);
}

static void save_frame(int player)
{
    if (!g_default_done[player])
    {
        if (++g_frames[player] < (player ? JOIN_DELAY : DEFAULT_DELAY) || !g_iw->profile_ready())
            return;

        g_default_done[player] = true;
        set_default(player);
        return;
    }

    if (g_pending[player] || ++g_frames[player] % SAVE_CHECK)
        return;

    char tag[IW_CLAN_SIZE];

    str_copy(tag, sizeof(tag), tag_of(player));

    if (strcmp(tag, g_saved[player]))
        save_tag(player, tag);
}

void iw_clan_joined(int player, const char* tag)
{
    g_has_joined_tag = tag != nullptr;
    clean_text(g_joined_tag, sizeof(g_joined_tag), tag ? tag : "");
    g_pending[player] = false;
    g_default_done[player] = false;
    g_frames[player] = 0;
}

void iw_clan_left(int player)
{
    g_pending[player] = false;
}

void iw_clan_frame()
{
    save_frame(0);

    if (iw_player_controller(1) >= 0)
        save_frame(1);

    apply_frame();
}

void iw_clan_show(int player)
{
    char tag[IW_CLAN_SIZE];

    str_copy(tag, sizeof(tag), tag_of(player));
    log_info("clanname", "\"clanname\" is: \"%s^7\" default: \"%s^7\"", tag, IW_CLAN_DEFAULT);
}

bool iw_clan_value(char* out, size_t size)
{
    if (!iw_name_ready())
    {
        out[0] = 0;
        return true;
    }

    str_copy(out, size < IW_CLAN_SIZE ? size : IW_CLAN_SIZE, tag_of(iw_console_player()));
    return true;
}

void iw_clan_set(int player, const char* typed)
{
    clean_text(g_tags[player], IW_CLAN_SIZE, typed);
    __sync_synchronize();
    g_pending[player] = true;
}
