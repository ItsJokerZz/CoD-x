#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
static constexpr char MOVE_REPLY[] = "CODX_MOVE ";
static constexpr size_t PS_COMMAND_TIME = 4;
static constexpr size_t PS_ORIGIN = 48;
static constexpr size_t PS_VELOCITY = 60;
static constexpr size_t PS_GRAVITY = 196;
static constexpr size_t PS_VIEWANGLES = 792;
static constexpr size_t PM_SERVER_TIME = 8;
static constexpr size_t PM_CMD_MOVES = 0x40;
static constexpr float MILLISECONDS = 1000.0f;
static constexpr float NOCLIP_SPEED = 400.0f;
static constexpr float MOVE_SCALE = 127.0f;
static constexpr float PI = 3.14159265f;
static constexpr float DEGREES_TO_RADIANS = PI / 180.0f;
static constexpr float MAX_STEP_SECONDS = 0.1f;

move_mode_t g_move[CLIENT_SLOTS] = {};

static move_mode_t g_move_mirror[CLIENT_SLOTS] = {};
static move_mode_t g_move_sent[CLIENT_SLOTS] = {};
static void* PmoveSingle_s = nullptr;

static float sine(float x)
{
    while (x > PI)
        x -= 2.0f * PI;

    while (x < -PI)
        x += 2.0f * PI;

    const float x2 = x * x;

    return x * (1.0f - x2 / 6.0f * (1.0f - x2 / 20.0f * (1.0f - x2 / 42.0f * (1.0f - x2 / 72.0f * (1.0f - x2 / 110.0f)))));
}

static float cosine(float x)
{
    return sine(x + PI / 2.0f);
}

static void fly_velocity(uintptr_t ps, const int8_t* moves, float* out)
{
    const float* const angles = (const float*)(ps + PS_VIEWANGLES);
    const float pitch = angles[0] * DEGREES_TO_RADIANS;
    const float yaw = angles[1] * DEGREES_TO_RADIANS;
    const float forward_amount = moves[0] / MOVE_SCALE;
    const float right_amount = moves[1] / MOVE_SCALE;
    const float up_amount = moves[2] / MOVE_SCALE;
    const float forward[3] = { cosine(pitch) * cosine(yaw), cosine(pitch) * sine(yaw), -sine(pitch) };
    const float right[3] = { sine(yaw), -cosine(yaw), 0.0f };

    for (int i = 0; i < 3; ++i)
        out[i] = (forward[i] * forward_amount + right[i] * right_amount) * NOCLIP_SPEED;

    out[2] += up_amount * NOCLIP_SPEED;
}

static uint64_t PmoveSingle_d(HOOK_ARGS)
{
    const uintptr_t pm = (uintptr_t)a1;
    const uintptr_t ps = pm ? *(const uintptr_t*)pm : 0;
    const int entity = ps ? *(const int32_t*)ps : -1;
    const int32_t slide_before = t7_slide_time(ps);

    t7_jump_height_apply(pm);

    const move_mode_t mode = entity < 0 || entity >= CLIENT_SLOTS ? MOVE_NORMAL : server_running() ? g_move[entity] : g_move_mirror[entity];

    if (mode == MOVE_NORMAL)
    {
        const uint64_t result = ((hook_passthrough_t)PmoveSingle_s)(HOOK_FORWARD);

        t7_slide_cancel_reload(ps, slide_before);
        t7_third_person_apply(ps);
        return result;
    }

    const int32_t start = *(const int32_t*)(ps + PS_COMMAND_TIME);
    const int32_t end = *(const int32_t*)(pm + PM_SERVER_TIME);
    float seconds = (float)(end - start) / MILLISECONDS;

    if (seconds < 0.0f || seconds > MAX_STEP_SECONDS)
        seconds = 0.0f;

    const int8_t* const moves = (const int8_t*)(pm + PM_CMD_MOVES);
    float* const origin = (float*)(ps + PS_ORIGIN);
    float* const velocity = (float*)(ps + PS_VELOCITY);
    float wish[3];

    fly_velocity(ps, moves, wish);
    *(int32_t*)(ps + PS_GRAVITY) = 0;

    if (mode == MOVE_UFO)
    {
        memcpy(velocity, wish, sizeof(wish));

        const uint64_t result = ((hook_passthrough_t)PmoveSingle_s)(HOOK_FORWARD);

        memcpy(velocity, wish, sizeof(wish));
        t7_slide_cancel_reload(ps, slide_before);
        t7_third_person_apply(ps);
        return result;
    }

    float before[3];

    memcpy(before, origin, sizeof(before));

    const uint64_t result = ((hook_passthrough_t)PmoveSingle_s)(HOOK_FORWARD);

    fly_velocity(ps, moves, wish);

    for (int i = 0; i < 3; ++i)
    {
        origin[i] = before[i] + wish[i] * seconds;
        velocity[i] = 0.0f;
    }

    t7_slide_cancel_reload(ps, slide_before);
    t7_third_person_apply(ps);
    return result;
}

void send_move_state(int entity)
{
    if (g_move_sent[entity] == g_move[entity])
        return;

    const uintptr_t clients = *(const uintptr_t*)game_offset(t7_addr::server::svsClients);

    if (!clients)
        return;

    ((send_command_t)game_offset(t7_addr::server::SV_GameSendServerCommand))(clients + SERVER_CLIENT_SIZE * (uintptr_t)entity, 0, "%c \"%c%s%d %d\"", GAME_MESSAGE, LITERAL_TEXT,
        MOVE_REPLY, entity, (int)g_move[entity]);
    g_move_sent[entity] = g_move[entity];
}

void clear_move_mirror()
{
    memset(g_move_mirror, 0, sizeof(g_move_mirror));
}

bool move_install()
{
    return HOOK(PmoveSingle, game_offset(t7_addr::server::PmoveSingle));
}
}

using namespace t7_cmd;

bool t7_cheats_server_reply(const char* text)
{
    const char* const at = text ? strstr(text, MOVE_REPLY) : nullptr;

    if (!at)
        return false;

    int entity = -1;
    int mode = 0;

    if (sscanf(at + sizeof(MOVE_REPLY) - 1, "%d %d", &entity, &mode) == 2 && entity >= 0 && entity < CLIENT_SLOTS && mode >= MOVE_NORMAL && mode <= MOVE_UFO)
        g_move_mirror[entity] = (move_mode_t)mode;

    return true;
}
