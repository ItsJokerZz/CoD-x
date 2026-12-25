#include "TITLES/T7/includes.hpp"

using profile_failed_t = uint8_t (*)(uintptr_t node);

static constexpr int FRAMES_BEFORE_START = 1800;
static constexpr int FRAMES_BETWEEN_TRIES = 300;
static constexpr int TRIES_MAX = 6;
static constexpr size_t BLOCK_STRIDE = 8288;
static constexpr size_t BLOCK_READY = 8282;
static constexpr size_t NODE_CONTROLLER = 20;
static constexpr size_t NODE_RESULT = 56;
static constexpr size_t NODE_DATA = 96;
static constexpr size_t NODE_SIZE = 128;
static constexpr size_t RESULT_STATUS = 80;
static constexpr size_t RESULT_SIZE = 128;
static constexpr size_t USER_SIGNIN = 48;
static constexpr uint32_t STATUS_UNAVAILABLE = 800;

struct player_t
{
    int  tries;
    bool done;
};

alignas(16) static uint8_t g_node[NODE_SIZE];
alignas(16) static uint8_t g_result[RESULT_SIZE];
static player_t g_players[LOCAL_PLAYERS] = {};
static int g_frames = 0;

static void run_default_profile(uintptr_t base, uintptr_t block, int controller)
{
    memset(g_node, 0, sizeof(g_node));
    memset(g_result, 0, sizeof(g_result));

    *(uint32_t*)(g_result + RESULT_STATUS) = STATUS_UNAVAILABLE;
    *(uint32_t*)(g_node + NODE_CONTROLLER) = (uint32_t)controller;
    *(uintptr_t*)(g_node + NODE_RESULT) = (uintptr_t)g_result;
    *(uintptr_t*)(g_node + NODE_DATA) = block;

    ((profile_failed_t)(base + t7_addr::account::PublicProfile_default))((uintptr_t)g_node);
}

static bool signed_in(uintptr_t base, int controller)
{
    const uintptr_t user = *(const uintptr_t*)(base + t7_addr::account::platformUsers + (uintptr_t)controller * sizeof(uintptr_t));

    return user && readable(user, USER_SIGNIN + sizeof(int32_t)) && *(const int32_t*)(user + USER_SIGNIN) > 0;
}

static void check_player(uintptr_t base, int controller)
{
    player_t& player = g_players[controller];

    if (player.done || !signed_in(base, controller))
        return;

    const uintptr_t block = base + t7_addr::account::PublicProfile_blocks + BLOCK_STRIDE * (size_t)controller;

    if (!readable(block, BLOCK_STRIDE))
        return;

    const volatile uint8_t* const ready = (const volatile uint8_t*)(block + BLOCK_READY);

    if (*ready)
    {
        player.done = true;
        return;
    }

    if (player.tries >= TRIES_MAX)
    {
        player.done = true;
        log_warning("identity", "The public profile of player %d is not ready, emblems and calling cards cannot be saved.", controller + 1);
        return;
    }

    ++player.tries;

    run_default_profile(base, block, controller);

    if (*ready)
        player.done = true;
}

void t7_identity_frame()
{
    if (++g_frames < FRAMES_BEFORE_START || g_frames % FRAMES_BETWEEN_TRIES)
        return;

    const uintptr_t base = (uintptr_t)get_base_address();

    for (int controller = 0; controller < LOCAL_PLAYERS; ++controller)
        check_player(base, controller);
}
