#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/console/bridge.hpp"
#include "SHARED/ui/draw.hpp"
#include "SHARED/input/keys.hpp"
#include "SHARED/input/kbm.hpp"
#include <libime.h>
#include <math.h>

using cl_exec_binding_t = void (*)(int client, int binding, int key, int time);
using controller_t = int (*)(int client);
using lui_begin_event_t = uint8_t (*)(int client, const char* name, uintptr_t state);
using lui_set_number_t = void (*)(const char* name, int value, uintptr_t state);
using lui_end_event_t = void (*)(uintptr_t state);
using key_assignment_t = int (*)(int client, const char* command, char* out, uint32_t gamepad);
using key_name_t = const char* (*)(int key, int localized, int gamepad);
using show_keyboard_t = void (*)(int controller, const char* title, const char* initial, int limit, int verify, int type, uintptr_t callback);
using keyboard_callback_t = void (*)(int client, int success, const char* text);
using client_of_controller_t = int (*)(int controller);
using error_message_t = void (*)(const char* text);
using open_menu_t = void (*)(int client, const char* menu, int popup, int a, int b);
using lua_native_t = int (*)(uintptr_t L);
using char_event_t = void (*)(int client, int character);
using lui_set_string_t = void (*)(const char* name, const char* value, uintptr_t state);

static constexpr int CLIENT = 0;
static constexpr char IME_MODULE[] = "libSceIme.sprx";
static constexpr uint64_t RETRY_US = 2000000;
static constexpr uint64_t CAPTURE_TIMEOUT_US = 10000000;
static constexpr int MOUSE_RECORDS = 16;
static constexpr int MOUSE_BUTTONS = 5;
static constexpr int MOUSE_USERS_FRAMES = 120;
static constexpr int REFRESH_DELAY = 3;
static constexpr size_t PLAYER_BINDS = 300;
static constexpr size_t PLAYER_BIND_SIZE = 12;
static constexpr int PAD_KEYS_END = 32;
static constexpr uint64_t CURSOR_EVENT_US = 100000;
static constexpr char CURSOR_MATERIAL[] = "ui_cursor";
static constexpr float CURSOR_DRAW_SIZE = 96.0f;
static constexpr float CURSOR_TIP_X = 30.0f / 64.0f;
static constexpr size_t CATCHERS = 108;
static constexpr uint32_t CATCHER_UI = 0x50;
static constexpr size_t KBUTTONS_STRIDE = 680;
static constexpr size_t KBUTTON_SIZE = 20;
static constexpr size_t KBUTTON_DOWN_SECOND = 4;
static constexpr size_t KBUTTON_DOWNTIME = 8;
static constexpr size_t KBUTTON_MSEC = 12;
static constexpr size_t KBUTTON_ACTIVE = 16;
static constexpr size_t KBUTTON_WAS_PRESSED = 17;
static constexpr uint8_t CA_FROZEN = 0x8;
static constexpr size_t CONNECTION_STATE = 112;
static constexpr int32_t CONNECTION_ACTIVE = 5;
static constexpr int32_t STANCE_STAND = 0;
static constexpr int32_t STANCE_CROUCH = 1;
static constexpr int32_t STANCE_PRONE = 2;
static constexpr int BIND_COMMANDS = 43;
static constexpr int BIND_LAST_HELD = 38;
static constexpr int BIND_ADS = 13;
static constexpr int BIND_TOGGLESCORES = 42;
static constexpr float CAP_SCALE = 0.001f;
static constexpr float DEFAULT_SENSITIVITY = 5.0f;
static constexpr float DEFAULT_ANGLE_SCALE = 0.022f;
static constexpr char CAPTURE_DVAR[] = "codx_kbm_capture";
static constexpr char CAPTURE_CLEAR[] = "set codx_kbm_capture \"\"\n";
static constexpr char MOUSE_USED[] = "set codx_kbm_mouse \"1\"\n";
static constexpr size_t ASSIGNMENT_SIZE = 128;
static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_VALUE_SIZE = 16;
static constexpr size_t LUA_VALUE_NUMBER = 8;
static constexpr int LUA_TNUMBER = 3;
static constexpr size_t LUA_VALUE_BOOLEAN = 8;
static constexpr int LUA_TBOOLEAN = 1;
static constexpr const char* PROMPT_EVENTS[] = { "refresh_button_helper", "refresh_button_background" };
static constexpr int ASSIGNMENT_MAX = 2;
static constexpr size_t VK_TEXT_SIZE = 256;
static constexpr size_t VK_STATE_SIZE = 32;
static constexpr int VK_OPEN_FRAMES = 30;
static constexpr char VK_RESULT_DVAR[] = "codx_vk_result";
static constexpr char VK_TEXT_DVAR[] = "codx_vk_text";
static constexpr char VK_DVARS[] = "set codx_vk_result \"\"\nset codx_vk_text \"\"\nset codx_lua_kbm \"\"\n";
static constexpr char VK_OPEN[] = "open";
static constexpr char VK_WAIT[] = "wait";
static constexpr char VK_OK[] = "ok";
static constexpr char VK_INVALID_TEXT[] = "MENU_INVALIDCHARS";
static constexpr char VK_INVALID_MENU[] = "error_popmenu_party";
static constexpr uint64_t VK_ALLOWED_LOW = 0xF7FFFFDB00000000ull;
static constexpr uint64_t VK_ALLOWED_HIGH = 0x6BFFFFFFC3FFFFFFull;
static constexpr int VK_HIGH_FIRST = 65;
static constexpr size_t LUI_CLIENT_STRIDE = 44;
static constexpr size_t LUI_TEXT_EDIT = 40;
static constexpr int32_t LUI_NO_TEXT_EDIT = -2;
static constexpr char KBM_ACTIVE_ON[] = "set codx_kbm_active \"1\"\n";
static constexpr char KBM_ACTIVE_OFF[] = "set codx_kbm_active \"0\"\n";
static constexpr int PROMPT_REFRESH_DELAY = 2;

static constexpr int KEY_TAB = 9;
static constexpr int KEY_ENTER = 13;
static constexpr int KEY_ESCAPE = 27;
static constexpr int KEY_SPACE = 32;
static constexpr int KEY_BACKSPACE = 127;
static constexpr int KEY_CAPSLOCK = 151;
static constexpr int KEY_PAUSE = 153;
static constexpr int KEY_UP = 154;
static constexpr int KEY_DOWN = 155;
static constexpr int KEY_LEFT = 156;
static constexpr int KEY_RIGHT = 157;
static constexpr int KEY_ALT = 158;
static constexpr int KEY_CTRL = 159;
static constexpr int KEY_SHIFT = 160;
static constexpr int KEY_INS = 161;
static constexpr int KEY_DEL = 162;
static constexpr int KEY_PGDN = 163;
static constexpr int KEY_PGUP = 164;
static constexpr int KEY_HOME = 165;
static constexpr int KEY_END = 166;
static constexpr int KEY_F1 = 167;
static constexpr int KEY_KP_HOME = 182;
static constexpr int KEY_KP_UP = 183;
static constexpr int KEY_KP_PGUP = 184;
static constexpr int KEY_KP_LEFT = 185;
static constexpr int KEY_KP_5 = 186;
static constexpr int KEY_KP_RIGHT = 187;
static constexpr int KEY_KP_END = 188;
static constexpr int KEY_KP_DOWN = 189;
static constexpr int KEY_KP_PGDN = 190;
static constexpr int KEY_KP_ENTER = 191;
static constexpr int KEY_KP_INS = 192;
static constexpr int KEY_KP_DEL = 193;
static constexpr int KEY_KP_SLASH = 194;
static constexpr int KEY_KP_MINUS = 195;
static constexpr int KEY_KP_PLUS = 196;
static constexpr int KEY_KP_NUMLOCK = 197;
static constexpr int KEY_KP_STAR = 198;
static constexpr int KEY_KP_EQUALS = 199;
static constexpr int KEY_MOUSE1 = 200;
static constexpr int KEY_MWHEELDOWN = 205;
static constexpr int KEY_MWHEELUP = 206;

static constexpr int PAD_A = 1;
static constexpr int PAD_B = 2;
static constexpr int PAD_ALT1 = 3;
static constexpr int PAD_ALT2 = 4;
static constexpr int PAD_LEFT_SHOULDER = 5;
static constexpr int PAD_RIGHT_SHOULDER = 6;
static constexpr int PAD_START = 14;
static constexpr int PAD_SELECT = 15;
static constexpr int PAD_LEFT_TRIGGER = 18;
static constexpr int PAD_RIGHT_TRIGGER = 19;
static constexpr int PAD_UP = 20;
static constexpr int PAD_DOWN = 21;
static constexpr int PAD_LEFT = 22;
static constexpr int PAD_RIGHT = 23;

static constexpr uint16_t HID_A = 0x04;
static constexpr uint16_t HID_Z = 0x1D;
static constexpr uint16_t HID_1 = 0x1E;
static constexpr uint16_t HID_9 = 0x26;
static constexpr uint16_t HID_F1 = 0x3A;
static constexpr uint16_t HID_F12 = 0x45;

struct hid_key_t
{
    uint16_t hid;
    int key;
};

static const hid_key_t HID_KEYS[] = {
    { 0x27, '0' }, { 0x28, KEY_ENTER }, { 0x29, KEY_ESCAPE }, { 0x2A, KEY_BACKSPACE }, { 0x2B, KEY_TAB }, { 0x2C, KEY_SPACE },
    { 0x2D, '-' }, { 0x2E, '=' }, { 0x2F, '[' }, { 0x30, ']' }, { 0x31, '\\' }, { 0x32, '\\' }, { 0x33, ';' }, { 0x34, '\'' },
    { 0x35, '`' }, { 0x36, ',' }, { 0x37, '.' }, { 0x38, '/' }, { 0x39, KEY_CAPSLOCK }, { 0x48, KEY_PAUSE },
    { 0x49, KEY_INS }, { 0x4A, KEY_HOME }, { 0x4B, KEY_PGUP }, { 0x4C, KEY_DEL }, { 0x4D, KEY_END }, { 0x4E, KEY_PGDN },
    { 0x4F, KEY_RIGHT }, { 0x50, KEY_LEFT }, { 0x51, KEY_DOWN }, { 0x52, KEY_UP },
    { 0x53, KEY_KP_NUMLOCK }, { 0x54, KEY_KP_SLASH }, { 0x55, KEY_KP_STAR }, { 0x56, KEY_KP_MINUS }, { 0x57, KEY_KP_PLUS },
    { 0x58, KEY_KP_ENTER }, { 0x59, KEY_KP_END }, { 0x5A, KEY_KP_DOWN }, { 0x5B, KEY_KP_PGDN }, { 0x5C, KEY_KP_LEFT },
    { 0x5D, KEY_KP_5 }, { 0x5E, KEY_KP_RIGHT }, { 0x5F, KEY_KP_HOME }, { 0x60, KEY_KP_UP }, { 0x61, KEY_KP_PGUP },
    { 0x62, KEY_KP_INS }, { 0x63, KEY_KP_DEL }, { 0x67, KEY_KP_EQUALS },
    { 0xE0, KEY_CTRL }, { 0xE1, KEY_SHIFT }, { 0xE2, KEY_ALT }, { 0xE4, KEY_CTRL }, { 0xE5, KEY_SHIFT }, { 0xE6, KEY_ALT }
};

enum action_kind_t : uint8_t
{
    ACTION_NONE,
    ACTION_UI,
    ACTION_HOLD,
    ACTION_PRESS,
    ACTION_MOVE,
    ACTION_CHAT,
    ACTION_CHAT_TEAM,
    ACTION_CONSOLE,
    ACTION_EXEC,
    ACTION_STANCE,
    ACTION_TOGGLE_ADS
};

enum stance_mode_t : int16_t
{
    STANCE_TOGGLE_CROUCH,
    STANCE_TOGGLE_PRONE,
    STANCE_GO_CROUCH,
    STANCE_GO_PRONE,
    STANCE_HOLD_CROUCH,
    STANCE_HOLD_PRONE
};

struct stance_bind_t
{
    const char* name;
    stance_mode_t mode;
};

static const stance_bind_t STANCES[] = {
    { "+togglecrouch", STANCE_TOGGLE_CROUCH },
    { "togglecrouch", STANCE_TOGGLE_CROUCH },
    { "toggleprone", STANCE_TOGGLE_PRONE },
    { "gocrouch", STANCE_GO_CROUCH },
    { "goprone", STANCE_GO_PRONE },
    { "+movedown", STANCE_HOLD_CROUCH },
    { "+prone", STANCE_HOLD_PRONE }
};

struct action_t
{
    action_kind_t kind;
    int16_t value;
};

struct alias_t
{
    const char* name;
    const char* target;
};

static const alias_t ALIASES[] = {
    { "+reload", "+usereload" },
    { "+activate", "+usereload" },
    { "+toggleads_throw", "+speed_throw" },
    { "+toggleads", "+speed_throw" },
    { "+togglecrouch", "+stance" },
    { "togglecrouch", "+stance" },
    { "toggleprone", "+stance" },
    { "+prone", "+stance" },
    { "+movedown", "+stance" },
    { "+sprint", "+breath_sprint" },
    { "+holdbreath", "+breath_sprint" }
};

struct move_t
{
    const char* name;
    int16_t button;
};

static const move_t MOVES[] = {
    { "+left", 0 },
    { "+right", 1 },
    { "+forward", 2 },
    { "+back", 3 },
    { "+lookup", 4 },
    { "+lookdown", 5 },
    { "+moveleft", 6 },
    { "+moveright", 7 },
    { "+strafe", 8 }
};

static uintptr_t g_base = 0;
static bool g_started = false;
static bool g_ui = false;
static int32_t g_mouse_users[SCE_USER_SERVICE_MAX_LOGIN_USERS] = {};
static int g_mouse_user_count = 0;
static int g_mouse_users_wait = 0;
static int32_t g_mouse_from = SCE_USER_SERVICE_USER_ID_INVALID;
static bool g_keyboard_open = false;
static bool g_keyboard_reopen = false;
static bool g_keyboard_failed = false;
static uint64_t g_keyboard_retry = 0;
static bool g_mouse = false;
static bool g_mouse_used = false;
static uint32_t g_buttons = 0;
static float g_cursor_x = -1.0f;
static float g_cursor_y = -1.0f;
static bool g_cursor_dirty = false;
static bool g_shift = false;
static bool g_cursor_moved = false;
static bool g_cursor_visible = false;
static uint64_t g_cursor_sent_at = 0;
static void* g_cursor_material = nullptr;
static action_t g_held[IW_KEY_COUNT] = {};
static bool g_swallowed[IW_KEY_COUNT] = {};
static uintptr_t g_capture_dvar = 0;
static uint64_t g_capture_since = 0;
static int g_refresh_in = 0;
static uintptr_t g_sensitivity = 0;
static uintptr_t g_accel = 0;
static uintptr_t g_pitch_scale = 0;
static uintptr_t g_yaw_scale = 0;
static uintptr_t g_freelook = 0;
static bool g_kbm_last = false;
static uint32_t g_pad_seen = 0;
static bool g_kbm_pressed = false;
static uint32_t g_press_seen = 0;
static uintptr_t g_vk_callback = 0;
static int g_vk_controller = 0;
static bool g_vk_verify = false;
static int g_vk_serial = 0;
static int g_vk_wait = 0;
static int g_vk_limit = 0;
static int g_vk_type = 0;
static char g_vk_title[VK_TEXT_SIZE];
static char g_vk_initial[VK_TEXT_SIZE];
static uintptr_t g_vk_result_dvar = 0;
static uintptr_t g_vk_text_dvar = 0;
static int g_prompt_refresh_in = 0;
static void* Key_GetCommandAssignmentInternal_s = nullptr;
static void* Sys_ShowKeyboard_s = nullptr;
static void* scePadSetVibration_s = nullptr;

static int scePadSetVibration_d(int32_t handle, const uint8_t* motors)
{
    if (g_kbm_last && motors)
    {
        const uint8_t still[2] = { 0, 0 };
        return ((int (*)(int32_t, const uint8_t*))scePadSetVibration_s)(handle, still);
    }

    return ((int (*)(int32_t, const uint8_t*))scePadSetVibration_s)(handle, motors);
}
static void* IsGamepadEnabled_s = nullptr;
static bool g_prompts_kbm = false;

static uint64_t now_us()
{
    return sceKernelGetProcessTime();
}

static void cbuf(const char* text)
{
    iw_cbuf_add(text);
}

static void key_event(int key, bool down)
{
    g_iw->kbm.key_event(key, down);
}

static void exec_binding(int binding, int key)
{
    ((cl_exec_binding_t)(g_base + g_iw->CL_ExecBinding))(CLIENT, binding, key, 0);
}

static int controller_index()
{
    if (g_iw->kbm.controller_index)
        return g_iw->kbm.controller_index();

    return ((controller_t)(g_base + g_iw->CL_ControllerIndexFromClientNum))(CLIENT);
}

static int bind_commands()
{
    return g_iw->kbm.bind_commands ? g_iw->kbm.bind_commands : BIND_COMMANDS;
}

static int bind_last_held()
{
    return g_iw->kbm.bind_last_held ? g_iw->kbm.bind_last_held : BIND_LAST_HELD;
}

static int bind_togglescores()
{
    return g_iw->kbm.bind_togglescores ? g_iw->kbm.bind_togglescores : BIND_TOGGLESCORES;
}

static bool lui_event(uintptr_t state, const char* name, int controller, bool immediate, bool dispatch_children)
{
    if (g_iw->kbm.lui_event)
        return g_iw->kbm.lui_event(name, controller, immediate, dispatch_children);

    if (((lui_begin_event_t)(g_base + g_iw->LUI_BeginEvent))(CLIENT, name, state) != 1)
        return false;

    if (controller >= 0)
        ((lui_set_number_t)(g_base + g_iw->LUI_SetTableInt))("controller", controller, state);

    if (immediate)
        ((lui_set_number_t)(g_base + g_iw->LUI_SetTableBool))("immediate", 1, state);

    if (dispatch_children)
        ((lui_set_number_t)(g_base + g_iw->LUI_SetTableBool))("dispatchChildren", 1, state);

    ((lui_end_event_t)(g_base + g_iw->LUI_EndEvent))(state);
    return true;
}

static uint32_t catchers()
{
    return *(const uint32_t*)(g_base + g_iw->clientUIActives + g_iw->kbm.catchers_stride * CLIENT + CATCHERS);
}

static bool text_edit_active()
{
    const int controller = controller_index();

    return *(const int32_t*)(g_base + g_iw->luiClients + LUI_CLIENT_STRIDE * (size_t)controller + LUI_TEXT_EDIT) != LUI_NO_TEXT_EDIT;
}

static void char_event(uint32_t character)
{
    if (!g_iw->CL_CharEvent)
        return;

    ((char_event_t)(g_base + g_iw->CL_CharEvent))(CLIENT, (int)character);
}

static int hid_key(uint16_t hid)
{
    if (hid >= HID_A && hid <= HID_Z)
        return 'a' + (hid - HID_A);

    if (hid >= HID_1 && hid <= HID_9)
        return '1' + (hid - HID_1);

    if (hid >= HID_F1 && hid <= HID_F12)
        return KEY_F1 + (hid - HID_F1);

    for (const hid_key_t& entry : HID_KEYS)
    {
        if (entry.hid == hid)
            return entry.key;
    }

    return 0;
}

static uint8_t* kbutton(int button)
{
    return (uint8_t*)(g_base + g_iw->kButtons + KBUTTONS_STRIDE * CLIENT + KBUTTON_SIZE * (size_t)button);
}

static void kbutton_down(int button, int key)
{
    uint8_t* const b = kbutton(button);
    int32_t* const down = (int32_t*)b;
    int32_t* const second = (int32_t*)(b + KBUTTON_DOWN_SECOND);

    if (*down == key || *second == key)
        return;

    if (!*down)
        *down = key;
    else if (!*second)
        *second = key;
    else
        return;

    if (b[KBUTTON_ACTIVE])
        return;

    *(int32_t*)(b + KBUTTON_DOWNTIME) = *(const int32_t*)(g_base + g_iw->frameTime);
    b[KBUTTON_ACTIVE] = 1;
    b[KBUTTON_WAS_PRESSED] = 1;
}

static void kbutton_up(int button, int key)
{
    uint8_t* const b = kbutton(button);
    int32_t* const down = (int32_t*)b;
    int32_t* const second = (int32_t*)(b + KBUTTON_DOWN_SECOND);

    if (*down == key)
        *down = 0;
    else if (*second == key)
        *second = 0;
    else
        return;

    if (*down || *second)
        return;

    const int32_t time = *(const int32_t*)(g_base + g_iw->frameTime);
    int32_t* const msec = (int32_t*)(b + KBUTTON_MSEC);

    b[KBUTTON_ACTIVE] = 0;
    *msec += time ? time - *(const int32_t*)(b + KBUTTON_DOWNTIME) : *(const int32_t*)(g_base + g_iw->frameMsec) / 2;
}

static bool g_ads_toggled = false;
static int g_ads_key = 0;

static action_t resolve(const char* command)
{
    if (!strcasecmp(command, "+toggleads_throw") || !strcasecmp(command, "+toggleads"))
        return { ACTION_TOGGLE_ADS, 0 };

    for (const stance_bind_t& stance : STANCES)
    {
        if (!strcasecmp(command, stance.name))
            return { ACTION_STANCE, stance.mode };
    }

    for (const alias_t& alias : ALIASES)
    {
        if (!strcasecmp(command, alias.name))
        {
            command = alias.target;
            break;
        }
    }

    for (const move_t& move : MOVES)
    {
        if (!strcasecmp(command, move.name))
            return { ACTION_MOVE, move.button };
    }

    if (!strcasecmp(command, "chatmodepublic"))
        return { ACTION_CHAT, 0 };

    if (!strcasecmp(command, "chatmodeteam"))
        return { ACTION_CHAT_TEAM, 0 };

    if (!strcasecmp(command, "toggleconsole"))
        return { ACTION_CONSOLE, 0 };

    const uintptr_t table = g_base + g_iw->bindCommands;

    for (int16_t i = 1; i < bind_commands(); ++i)
    {
        const char* const name = *(const char* const*)(table + (size_t)i * sizeof(uintptr_t));

        if (name && readable((uintptr_t)name, 1) && !strcasecmp(name, command))
            return { i <= bind_last_held() && (i & 1) ? ACTION_HOLD : ACTION_PRESS, i };
    }

    if (command[0] == '+' || command[0] == '-')
        return { ACTION_NONE, 0 };

    return { ACTION_EXEC, 0 };
}

static int pad_key_for(int binding)
{
    const uintptr_t players = iw_player_keys(g_base);

    if (!players || !readable(players + PLAYER_BINDS, (size_t)PAD_KEYS_END * PLAYER_BIND_SIZE))
        return 0;

    for (int pad = 1; pad < PAD_KEYS_END; ++pad)
    {
        if (*(const int32_t*)(players + PLAYER_BINDS + (size_t)pad * PLAYER_BIND_SIZE) == binding)
            return pad;
    }

    return 0;
}

static void stance_set(int16_t mode)
{
    const uintptr_t clients = *(const uintptr_t*)(g_base + g_iw->clientActive);

    if (!clients || *(const int32_t*)(g_base + g_iw->clientUIActives + g_iw->kbm.catchers_stride * CLIENT + CONNECTION_STATE) < CONNECTION_ACTIVE)
        return;

    const uintptr_t client = clients + g_iw->kbm.client_active_stride * CLIENT;

    if (!readable(client + g_iw->kbm.ca_stance_held, g_iw->kbm.ca_stance_previous + sizeof(int32_t) - g_iw->kbm.ca_stance_held))
        return;

    int32_t* const stance = (int32_t*)(client + g_iw->kbm.ca_stance);
    const int32_t current = *stance;
    int32_t wanted = STANCE_STAND;

    switch (mode)
    {
    case STANCE_TOGGLE_CROUCH:
        wanted = current == STANCE_CROUCH ? STANCE_STAND : STANCE_CROUCH;
        break;
    case STANCE_TOGGLE_PRONE:
        wanted = current == STANCE_PRONE ? STANCE_STAND : STANCE_PRONE;
        break;
    case STANCE_GO_CROUCH:
    case STANCE_HOLD_CROUCH:
        wanted = STANCE_CROUCH;
        break;
    case STANCE_GO_PRONE:
    case STANCE_HOLD_PRONE:
        wanted = STANCE_PRONE;
        break;
    default:
        wanted = STANCE_STAND;
        break;
    }

    *(uint8_t*)(client + g_iw->kbm.ca_stance_held) = 0;
    *(int32_t*)(client + g_iw->kbm.ca_stance_previous) = current;
    *stance = wanted;
}

static void press(int key, const char* command, action_t action)
{
    char line[64];

    switch (action.kind)
    {
    case ACTION_PRESS:
    {
        const int pad = action.value == bind_togglescores() ? pad_key_for(action.value) : 0;

        if (pad)
        {
            key_event(pad, true);
            g_held[key] = { ACTION_UI, (int16_t)pad };
            break;
        }

        exec_binding(action.value, key);
        break;
    }
    case ACTION_HOLD:
        exec_binding(action.value, key);
        break;
    case ACTION_MOVE:
        kbutton_down(action.value, key);
        break;
    case ACTION_CHAT:
        edit_chat_open("say", "Say:", CLIENT);
        break;
    case ACTION_CHAT_TEAM:
        edit_chat_open("say_team", "Say Team:", CLIENT);
        break;
    case ACTION_CONSOLE:
        input_request(INPUT_REQUEST_CONSOLE, CLIENT);
        break;
    case ACTION_EXEC:
        snprintf(line, sizeof(line), "%s\n", command);
        cbuf(line);
        break;
    case ACTION_STANCE:
        stance_set(action.value);
        break;
    case ACTION_TOGGLE_ADS:
        g_ads_toggled = !g_ads_toggled;
        g_ads_key = key;
        exec_binding(g_ads_toggled ? BIND_ADS : BIND_ADS + 1, key);
        break;
    default:
        break;
    }
}

static void release(int key)
{
    const action_t held = g_held[key];

    g_held[key] = { ACTION_NONE, 0 };

    switch (held.kind)
    {
    case ACTION_UI:
        key_event(held.value, false);
        break;
    case ACTION_HOLD:
        exec_binding(held.value + 1, key);
        break;
    case ACTION_MOVE:
        kbutton_up(held.value, key);
        break;
    case ACTION_STANCE:
        stance_set(-1);
        break;
    default:
        break;
    }
}

static void release_all()
{
    for (int key = 1; key < IW_KEY_COUNT; ++key)
    {
        if (g_held[key].kind != ACTION_NONE)
            release(key);
    }

    if (g_ads_toggled)
    {
        g_ads_toggled = false;
        exec_binding(BIND_ADS + 1, g_ads_key);
    }
}

static int ui_key(int key)
{
    switch (key)
    {
    case KEY_ENTER:
    case KEY_KP_ENTER:
        return PAD_A;
    case KEY_ESCAPE:
        return KEY_ESCAPE;
    case KEY_BACKSPACE:
        return PAD_B;
    case KEY_UP:
    case KEY_KP_UP:
        return PAD_UP;
    case KEY_DOWN:
    case KEY_KP_DOWN:
        return PAD_DOWN;
    case KEY_LEFT:
    case KEY_KP_LEFT:
        return PAD_LEFT;
    case KEY_RIGHT:
    case KEY_KP_RIGHT:
        return PAD_RIGHT;
    case KEY_F1 + 1:
        return PAD_ALT1;
    case KEY_F1:
        return PAD_ALT2;
    case 'a':
        return PAD_LEFT_SHOULDER;
    case 'd':
        return PAD_RIGHT_SHOULDER;
    case 'q':
        return PAD_LEFT_TRIGGER;
    case 'e':
        return PAD_RIGHT_TRIGGER;
    case KEY_SPACE:
        return PAD_START;
    case KEY_TAB:
        return PAD_SELECT;
    default:
        return key;
    }
}

static void tap(int key)
{
    key_event(key, true);
    key_event(key, false);
}

static bool capture_command(char* out, size_t size)
{
    if (!g_capture_dvar)
        g_capture_dvar = iw_dvar_find(CAPTURE_DVAR);

    return g_capture_dvar && iw_dvar_text(g_capture_dvar, IW_DVAR_CURRENT, out, size) && out[0];
}

static bool capture_take(int key)
{
    char command[64];

    if (!capture_command(command, sizeof(command)) || !g_capture_since)
        return false;

    if (key != KEY_ESCAPE)
        iw_keys_bind(key, command);

    cbuf(CAPTURE_CLEAR);
    g_capture_since = 0;
    g_refresh_in = REFRESH_DELAY;

    return true;
}

static void capture_frame()
{
    char command[64];

    if (!capture_command(command, sizeof(command)))
    {
        g_capture_since = 0;
        return;
    }

    if (!g_capture_since)
    {
        g_capture_since = now_us();
        release_all();
        return;
    }

    if (now_us() - g_capture_since > CAPTURE_TIMEOUT_US)
    {
        cbuf(CAPTURE_CLEAR);
        g_capture_since = 0;
        g_refresh_in = REFRESH_DELAY;
        printf("[kbm] no key was pressed for %s, the bind was left as it was\n", command);
    }
}

static void send_key_bound()
{
    const uintptr_t state = *(const uintptr_t*)(g_base + g_iw->luaVM);

    if (!state)
        return;

    lui_event(state, "key_bound", controller_index(), true, false);
}

static bool console_key(int key)
{
    if (key == KEY_ESCAPE)
        return true;

    const char* const command = iw_keys_command(key);

    return command && resolve(command).kind == ACTION_CONSOLE;
}

static void handle_key(int key, bool down, bool repeat)
{
    if (key <= 0 || key >= IW_KEY_COUNT)
        return;

    if (key == KEY_SHIFT)
        g_shift = down;

    if (down)
        g_kbm_last = true;

    if (down && !repeat)
    {
        g_kbm_pressed = true;
        g_press_seen = input_pad_presses();
    }

    if (!down)
    {
        if (g_swallowed[key])
        {
            g_swallowed[key] = false;
            return;
        }

        if (g_held[key].kind != ACTION_NONE)
            release(key);

        return;
    }

    if (!repeat && capture_take(key))
    {
        g_swallowed[key] = true;
        return;
    }

    if (key != KEY_ESCAPE && console_key(key))
    {
        if (!repeat && !input_dialog_open() && !edit_chat_active())
            input_request(g_shift ? INPUT_REQUEST_LOG : INPUT_REQUEST_CONSOLE, CLIENT);

        g_swallowed[key] = true;
        return;
    }

    if (overlay_visible())
    {
        if (!repeat && key == KEY_ESCAPE)
            input_request(INPUT_REQUEST_CONSOLE, CLIENT);

        return;
    }

    if (input_dialog_open() || edit_chat_active())
        return;

    if (g_ui && text_edit_active() && key < KEY_MOUSE1)
    {
        if (!repeat && g_held[key].kind != ACTION_NONE)
            return;

        key_event(key, true);
        g_held[key] = { ACTION_UI, (int16_t)key };
        return;
    }

    if (g_ui)
    {
        if (repeat || g_held[key].kind != ACTION_NONE)
            return;

        const int translated = ui_key(key);

        g_cursor_visible = false;
        key_event(translated, true);
        g_held[key] = { ACTION_UI, (int16_t)translated };
        return;
    }

    if (repeat || g_held[key].kind != ACTION_NONE)
        return;

    const char* const command = iw_keys_command(key);

    if (!command)
        return;

    const action_t action = resolve(command);

    press(key, command, action);

    if (action.kind == ACTION_HOLD || action.kind == ACTION_MOVE || (action.kind == ACTION_STANCE && action.value >= STANCE_HOLD_CROUCH))
        g_held[key] = action;
}

static void ime_event(void*, const SceImeEvent* event)
{
    if (!event)
        return;

    switch (event->id)
    {
    case SCE_IME_KEYBOARD_EVENT_KEYCODE_DOWN:
    case SCE_IME_KEYBOARD_EVENT_KEYCODE_UP:
    case SCE_IME_KEYBOARD_EVENT_KEYCODE_REPEAT:
    {
        const SceImeKeycode& code = event->param.keycode;

        if (!(code.status & SCE_IME_KEYCODE_STATE_KEYCODE_VALID) || (code.status & (SCE_IME_KEYCODE_STATE_FROM_OSK | SCE_IME_KEYCODE_STATE_FROM_OSK_SHORTCUT)))
            return;

        const bool down = event->id != SCE_IME_KEYBOARD_EVENT_KEYCODE_UP;
        const bool repeat = event->id == SCE_IME_KEYBOARD_EVENT_KEYCODE_REPEAT;
        const uint32_t character = (code.status & SCE_IME_KEYCODE_STATE_CHARACTER_VALID) ? (uint32_t)code.character : 0;

        if (edit_key(code.keycode, character, code.status, down, repeat))
            return;

        if (down && g_ui && character >= ' ' && character < 0x7F && !overlay_visible() && !edit_chat_active() && text_edit_active())
            char_event(character);

        handle_key(hid_key(code.keycode), down, repeat);
        break;
    }
    case SCE_IME_KEYBOARD_EVENT_CONNECTION:
        printf("[kbm] a USB keyboard was connected\n");
        break;
    case SCE_IME_KEYBOARD_EVENT_DISCONNECTION:
        release_all();
        edit_keyboard_lost();
        printf("[kbm] the USB keyboard was disconnected\n");
        break;
    case SCE_IME_KEYBOARD_EVENT_ABORT:
        release_all();
        edit_keyboard_lost();
        g_keyboard_reopen = true;
        printf("[kbm] the system closed the keyboard, held keys were released, it reopens in a moment\n");
        break;
    default:
        break;
    }
}

static void keyboard_frame()
{
    if (!g_keyboard_open)
    {
        if (g_keyboard_failed || now_us() < g_keyboard_retry)
            return;

        g_keyboard_retry = now_us() + RETRY_US;

        if (!module_loaded(IME_MODULE))
        {
            const int loaded = sceSysmoduleLoadModule(SCE_SYSMODULE_LIBIME);

            if (loaded != 0 && !module_loaded(IME_MODULE))
            {
                g_keyboard_failed = true;
                printf("[kbm] the keyboard library did not load (0x%08X), keyboards are off\n", (uint32_t)loaded);
                return;
            }
        }

        SceImeKeyboardParam param;

        memset(&param, 0, sizeof(param));
        param.option = SCE_IME_KEYBOARD_OPTION_REPEAT;
        param.handler = ime_event;

        const int opened = sceImeKeyboardOpen(SCE_USER_SERVICE_USER_ID_EVERYONE, &param);

        static int last_failure = 0;

        if (opened < 0)
        {
            if (opened != last_failure)
                printf("[kbm] the keyboard could not be opened (0x%08X), CoD-x keeps trying\n", (uint32_t)opened);

            last_failure = opened;
            return;
        }

        last_failure = 0;
        g_keyboard_open = true;
    }

    sceImeUpdate(ime_event);

    if (g_keyboard_reopen)
    {
        g_keyboard_reopen = false;
        sceImeKeyboardClose(SCE_USER_SERVICE_USER_ID_EVERYONE);
        g_keyboard_open = false;
        g_keyboard_retry = now_us() + RETRY_US;
    }
}

static float dvar_float(uintptr_t& cache, const char* name, float fallback)
{
    if (!cache)
        cache = iw_dvar_find(name);

    if (!cache || *(const int8_t*)(cache + iw_dvar_type_at()) != IW_DVAR_FLOAT)
        return fallback;

    return *(const float*)(cache + IW_DVAR_CURRENT);
}

static bool dvar_bool(uintptr_t& cache, const char* name, bool fallback)
{
    if (!cache)
        cache = iw_dvar_find(name);

    if (!cache || *(const int8_t*)(cache + iw_dvar_type_at()) != IW_DVAR_BOOL)
        return fallback;

    return *(const uint8_t*)(cache + IW_DVAR_CURRENT) != 0;
}

static float capped(float delta, float cap, float msec)
{
    if (!(cap > 0.0f))
        return delta;

    const float limit = msec * cap * CAP_SCALE;

    return delta > limit ? limit : (delta < -limit ? -limit : delta);
}

static void look(int dx, int dy)
{
    const uintptr_t clients = *(const uintptr_t*)(g_base + g_iw->clientActive);

    if (!clients)
        return;

    const uintptr_t client = clients + g_iw->kbm.client_active_stride * CLIENT;

    if (!readable(client + g_iw->kbm.ca_yaw, sizeof(float)) || (*(const uint8_t*)(client + g_iw->kbm.ca_flags) & CA_FROZEN))
        return;

    const int32_t frame = *(const int32_t*)(g_base + g_iw->frameMsec);
    const float msec = frame > 0 ? (float)frame : 1.0f;
    const float rate = sqrtf((float)(dx * dx + dy * dy)) / msec;
    float zoom = *(const float*)(client + g_iw->kbm.ca_sensitivity_scale);

    if (!(zoom > 0.0f))
        zoom = 1.0f;

    const float scale = (rate * dvar_float(g_accel, "cl_mouseAccel", 0.0f) + dvar_float(g_sensitivity, "sensitivity", DEFAULT_SENSITIVITY)) * zoom;

    *(float*)(client + g_iw->kbm.ca_yaw) -= capped((float)dx * scale * dvar_float(g_yaw_scale, "m_yaw", DEFAULT_ANGLE_SCALE), *(const float*)(client + g_iw->kbm.ca_yaw_cap), msec);

    if (dvar_bool(g_freelook, "cl_freelook", true))
        *(float*)(client + g_iw->kbm.ca_pitch) += capped((float)dy * scale * dvar_float(g_pitch_scale, "m_pitch", DEFAULT_ANGLE_SCALE), *(const float*)(client + g_iw->kbm.ca_pitch_cap), msec);
}

static void send_cursor()
{
    g_iw->kbm.cursor_send(g_cursor_x, g_cursor_y);
}

static void move_cursor(int dx, int dy)
{
    if (!g_iw->kbm.cursor_move(&g_cursor_x, &g_cursor_y, dx, dy))
        return;

    g_cursor_dirty = true;
    g_cursor_moved = true;
    g_cursor_visible = true;
}

static void flush_cursor()
{
    if (!g_cursor_dirty)
        return;

    g_cursor_dirty = false;
    g_cursor_sent_at = now_us();
    send_cursor();
}

static void cursor_frame()
{
    if (g_cursor_dirty && (!g_cursor_moved || now_us() - g_cursor_sent_at >= CURSOR_EVENT_US))
        flush_cursor();

    g_cursor_moved = false;
}

void iw_kbm_draw()
{
    if (!g_ui || !g_cursor_visible || g_cursor_x < 0.0f || overlay_visible())
        return;

    float x = 0.0f;
    float y = 0.0f;

    if (!g_iw->kbm.cursor_screen(g_cursor_x, g_cursor_y, &x, &y))
        return;

    if (g_iw->kbm.cursor_draw)
    {
        g_iw->kbm.cursor_draw(x, y);
        return;
    }

    if (!g_cursor_material)
    {
        g_cursor_material = iw_draw_material(CURSOR_MATERIAL);

        if (!g_cursor_material)
            return;
    }

    static const float white[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    iw_draw_image(g_cursor_material, x - CURSOR_DRAW_SIZE * CURSOR_TIP_X, y - CURSOR_DRAW_SIZE * g_iw->kbm.cursor_tip_y, CURSOR_DRAW_SIZE, CURSOR_DRAW_SIZE, white);
}

static bool records_active(const mouse_record_t* records, int count)
{
    for (int i = 0; i < count; ++i)
        if (records[i].dx || records[i].dy || records[i].wheel || records[i].buttons)
            return true;

    return false;
}

static void mouse_frame()
{
    if (--g_mouse_users_wait <= 0)
    {
        g_mouse_users_wait = MOUSE_USERS_FRAMES;

        SceUserServiceLoginUserIdList list;

        memset(&list, 0, sizeof(list));

        if (sceUserServiceGetLoginUserIdList(&list) == 0)
        {
            g_mouse_user_count = 0;

            for (int i = 0; i < SCE_USER_SERVICE_MAX_LOGIN_USERS; ++i)
                if (list.userId[i] != SCE_USER_SERVICE_USER_ID_INVALID)
                    g_mouse_users[g_mouse_user_count++] = list.userId[i];
        }
    }

    static mouse_record_t polled[SCE_USER_SERVICE_MAX_LOGIN_USERS][MOUSE_RECORDS];
    int counts[SCE_USER_SERVICE_MAX_LOGIN_USERS] = {};
    int current = -1;
    int other = -1;

    for (int u = 0; u < g_mouse_user_count; ++u)
    {
        counts[u] = mouse_poll(g_mouse_users[u], polled[u], MOUSE_RECORDS);

        if (counts[u] <= 0)
            continue;

        if (g_mouse_users[u] == g_mouse_from)
            current = u;
        else if (other < 0 && records_active(polled[u], counts[u]))
            other = u;
    }

    if (other >= 0 && (current < 0 || !records_active(polled[current], counts[current])))
    {
        current = other;

        if (g_mouse_from != g_mouse_users[other])
        {
            g_mouse_from = g_mouse_users[other];
            g_buttons = 0;
        }
    }

    if (current < 0)
        return;

    const mouse_record_t* const records = polled[current];
    const int count = counts[current];

    if (count <= 0)
        return;

    if (records_active(records, count))
        g_kbm_last = true;

    const bool blocked = overlay_visible() || input_dialog_open() || edit_chat_active() || g_capture_since != 0;
    int look_x = 0;
    int look_y = 0;

    for (int i = 0; i < count; ++i)
    {
        const mouse_record_t& record = records[i];

        if (!g_mouse_used && (record.dx || record.dy || record.buttons))
        {
            g_mouse_used = true;
            cbuf(MOUSE_USED);
        }

        if (g_ui && (record.dx || record.dy))
            move_cursor(record.dx, record.dy);
        else if (!g_ui)
        {
            look_x += record.dx;
            look_y += record.dy;
        }

        if (record.buttons != g_buttons)
        {
            flush_cursor();

            if (g_ui && record.buttons)
                g_cursor_visible = true;
        }

        for (int button = 0; button < MOUSE_BUTTONS; ++button)
        {
            const uint32_t bit = 1u << button;

            if ((record.buttons & bit) != (g_buttons & bit))
                handle_key(KEY_MOUSE1 + button, (record.buttons & bit) != 0, false);
        }

        g_buttons = record.buttons;

        if (!record.wheel)
            continue;

        if (g_ui && !g_capture_since)
        {
            if (!blocked)
                tap(record.wheel > 0 ? PAD_UP : PAD_DOWN);
        }
        else
        {
            const int key = record.wheel > 0 ? KEY_MWHEELUP : KEY_MWHEELDOWN;

            handle_key(key, true, false);
            handle_key(key, false, false);
        }
    }

    if (!g_ui && !blocked && (look_x || look_y))
        look(look_x, look_y);
}

static bool command_matches(const char* bound, const char* wanted)
{
    if (!strcasecmp(bound, wanted))
        return true;

    for (const alias_t& alias : ALIASES)
    {
        if (!strcasecmp(bound, alias.name) && !strcasecmp(alias.target, wanted))
            return true;
    }

    return false;
}

static int Key_GetCommandAssignmentInternal_d(int client, const char* command, char* out, uint32_t gamepad)
{
    if (g_kbm_last && command && out && iw_keys_ready())
    {
        int found = 0;

        for (int key = 1; key < IW_KEY_COUNT && found < ASSIGNMENT_MAX; ++key)
        {
            const char* const bound = iw_keys_command(key);

            if (!bound || !command_matches(bound, command))
                continue;

            if (g_iw->kbm.key_name)
            {
                if (!g_iw->kbm.key_name(key, out + ASSIGNMENT_SIZE * (size_t)found, ASSIGNMENT_SIZE))
                    continue;
            }
            else
            {
                const char* const name = ((key_name_t)(g_base + g_iw->Key_KeynumToString))(key, 1, 0);

                snprintf(out + ASSIGNMENT_SIZE * (size_t)found, ASSIGNMENT_SIZE, "%s", name ? name : "");
            }

            ++found;
        }

        if (found)
            return found;
    }

    return ((key_assignment_t)Key_GetCommandAssignmentInternal_s)(client, command, out, gamepad);
}

static bool kbm_triggered()
{
    return g_kbm_pressed && input_pad_presses() == g_press_seen;
}

static bool vk_text_valid(const char* text)
{
    bool visible = false;

    if (!*text)
        return false;

    for (const unsigned char* p = (const unsigned char*)text; *p; ++p)
    {
        const unsigned c = *p;
        const bool low = c < 64 && ((VK_ALLOWED_LOW >> c) & 1);
        const bool high = c >= VK_HIGH_FIRST && c - VK_HIGH_FIRST < 64 && ((VK_ALLOWED_HIGH >> (c - VK_HIGH_FIRST)) & 1);

        if (!low && !high)
            return false;

        if (!isspace((int)c))
            visible = true;
    }

    return visible;
}

using set_dvar_string_t = void (*)(const char* dvar, const char* value);

static bool vk_open()
{
    char state[96];

    snprintf(state, sizeof(state), "%d wait %d %d %d", g_vk_serial, g_vk_limit, g_vk_type, g_vk_verify ? 1 : 0);
    const set_dvar_string_t set = g_iw->set_dvar_string ? g_iw->set_dvar_string : (set_dvar_string_t)(g_base + g_iw->Dvar_SetStringByName);

    set(VK_TEXT_DVAR, g_vk_initial);
    set(VK_RESULT_DVAR, state);
    return true;
}

static void Sys_ShowKeyboard_d(int controller, const char* title, const char* initial, int limit, int verify, int type, uintptr_t callback)
{
    if (!kbm_triggered() || !callback || g_vk_callback)
    {
        ((show_keyboard_t)Sys_ShowKeyboard_s)(controller, title, initial, limit, verify, type, callback);
        return;
    }

    g_vk_callback = callback;
    g_vk_controller = controller;
    g_vk_verify = (verify & 0xFF) != 0;
    g_vk_limit = limit;
    g_vk_type = type;
    g_vk_wait = VK_OPEN_FRAMES;
    ++g_vk_serial;
    snprintf(g_vk_title, sizeof(g_vk_title), "%s", title ? title : "");
    snprintf(g_vk_initial, sizeof(g_vk_initial), "%s", initial ? initial : "");
    release_all();

    if (vk_open())
        return;

    printf("[kbm] the PC keyboard popup could not be requested, using the system keyboard\n");

    g_vk_callback = 0;
    ((show_keyboard_t)Sys_ShowKeyboard_s)(controller, title, initial, limit, verify, type, callback);
}

static bool vk_dvar(uintptr_t& cache, const char* name, char* out, size_t size)
{
    if (!cache)
        cache = iw_dvar_find(name);

    return cache && iw_dvar_text(cache, IW_DVAR_CURRENT, out, size);
}

static void vk_finish(bool success, const char* text)
{
    const keyboard_callback_t callback = (keyboard_callback_t)g_vk_callback;
    const int client = g_iw->kbm.client_of_controller ? g_iw->kbm.client_of_controller(g_vk_controller) : ((client_of_controller_t)(g_base + g_iw->CL_LocalClientNumFromControllerIndex))(g_vk_controller);

    g_vk_callback = 0;

    if (!success)
    {
        callback(client, 0, nullptr);
        return;
    }

    if (g_vk_verify && !vk_text_valid(text))
    {
        callback(client, 0, nullptr);
        ((error_message_t)(g_base + g_iw->Com_SetLocalizedErrorMessage))(VK_INVALID_TEXT);

        if (g_iw->kbm.open_menu)
            g_iw->kbm.open_menu(client, VK_INVALID_MENU);
        else
            ((open_menu_t)(g_base + g_iw->LUI_OpenMenu))(client, VK_INVALID_MENU, 1, 0, 1);
        return;
    }

    callback(client, 1, text);
}

static void vk_frame()
{
    if (!g_vk_callback)
        return;

    char state[VK_STATE_SIZE] = {};

    vk_dvar(g_vk_result_dvar, VK_RESULT_DVAR, state, sizeof(state));

    char* word = nullptr;
    const int serial = (int)strtol(state, &word, 10);
    const bool ours = word != state && serial == g_vk_serial;

    while (ours && *word == ' ')
        ++word;

    const bool opened = ours && !strcmp(word, VK_OPEN);

    if (!ours || opened || !strncmp(word, VK_WAIT, sizeof(VK_WAIT) - 1))
    {
        if (opened || --g_vk_wait > 0)
            return;

        const uintptr_t callback = g_vk_callback;

        g_vk_callback = 0;
        printf("[kbm] the PC keyboard popup did not open, using the system keyboard\n");
        ((show_keyboard_t)Sys_ShowKeyboard_s)(g_vk_controller, g_vk_title, g_vk_initial, g_vk_limit, g_vk_verify ? 1 : 0, g_vk_type, callback);
        return;
    }

    char text[VK_TEXT_SIZE] = {};
    const bool ok = !strcmp(word, VK_OK);

    if (ok)
        vk_dvar(g_vk_text_dvar, VK_TEXT_DVAR, text, sizeof(text));

    vk_finish(ok, text);
}

static int IsGamepadEnabled_d(uintptr_t L)
{
    const int pushed = ((lua_native_t)IsGamepadEnabled_s)(L);

    if (g_kbm_last && pushed == 1)
    {
        const uintptr_t top = *(const uintptr_t*)(L + LUA_TOP) - LUA_VALUE_SIZE;

        if (g_iw->kbm.gamepad_boolean)
        {
            if (*(const int32_t*)top == LUA_TBOOLEAN)
                *(int32_t*)(top + LUA_VALUE_BOOLEAN) = 0;
        }
        else if (*(const int32_t*)top == LUA_TNUMBER)
        {
            *(float*)(top + LUA_VALUE_NUMBER) = 0.0f;
        }
    }

    return pushed;
}

static void prompts_frame()
{
    if (g_prompts_kbm != g_kbm_last)
    {
        g_prompts_kbm = g_kbm_last;
        cbuf(g_kbm_last ? KBM_ACTIVE_ON : KBM_ACTIVE_OFF);
        g_prompt_refresh_in = PROMPT_REFRESH_DELAY;
    }

    if (g_prompt_refresh_in <= 0 || --g_prompt_refresh_in > 0)
        return;

    const uintptr_t state = *(const uintptr_t*)(g_base + g_iw->luaVM);

    if (!state)
        return;

    for (const char* name : PROMPT_EVENTS)
        lui_event(state, name, -1, false, true);
}

bool iw_menu_open()
{
    if (!g_iw->clientUIActives)
        return false;

    g_base = (uintptr_t)get_base_address();
    return (catchers() & CATCHER_UI) != 0;
}

bool iw_kbm_active()
{
    return g_kbm_last;
}

bool iw_kbm_install()
{
    g_base = (uintptr_t)get_base_address();

    const bool prompts = HOOK(Key_GetCommandAssignmentInternal, g_base + g_iw->Key_GetCommandAssignmentInternal);

    if (!prompts)
        printf("[kbm] the key name lookup could not be hooked, prompts keep showing pad buttons\n");

    const bool menus = HOOK_POINTER(IsGamepadEnabled, g_base + g_iw->IsGamepadEnabled_slot);

    if (!menus)
        printf("[kbm] Engine.IsGamepadEnabled could not be hooked, menus keep showing pad buttons\n");

    const bool fields = HOOK(Sys_ShowKeyboard, g_base + g_iw->Sys_ShowKeyboard);

    if (!fields)
        printf("[kbm] the on-screen keyboard could not be hooked, text fields keep using it\n");

    if (!HOOK(scePadSetVibration, g_base + g_iw->scePadSetVibration))
        printf("[kbm] pad rumble could not be hooked, it keeps going while you play on keyboard and mouse\n");

    return prompts && menus && fields;
}

void iw_kbm_frame()
{
    if (!iw_console_ready())
        return;

    g_base = (uintptr_t)get_base_address();
    iw_keys_frame();

    if (!iw_keys_ready())
        return;

    if (!g_started)
    {
        g_started = true;
        g_mouse = mouse_start();
        cbuf(VK_DVARS);
        cbuf(KBM_ACTIVE_OFF);
        printf("[kbm] keyboard and mouse support started%s\n", g_mouse ? "" : " (no mouse library)");
    }

    const bool ui = (catchers() & CATCHER_UI) != 0;

    if (ui != g_ui)
    {
        release_all();
        g_ui = ui;

        if (ui && g_mouse_used && g_cursor_x >= 0.0f)
            send_cursor();
    }

    const uint32_t pad = input_pad_activity();

    if (pad != g_pad_seen)
    {
        g_pad_seen = pad;
        g_kbm_last = false;
        g_cursor_visible = false;
    }

    if (input_pad_presses() != g_press_seen)
    {
        g_press_seen = input_pad_presses();
        g_kbm_pressed = false;
    }

    keyboard_frame();
    vk_frame();
    prompts_frame();

    if (g_mouse)
        mouse_frame();

    cursor_frame();
    capture_frame();

    if (iw_keys_changed() && !g_refresh_in)
        g_refresh_in = REFRESH_DELAY;

    if (g_refresh_in > 0 && --g_refresh_in == 0)
        send_key_bound();
}
