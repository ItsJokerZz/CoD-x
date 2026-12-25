#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/name.hpp"
#include "SHARED/game/clan.hpp"
#include "SHARED/game/players.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/console/dvars.hpp"

using set_string_t = void (*)(uintptr_t dvar, const char* value);

static constexpr char NAME_DVAR[] = "name";
static constexpr size_t NAME_LENGTH = 31;
static constexpr size_t NAME_TEXT = 64;
static constexpr size_t PATH_BUFFER = 256;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;

struct chosen_t
{
    char         slots[2][NAME_LENGTH + 1];
    volatile int current;
};

static chosen_t g_chosen[LOCAL_PLAYERS] = {};
static char g_seen[NAME_TEXT] = {};
static uintptr_t g_dvar = 0;
static volatile bool g_ready = false;
static int g_frames = 0;

static void publish(int player, const char* text)
{
    chosen_t& chosen = g_chosen[player];
    const int next = 1 - chosen.current;

    str_copy(chosen.slots[next], sizeof(chosen.slots[next]), text);
    __sync_synchronize();
    chosen.current = next;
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

static void save(int player, const char* value)
{
    char path[PATH_BUFFER];
    char line[NAME_LENGTH + 16];

    snprintf(line, sizeof(line), "%s \"%s\"", NAME_DVAR, value);

    const bool known = iw_player_config(player, path, sizeof(path));
    const bool saved = known ? console_config_set_in(path, NAME_DVAR, line) : player == 0 && console_config_set(NAME_DVAR, line);

    if (!saved)
        log_warning("name", "the name could not be saved to config.cfg");
}

bool iw_name_ready()
{
    return g_ready;
}

const char* iw_name_chosen(int player)
{
    return g_chosen[player].slots[g_chosen[player].current];
}

const char* iw_name_for(int controller)
{
    const int player = iw_controller_player(controller);

    return player < 0 ? "" : iw_name_chosen(player);
}

void iw_name_joined(int player, const char* name)
{
    char clean[NAME_LENGTH + 1];

    keep_text(clean, sizeof(clean), name);
    publish(player, clean);

    if (clean[0] && g_iw->name_changed)
        g_iw->name_changed();
}

static void set_second(const char* typed)
{
    char next[NAME_LENGTH + 1];
    const int player = 1;
    const char* const online = g_iw->online_name(iw_player_controller(player));

    keep_text(next, sizeof(next), typed);

    if (!strcmp(next, online))
        next[0] = 0;

    publish(player, next);
    save(player, next);

    if (g_iw->name_changed)
        g_iw->name_changed();

    log_info("name", "name of player %d is now \"%s\"", player + 1, next[0] ? next : online);
}

bool iw_name_typed(const char* command)
{
    if (iw_console_player() != 1)
        return false;

    console_args_t args;

    if (!console_tokenize(command, &args) || args.argc < 1)
        return false;

    const char* const word = console_arg(args, 0);
    const int at = str_equals_nocase(word, "set") || str_equals_nocase(word, "seta") ? 1 : 0;

    if (args.argc <= at || !str_equals_nocase(console_arg(args, at), NAME_DVAR))
        return false;

    if (args.argc > at + 1)
    {
        char typed[CONSOLE_LINE_MAX];

        if (console_join(args, at + 1, typed, sizeof(typed)))
            set_second(typed);

        return true;
    }

    const console_reply_t reply;
    const int player = iw_console_player();
    const char* const chosen = iw_name_chosen(player);
    const char* const online = g_iw->online_name(iw_player_controller(player));

    log_info("name", "\"name\" is: \"%s^7\" default: \"%s^7\"", chosen[0] ? chosen : online, online);
    return true;
}

void iw_name_show(const char* name)
{
    if (!g_dvar)
        return;

    if (g_iw->Dvar_SetString)
        ((set_string_t)((uintptr_t)get_base_address() + g_iw->Dvar_SetString))(g_dvar, name);
    else
        iw_set_dvar(NAME_DVAR, name);

    str_copy(g_seen, sizeof(g_seen), name);
}

static void start()
{
    if (!iw_console_ready())
        return;

    g_dvar = iw_dvar_find(NAME_DVAR);

    if (!g_dvar)
        return;

    if (g_iw->default_name)
        str_copy(g_seen, sizeof(g_seen), g_iw->default_name);
    else
        iw_dvar_text(g_dvar, IW_DVAR_CURRENT, g_seen, sizeof(g_seen));

    __sync_synchronize();
    g_ready = true;
}

static void check()
{
    char text[NAME_TEXT];
    char next[NAME_LENGTH + 1];
    char online[NAME_TEXT];

    str_copy(online, sizeof(online), g_iw->online_name(iw_player_controller(0)));

    if (!iw_dvar_text(g_dvar, IW_DVAR_CURRENT, text, sizeof(text)))
        return;

    if (!strcmp(text, g_seen))
    {
        if (g_iw->default_name && !iw_name_chosen()[0] && online[0] && strcmp(text, online))
            iw_name_show(online);

        return;
    }

    str_copy(g_seen, sizeof(g_seen), text);
    keep_text(next, sizeof(next), text);

    if (!strcmp(next, online) || (g_iw->default_name && !strcmp(next, g_iw->default_name)))
        next[0] = 0;

    if (!strcmp(next, iw_name_chosen()))
        return;

    publish(0, next);
    save(0, next);

    if (g_iw->name_changed)
        g_iw->name_changed();

    if (!next[0] && online[0])
        iw_name_show(online);

    log_info("name", "name is now \"%s\"", next[0] ? next : online);
}

bool iw_name_frame()
{
    if (!g_ready)
    {
        start();
        return false;
    }

    iw_clan_frame();

    if (++g_frames % FRAMES_BETWEEN_CHECKS == 0)
        check();

    return true;
}
