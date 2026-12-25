#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

using clan_get_t = const char* (*)(uint32_t controller);
using clan_set_t = void (*)(uint32_t controller, const char* text);
using model_find_t = uint64_t (*)(uint64_t root, const char* name, uint64_t create, uint64_t flags);
using model_set_t = uint64_t (*)(uint64_t model, const char* text);

static constexpr char CLAN_COMMAND[] = "clanname";
static constexpr char CLAN_MODEL[] = "clanTag";
static constexpr size_t CLAN_LENGTH = 4;
static constexpr int FRAMES_BETWEEN_CHECKS = 30;
static constexpr int ATTEMPTS_MAX = 20;
static constexpr uint64_t MODEL_MASK = 0xFFFF;

static char g_pending[LOCAL_PLAYERS][CLAN_LENGTH + 1] = {};
static bool g_wants[LOCAL_PLAYERS] = {};
static int g_attempts[LOCAL_PLAYERS] = {};
static int g_frames = 0;
static char g_current[LOCAL_PLAYERS][CLAN_LENGTH + 1] = {};
static volatile int g_current_lock = 0;
static char g_carry[LOCAL_PLAYERS][CLAN_LENGTH + 1] = {};
static char g_seen[LOCAL_PLAYERS][CLAN_LENGTH + 1] = {};
static int32_t g_mode = -1;
static int g_mode_checks = 0;
static constexpr int MODE_SETTLE_CHECKS = 5;

static void current_tag(uintptr_t base, int controller, char* out, size_t capacity)
{
    const char* const tag = ((clan_get_t)(base + t7_addr::account::LiveStats_GetClanTagText))((uint32_t)controller);

    name_filter(out, capacity, tag && readable((uintptr_t)tag, 1) ? tag : "", CLAN_LENGTH, false);
}

static void show(uintptr_t base, int controller, const char* text)
{
    const uintptr_t table = base + t7_addr::account::uiControllerModels + (size_t)controller * sizeof(uint16_t);

    if (!readable(table, sizeof(uint16_t)))
        return;

    const uint64_t root = *(const uint16_t*)table;

    if (!root || root == MODEL_MASK)
        return;

    const uint64_t model = ((model_find_t)(base + t7_addr::account::UI_FindModel))(root, CLAN_MODEL, 0, 0) & MODEL_MASK;

    if (model)
        ((model_set_t)(base + t7_addr::account::UI_SetModelString))(model, text);
}

void t7_clanname_set(int player, const char* typed)
{
    name_filter(g_pending[player], sizeof(g_pending[player]), typed, CLAN_LENGTH, false);
    g_wants[player] = true;
    g_attempts[player] = 0;
    str_copy(g_carry[player], sizeof(g_carry[player]), g_pending[player]);
}

void t7_clanname_get(int player, char* out, size_t size)
{
    current_tag((uintptr_t)get_base_address(), player, out, size);
}

bool t7_clanname_current(int controller, char* out, size_t size)
{
    if (!out || !size)
        return false;

    out[0] = 0;

    if (controller < 0 || controller >= LOCAL_PLAYERS)
        return false;

    spin_lock(&g_current_lock);
    str_copy(out, size, g_current[controller]);
    spin_unlock(&g_current_lock);

    return out[0] != 0;
}

static void remember_current(uintptr_t base)
{
    for (int controller = 0; controller < LOCAL_PLAYERS; ++controller)
    {
        char tag[CLAN_LENGTH + 1] = "";

        if (controller == 0 || t7_user_id(controller))
            current_tag(base, controller, tag, sizeof(tag));

        spin_lock(&g_current_lock);
        str_copy(g_current[controller], sizeof(g_current[controller]), tag);
        spin_unlock(&g_current_lock);
    }
}

static void carry_across_modes(uintptr_t base)
{
    const int32_t mode = *(const int32_t*)(base + t7_addr::console::sessionModeState) & t7_cmd::SESSION_MODE_BITS;

    if (mode != g_mode)
    {
        g_mode = mode;
        g_mode_checks = 0;
    }

    if (mode == t7_cmd::SESSION_MODE_NONE)
        return;

    const bool settled = ++g_mode_checks > MODE_SETTLE_CHECKS;

    for (int controller = 0; controller < LOCAL_PLAYERS; ++controller)
    {
        if (g_wants[controller] || (controller != 0 && !t7_user_id(controller)))
            continue;

        char tag[CLAN_LENGTH + 1];

        spin_lock(&g_current_lock);
        str_copy(tag, sizeof(tag), g_current[controller]);
        spin_unlock(&g_current_lock);

        if (!settled)
        {
            if (tag[0])
                str_copy(g_carry[controller], sizeof(g_carry[controller]), tag);

            str_copy(g_seen[controller], sizeof(g_seen[controller]), tag);
            continue;
        }

        if (strcmp(tag, g_seen[controller]))
        {
            str_copy(g_seen[controller], sizeof(g_seen[controller]), tag);
            str_copy(g_carry[controller], sizeof(g_carry[controller]), tag);
            continue;
        }

        if (!tag[0] && g_carry[controller][0])
        {
            str_copy(g_pending[controller], sizeof(g_pending[controller]), g_carry[controller]);
            g_wants[controller] = true;
            g_attempts[controller] = 0;
        }
    }
}

void t7_clanname_frame()
{
    if (++g_frames % FRAMES_BETWEEN_CHECKS)
        return;

    const uintptr_t base = (uintptr_t)get_base_address();

    remember_current(base);
    carry_across_modes(base);

    for (int controller = 0; controller < LOCAL_PLAYERS; ++controller)
    {
        if (!g_wants[controller])
            continue;

        char stat[CLAN_LENGTH + 1];

        current_tag(base, controller, stat, sizeof(stat));

        if (!strcmp(stat, g_pending[controller]))
        {
            g_wants[controller] = false;
            show(base, controller, stat);
            log_strict(CLAN_COMMAND, "clan tag of player %d is \"%s\"", controller + 1, stat);

            continue;
        }

        ((clan_set_t)(base + t7_addr::account::LiveStats_SetClanTagText))((uint32_t)controller, g_pending[controller]);

        if (++g_attempts[controller] >= ATTEMPTS_MAX)
        {
            g_wants[controller] = false;

            const console_reply_t reply;

            log_warning(CLAN_COMMAND, "The clan tag \"%s\" was not accepted.", g_pending[controller]);
        }
    }
}
