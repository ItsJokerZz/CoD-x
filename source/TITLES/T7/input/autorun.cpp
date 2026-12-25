#include "TITLES/T7/includes.hpp"

using exec_binding_t = void (*)(int32_t, int32_t, int32_t, float);

static constexpr int32_t LOCAL_CLIENTS = 2;
static constexpr int32_t KEYS = 256;
static constexpr int BIND_SLOTS = 2;
static constexpr int32_t BIND_COMMANDS = 64;
static constexpr uintptr_t KEY_STATES_SIZE = 0x100C;
static constexpr uintptr_t KEY_BINDING = 0x10;
static constexpr uintptr_t KEY_STRIDE = 16;
static constexpr uintptr_t KEY_DOWN_FLAG = 8;
static constexpr uintptr_t CLIENT_UI_SIZE = 0x1078;
static constexpr uintptr_t CLIENT_UI_CATCHERS = 4;
static constexpr uintptr_t CLIENT_UI_CONNECTION = 8;
static constexpr int32_t CATCH_MENUS = 0x18;
static constexpr int32_t CONNECTION_ACTIVE = 11;
static constexpr uintptr_t KBUTTONS_SIZE = 0x468;
static constexpr uintptr_t FORWARD_BUTTON = 48;
static constexpr uintptr_t BACK_BUTTON = 72;
static constexpr int32_t AUTOMOVE_KEY = 0x7FFF;
static constexpr int32_t SPRINT_TAP_KEY = 254;
static constexpr uint64_t DOUBLE_PRESS_US = 400ull * 1000;
static constexpr uint64_t SPRINT_TAP_US = 400ull * 1000;
static constexpr uint8_t STICK_FORWARD = 40;
static constexpr uint8_t STICK_FORWARD_RELEASED = 90;
static constexpr uint8_t STICK_BACK = 215;
static constexpr char AUTO_RUN_DVAR[] = "codx_autorun";
static constexpr char AUTO_MOVE_DVAR[] = "codx_automove";
static constexpr char SLIDE_CANCEL_DVAR[] = "codx_slidecancel";
static constexpr uintptr_t PS_SLIDE_TIME = 0x844;
static constexpr uintptr_t PS_SLIDE_FLAGS = 0x840;
static constexpr uintptr_t PS_COMMAND_TIME = 4;
static constexpr int32_t SLIDE_FLAG_OUT = 8;
static constexpr int32_t SLIDE_BODY_MAX_MS = 2000;
static constexpr uintptr_t HAND_QUEUED_ACTION = 0x18;
static constexpr int32_t QUEUED_RELOAD = 2;
static constexpr uint16_t ANIM_INDEX_MASK = 0x1FFF;
static constexpr int SLIDE_TRACKED = 8;
static constexpr uintptr_t PS_HAND_STATE = 0x54;
static constexpr uintptr_t HAND_STATE_SIZE = 0x1C;
static constexpr uintptr_t HAND_WEAPON_TIME = 0;
static constexpr uintptr_t HAND_WEAPON_DELAY = 4;
static constexpr uintptr_t HAND_WEAPON_STATE = 8;
static constexpr uintptr_t HAND_WEAPON_ANIM = 0x10;
static constexpr int HANDS = 2;
static constexpr int32_t WEAPON_READY = 0;
static constexpr int32_t RELOAD_STATE_FIRST = 12;
static constexpr int32_t RELOAD_STATE_LAST = 18;
static constexpr uint16_t ANIM_TOGGLE_KEEP = 0xE000;
static constexpr uint16_t ANIM_TOGGLE = 0x2000;
static constexpr uintptr_t PS_PM_TYPE = 8;
static constexpr int32_t PM_TYPE_ANIMATED_MAX = 9;
static constexpr uintptr_t PS_THIRD_PERSON = 0xBC;
static constexpr uintptr_t PS_THIRD_PERSON_INFO = 0xB574;
static constexpr uint8_t THIRD_PERSON_INFO_DEFAULT = 0x67;
static constexpr int THIRD_PERSON_CLEAR_CALLS = 120;
static constexpr char JUMP_HEIGHT_DVAR[] = "jump_height";
static constexpr int32_t JUMP_HEIGHT_DEFAULT = 39;
static constexpr int32_t JUMP_HEIGHT_MAX = 999;
static constexpr uintptr_t PM_STATE_TYPE = 684;
static constexpr uintptr_t PM_CLIENT_NUMBER = 688;
static constexpr int PM_STATE_TABLE_STRIDE = 18;
static constexpr int PM_STATE_UNARCHIVED = 15;
static constexpr uintptr_t UNARCHIVED_JUMP_HEIGHT = 376;
static constexpr int PM_STATE_TYPES = 4;
static constexpr char SPRINT_WORD[] = "sprint";
static constexpr char SPRINT_NAME[] = "+sprint";
static constexpr char BREATH_SPRINT_NAME[] = "+breath_sprint";
static constexpr char MATCH_EXCLUDED[] = "core_frontend";
static const char* const SPRINT_BLOCKERS[] = { "+speed_throw", "+toggleads_throw", "+attack", "+melee", "+melee_zoom", "+frag", "+smoke", "+reload", "+usereload", "+activate" };

struct kbutton_t
{
    int32_t  down[2];
    uint32_t downtime;
    uint32_t msec;
    uint8_t  active;
    uint8_t  was_pressed;
    uint8_t  reserved[2];
    float    value;
};

static_assert(sizeof(kbutton_t) == 24, "kbutton_t is 24 bytes");

struct autorun_t
{
    bool     moving;
    uint64_t last_sprint;
    uint64_t last_forward;
    bool     forward_held;
    bool     sprint_tapped;
    uint64_t sprint_tap_at;
};

static autorun_t g_autorun[LOCAL_CLIENTS] = {};
static bool g_third_person_forced[LOCAL_CLIENTS] = {};
static int g_third_person_clearing[LOCAL_CLIENTS] = {};
static uintptr_t g_slide_ps[SLIDE_TRACKED] = {};
static int32_t g_slide_start[SLIDE_TRACKED] = {};
static int g_slide_next = 0;
static uintptr_t g_jump_height_dvar = 0;
static int32_t g_jump_height_applied = JUMP_HEIGHT_DEFAULT;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static uint32_t frame_time()
{
    return *(const uint32_t*)(base() + t7_addr::input::frameTime);
}

static kbutton_t* button(int32_t lc, uintptr_t offset)
{
    return (kbutton_t*)(base() + t7_addr::input::kButtons + (uintptr_t)lc * KBUTTONS_SIZE + offset);
}

static uintptr_t client_ui(int32_t lc)
{
    return base() + t7_addr::client::clientUi + (uintptr_t)lc * CLIENT_UI_SIZE;
}

static bool in_menu(int32_t lc)
{
    return (*(const int32_t*)(client_ui(lc) + CLIENT_UI_CATCHERS) & CATCH_MENUS) != 0;
}

static bool playing(int32_t lc)
{
    const char* const map = (const char*)(base() + t7_addr::client::currentMap);

    return map[0] && strcmp(map, MATCH_EXCLUDED) && *(const int32_t*)(client_ui(lc) + CLIENT_UI_CONNECTION) == CONNECTION_ACTIVE;
}

static const char* command_name(int32_t index)
{
    if (index <= 0 || index >= BIND_COMMANDS)
        return "";

    const char* const name = ((const char* const*)(base() + t7_addr::input::padBindCommands))[index];

    return name ? name : "";
}

static int32_t sprint_command()
{
    int32_t fallback = 0;

    for (int32_t index = 1; index < BIND_COMMANDS; ++index)
    {
        const char* const name = command_name(index);

        if (!strcmp(name, SPRINT_NAME))
            return index;

        if (!fallback && !strcmp(name, BREATH_SPRINT_NAME))
            fallback = index;
    }

    return fallback;
}

static bool sprint_key(int32_t lc, int32_t key)
{
    for (int slot = 0; slot < BIND_SLOTS; ++slot)
    {
        const int32_t index = *(const int32_t*)(base() + t7_addr::input::keyStates + (uintptr_t)lc * KEY_STATES_SIZE + KEY_BINDING + (uintptr_t)key * KEY_STRIDE + sizeof(int32_t) * (uintptr_t)slot);
        const char* const name = command_name(index);

        if (name[0] == '+' && strstr(name, SPRINT_WORD))
            return true;
    }

    return false;
}

static bool action_held(int32_t lc)
{
    const uintptr_t keys = base() + t7_addr::input::keyStates + (uintptr_t)lc * KEY_STATES_SIZE;

    for (int32_t key = 1; key < KEYS; ++key)
    {
        if (!*(const int32_t*)(keys + (uintptr_t)key * KEY_STRIDE + KEY_DOWN_FLAG))
            continue;

        for (int slot = 0; slot < BIND_SLOTS; ++slot)
        {
            const char* const name = command_name(*(const int32_t*)(keys + KEY_BINDING + (uintptr_t)key * KEY_STRIDE + sizeof(int32_t) * (uintptr_t)slot));

            for (const char* const blocker : SPRINT_BLOCKERS)
                if (!strcmp(name, blocker))
                    return true;
        }
    }

    return false;
}

static bool held_by_player(const kbutton_t* held)
{
    return (held->down[0] && held->down[0] != AUTOMOVE_KEY) || (held->down[1] && held->down[1] != AUTOMOVE_KEY);
}

static void press_forward(int32_t lc)
{
    kbutton_t* const held = button(lc, FORWARD_BUTTON);

    held->value = 1.0f;

    if (held->down[0] == AUTOMOVE_KEY || held->down[1] == AUTOMOVE_KEY)
        return;

    if (!held->down[0])
        held->down[0] = AUTOMOVE_KEY;
    else if (!held->down[1])
        held->down[1] = AUTOMOVE_KEY;
    else
        return;

    if (held->active)
        return;

    held->downtime = frame_time();
    held->active = 1;
    held->was_pressed = 1;
}

static void release_forward(int32_t lc)
{
    kbutton_t* const held = button(lc, FORWARD_BUTTON);

    if (held->down[0] == AUTOMOVE_KEY)
        held->down[0] = 0;
    else if (held->down[1] == AUTOMOVE_KEY)
        held->down[1] = 0;
    else
        return;

    if (held->down[0] || held->down[1])
        return;

    held->active = 0;
    held->msec += frame_time() - held->downtime;
    held->value = 0.0f;
}

static void start_moving(int32_t lc)
{
    autorun_t& state = g_autorun[lc];

    state.moving = true;
    state.last_sprint = 0;
    state.last_forward = 0;
    press_forward(lc);
}

static void stop_moving(int32_t lc)
{
    autorun_t& state = g_autorun[lc];

    if (!state.moving)
        return;

    state.moving = false;
    state.last_sprint = 0;
    state.last_forward = 0;
    release_forward(lc);
}

static void exec_sprint(int32_t lc, bool down)
{
    const int32_t command = sprint_command();

    if (command)
        ((exec_binding_t)(base() + t7_addr::input::CL_ExecBinding))(lc, down ? command : command + 1, SPRINT_TAP_KEY, 1.0f);
}

void t7_autorun_key(int32_t lc, int32_t key, bool down, bool repeat)
{
    if (lc < 0 || lc >= LOCAL_CLIENTS || key <= 0 || key >= KEYS || !down || repeat)
        return;

    if (!t7_dvar_on(AUTO_MOVE_DVAR, false) || !playing(lc) || in_menu(lc) || !sprint_key(lc, key))
        return;

    autorun_t& state = g_autorun[lc];
    const uint64_t now = sceKernelGetProcessTime();

    if (state.moving)
    {
        stop_moving(lc);
        return;
    }

    if (state.last_sprint && now - state.last_sprint <= DOUBLE_PRESS_US)
    {
        start_moving(lc);
        return;
    }

    state.last_sprint = now;
}

static void forward_input(int32_t lc, autorun_t& state, uint64_t now)
{
    const int player = t7_user_controller_of(lc);
    const uint8_t stick = input_left_stick_y(player);
    const bool key_forward = held_by_player(button(lc, FORWARD_BUTTON));
    const bool forward = key_forward || stick <= STICK_FORWARD;
    const bool released = !key_forward && stick >= STICK_FORWARD_RELEASED;
    const bool back = stick >= STICK_BACK || held_by_player(button(lc, BACK_BUTTON));

    if (state.moving && back)
    {
        stop_moving(lc);
        state.forward_held = forward;
        return;
    }

    if (forward && !state.forward_held)
    {
        state.forward_held = true;

        if (state.moving)
            stop_moving(lc);
        else if (t7_dvar_on(AUTO_MOVE_DVAR, false) && state.last_forward && now - state.last_forward <= DOUBLE_PRESS_US)
            start_moving(lc);
        else
            state.last_forward = now;
    }
    else if (released)
    {
        state.forward_held = false;
    }
}

static void auto_sprint(int32_t lc, autorun_t& state, uint64_t now)
{
    if (state.sprint_tapped)
    {
        exec_sprint(lc, false);
        state.sprint_tapped = false;
        return;
    }

    if (!t7_dvar_on(AUTO_RUN_DVAR, false))
        return;

    const bool forward = state.moving || held_by_player(button(lc, FORWARD_BUTTON)) || input_left_stick_y(t7_user_controller_of(lc)) <= STICK_FORWARD;

    if (!forward || now - state.sprint_tap_at < SPRINT_TAP_US || action_held(lc))
        return;

    state.sprint_tap_at = now;
    state.sprint_tapped = true;
    exec_sprint(lc, true);
}

void t7_autorun_frame()
{
    const uint64_t now = sceKernelGetProcessTime();

    if (!g_jump_height_dvar)
    {
        uintptr_t dvar = t7_dvar_find(JUMP_HEIGHT_DVAR);

        if (!dvar)
            dvar = t7_dvar_register_int(JUMP_HEIGHT_DVAR, JUMP_HEIGHT_DEFAULT, 0, JUMP_HEIGHT_MAX);

        g_jump_height_dvar = dvar;
    }

    for (int32_t lc = 0; lc < LOCAL_CLIENTS; ++lc)
    {
        autorun_t& state = g_autorun[lc];

        if (!playing(lc))
        {
            stop_moving(lc);

            if (state.sprint_tapped)
            {
                exec_sprint(lc, false);
                state.sprint_tapped = false;
            }

            state.forward_held = false;
            continue;
        }

        if (state.moving && !t7_dvar_on(AUTO_MOVE_DVAR, false))
            stop_moving(lc);

        if (in_menu(lc))
            continue;

        forward_input(lc, state, now);
        auto_sprint(lc, state, now);

        if (state.moving)
            press_forward(lc);
    }
}

int32_t t7_slide_time(uintptr_t ps)
{
    return ps ? *(const int32_t*)(ps + PS_SLIDE_TIME) : 0;
}

static int32_t* slide_start_of(uintptr_t ps)
{
    for (int i = 0; i < SLIDE_TRACKED; ++i)
        if (g_slide_ps[i] == ps)
            return &g_slide_start[i];

    const int slot = g_slide_next++ % SLIDE_TRACKED;

    g_slide_ps[slot] = ps;
    g_slide_start[slot] = 0;
    return &g_slide_start[slot];
}

void t7_slide_cancel_reload(uintptr_t ps, int32_t slide_before)
{
    if (!ps || !t7_dvar_on(SLIDE_CANCEL_DVAR, false))
        return;

    const int32_t slide_after = *(const int32_t*)(ps + PS_SLIDE_TIME);
    const int32_t flags = *(const int32_t*)(ps + PS_SLIDE_FLAGS);
    const int32_t now = *(const int32_t*)(ps + PS_COMMAND_TIME);
    int32_t* const start = slide_start_of(ps);

    if (slide_after && slide_after != slide_before && !(flags & SLIDE_FLAG_OUT))
        *start = slide_after;

    const int32_t since = now - *start;
    const bool body = *start && slide_after == *start && since > -SLIDE_BODY_MAX_MS && since < SLIDE_BODY_MAX_MS;
    const bool out = (flags & SLIDE_FLAG_OUT) != 0;

    if (!body && !out)
        return;

    for (int hand = 0; hand < HANDS; ++hand)
    {
        const uintptr_t state = ps + PS_HAND_STATE + HAND_STATE_SIZE * (uintptr_t)hand;
        int32_t* const weapon_state = (int32_t*)(state + HAND_WEAPON_STATE);
        int32_t* const queued = (int32_t*)(state + HAND_QUEUED_ACTION);

        if (*queued == QUEUED_RELOAD)
            *queued = 0;

        if (*weapon_state < RELOAD_STATE_FIRST || *weapon_state > RELOAD_STATE_LAST)
            continue;

        *(int32_t*)(state + HAND_WEAPON_TIME) = 0;
        *(int32_t*)(state + HAND_WEAPON_DELAY) = 0;
        *weapon_state = WEAPON_READY;

        if (*(const int32_t*)(ps + PS_PM_TYPE) > PM_TYPE_ANIMATED_MAX)
            continue;

        uint16_t* const anim = (uint16_t*)(state + HAND_WEAPON_ANIM);

        if (*anim & ANIM_INDEX_MASK)
            *anim = (uint16_t)((*anim & ANIM_TOGGLE_KEEP) ^ ANIM_TOGGLE);
    }
}

void t7_third_person_apply(uintptr_t ps)
{
    if (!ps)
        return;

    const int32_t entity = *(const int32_t*)ps;

    if (entity < 0 || entity >= LOCAL_CLIENTS)
        return;

    const uintptr_t dvar = *(const uintptr_t*)(base() + t7_addr::client::dvarThirdPerson);
    const char* const text = t7_dvar_checked(dvar);
    const bool wanted = text && atoi(text) != 0;
    uint8_t* const flag = (uint8_t*)(ps + PS_THIRD_PERSON);
    uint8_t* const info = (uint8_t*)(ps + PS_THIRD_PERSON_INFO);

    if (wanted)
    {
        *flag = 1;
        g_third_person_clearing[entity] = 0;

        if (!*info)
            *info = THIRD_PERSON_INFO_DEFAULT;

        g_third_person_forced[entity] = true;
        return;
    }

    if (g_third_person_forced[entity])
    {
        g_third_person_forced[entity] = false;
        g_third_person_clearing[entity] = THIRD_PERSON_CLEAR_CALLS;
    }

    if (g_third_person_clearing[entity] <= 0)
        return;

    --g_third_person_clearing[entity];
    *flag = 0;
}

using unarchived_state_t = uintptr_t (*)(int32_t);

void t7_jump_height_apply(uintptr_t pm)
{
    if (!pm || !g_jump_height_dvar)
        return;

    const char* const text = t7_dvar_checked(g_jump_height_dvar);
    const int32_t wanted = text ? atoi(text) : JUMP_HEIGHT_DEFAULT;

    if (wanted == JUMP_HEIGHT_DEFAULT && g_jump_height_applied == JUMP_HEIGHT_DEFAULT)
        return;

    const uint8_t type = *(const uint8_t*)(pm + PM_STATE_TYPE);

    if (type >= PM_STATE_TYPES)
        return;

    const unarchived_state_t lookup = *(const unarchived_state_t*)(base() + t7_addr::server::pmoveStateTables + sizeof(uintptr_t) * (uintptr_t)(PM_STATE_TABLE_STRIDE * type + PM_STATE_UNARCHIVED));

    if (!lookup)
        return;

    const uintptr_t state = lookup(*(const int32_t*)(pm + PM_CLIENT_NUMBER));

    if (!state)
        return;

    *(uint16_t*)(state + UNARCHIVED_JUMP_HEIGHT) = wanted == JUMP_HEIGHT_DEFAULT ? 0 : (uint16_t)wanted;

    g_jump_height_applied = wanted;
}
