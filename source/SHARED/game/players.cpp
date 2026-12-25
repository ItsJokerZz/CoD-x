#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/game/clan.hpp"
#include "SHARED/game/name.hpp"
#include "SHARED/game/players.hpp"
#include "SHARED/game/requests.hpp"
#include "SHARED/game/users.hpp"
#include "SHARED/console/bridge.hpp"

struct saved_player_t
{
    std::string name;
    std::string tag;
    bool        tagged;
};

static constexpr int SECOND = 1;
static constexpr size_t LIVE_XUID = 40;
static constexpr size_t XUID_TEXT = 17;
static constexpr size_t PATH_BUFFER = 256;
static constexpr uint64_t XUID_SEED = 0xCBF29CE484222325ull;
static constexpr uint64_t XUID_PRIME = 0x100000001B3ull;
static constexpr char XUID_SALT[] = "CoD-x second player";
static constexpr char SECOND_DVAR[] = "codx_second_controller";
static constexpr char NAME_KEY[] = "name";
static constexpr char CLAN_KEY[] = "clanname";

static int g_second = -1;
static uint32_t g_second_user = 0;
static bool g_published = false;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static bool in_range(int controller)
{
    return controller >= 0 && controller < IW_CONTROLLERS;
}

static uint32_t gamepad_user(int controller)
{
    const int32_t user = *(const int32_t*)(base() + g_iw->gamepadTable + g_iw->gamepad_stride * (size_t)controller + g_iw->gamepad_user);

    return user > 0 ? (uint32_t)user : 0;
}

static uint8_t* live_user(int controller)
{
    return (uint8_t*)(base() + g_iw->liveUsers + g_iw->live_stride * (size_t)controller);
}

static int controller_of_client(int client, int skip)
{
    const int32_t* const clients = (const int32_t*)(base() + g_iw->controllerClients);

    for (int controller = 0; controller < IW_CONTROLLERS; ++controller)
        if (controller != skip && clients[controller] == client)
            return controller;

    return -1;
}

int iw_player_controller(int player)
{
    const int mapped = controller_of_client(0, -1);
    const int first = mapped < 0 ? 0 : mapped;

    if (player != SECOND)
        return first;

    const int second = controller_of_client(SECOND, first);

    return second >= 0 && gamepad_user(second) ? second : -1;
}

int iw_controller_player(int controller)
{
    if (!in_range(controller))
        return -1;

    if (controller == iw_player_controller(0))
        return 0;

    return controller == iw_player_controller(SECOND) ? SECOND : -1;
}

uint32_t iw_controller_user(int controller)
{
    if (!in_range(controller))
        return 0;

    if (controller == iw_player_controller(0))
        return iw_user_id();

    const uint32_t user = gamepad_user(controller);

    return user == iw_user_id() ? 0 : user;
}

bool iw_controller_ready(int controller)
{
    return in_range(controller) && gamepad_user(controller) && *(const int32_t*)live_user(controller) > 0;
}

int iw_player_of_user(int32_t user)
{
    const int second = iw_player_controller(SECOND);

    return second >= 0 && user > 0 && gamepad_user(second) == (uint32_t)user ? SECOND : 0;
}

int iw_console_player()
{
    return console_player() == SECOND && iw_player_controller(SECOND) >= 0 ? SECOND : 0;
}

bool iw_player_config(int player, char* out, size_t size)
{
    if (player != SECOND)
        return iw_user_config(out, size);

    return iw_user_file_of(iw_controller_user(iw_player_controller(SECOND)), CONSOLE_CONFIG_FILE, out, size);
}

uint64_t iw_user_xuid(uint32_t user, const char* salt)
{
    if (!user)
        return 0;

    uint64_t hash = XUID_SEED;

    for (const char* at = salt; *at; ++at)
        hash = (hash ^ (uint8_t)*at) * XUID_PRIME;

    for (size_t i = 0; i < sizeof(user); ++i)
        hash = (hash ^ (uint8_t)(user >> (8 * i))) * XUID_PRIME;

    return hash ? hash : XUID_PRIME;
}

static void fill_xuids()
{
    if (!g_iw->live_xuid_fill)
        return;

    const int first = iw_player_controller(0);
    const uint64_t taken = *(const uint64_t*)(live_user(first) + LIVE_XUID);

    for (int controller = 0; controller < IW_CONTROLLERS; ++controller)
    {
        if (controller == first || !iw_controller_ready(controller))
            continue;

        uint8_t* const live = live_user(controller);
        uint64_t* const xuid = (uint64_t*)(live + LIVE_XUID);

        if (*xuid && *xuid != taken)
            continue;

        *xuid = iw_user_xuid(gamepad_user(controller), XUID_SALT);

        if (g_iw->live_xuid_text)
            snprintf((char*)live + g_iw->live_xuid_text, XUID_TEXT, "%08x%08x", (uint32_t)(*xuid >> 32), (uint32_t)*xuid);
    }
}

static void read_saved(const console_args_t& args, void* user)
{
    saved_player_t* const saved = (saved_player_t*)user;

    if (args.argc < 2)
        return;

    if (str_equals_nocase(console_arg(args, 0), NAME_KEY))
        saved->name = console_arg(args, 1);

    if (str_equals_nocase(console_arg(args, 0), CLAN_KEY))
    {
        saved->tag = console_arg(args, 1);
        saved->tagged = true;
    }
}

static void second_changed()
{
    char value[8];

    snprintf(value, sizeof(value), "%d", g_second);
    iw_request_publish(SECOND_DVAR, value);

    if (g_second < 0)
    {
        iw_name_joined(SECOND, "");
        iw_clan_left(SECOND);
        return;
    }

    char path[PATH_BUFFER];
    saved_player_t saved = {};

    if (iw_player_config(SECOND, path, sizeof(path)))
        console_config_each(path, read_saved, &saved);
    else
        log_warning("users", "player 2 has no PlayStation user of their own, nothing is saved for them");

    iw_name_joined(SECOND, saved.name.c_str());
    iw_clan_joined(SECOND, saved.tagged ? saved.tag.c_str() : nullptr);
    log_info("users", "player 2 joined on controller %d as %s", g_second + 1, g_iw->online_name(g_second));
}

void iw_players_frame()
{
    if (!iw_console_ready() || !iw_name_ready() || !iw_user_id())
        return;

    fill_xuids();

    const int second = iw_player_controller(SECOND);
    const uint32_t user = second >= 0 ? iw_controller_user(second) : 0;

    if (g_published && second == g_second && user == g_second_user)
        return;

    const bool left = second < 0 && g_second >= 0;

    g_published = true;
    g_second = second;
    g_second_user = user;
    second_changed();

    if (left)
        log_info("users", "player 2 left");
}
