#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/commands/controls.hpp"
#include "TITLES/T7/input/kbm_strings.hpp"
#include <libime.h>

using ime_handler_t = void (*)(void*, const SceImeEvent*);
using key_event_t = void (*)(int32_t, int32_t, int32_t, int32_t, int32_t, uint8_t);
using exec_binding_t = void (*)(int32_t, int32_t, int32_t, float);
using cbuf_add_text_t = void (*)(int32_t, const char*);
using event_begin_t = uint64_t (*)(void*, uint64_t, const char*, const char*);
using event_end_t = uint64_t (*)(void*);
using find_root_t = uintptr_t (*)(const char*, uint64_t);
using field_string_t = uint64_t (*)(const char*, const char*, uint64_t);
using field_float_t = uint64_t (*)(const char*, uint64_t, float);
using field_int_t = uint64_t (*)(const char*, int32_t, uint64_t);
using field_bool_t = uint64_t (*)(const char*, uint8_t, uint64_t);
using key_name_t = const char* (*)(int32_t, uint32_t);
using localize_t = const char* (*)(const char*, int32_t);
using input_notify_t = void (*)(int32_t, int32_t);
using pad_bindings_t = void (*)(int32_t);

static constexpr uintptr_t MAP_CLIENT = 4;
static constexpr uintptr_t MAP_CONTROLLER = 8;
static constexpr uintptr_t MAP_LAST_INPUT = 0x18;
static constexpr uintptr_t LOCAL_CLIENT_MAP_SIZE = 32;
static constexpr uintptr_t CLIENT_UI_SIZE = 0x1078;
static constexpr uintptr_t CLIENT_ACTIVE_SIZE = 0x197A40;
static constexpr uintptr_t KBUTTONS_SIZE = 0x468;
static constexpr uintptr_t KEY_STATES_SIZE = 0x100C;
static constexpr uintptr_t INPUT_LOCK_SIZE = 0x14;
static constexpr uintptr_t CG_SIZE = 3418304;
static constexpr uintptr_t GAMEPAD_SIZE = 0x80;
static constexpr uintptr_t PAD_USER = 0x64;
static constexpr uintptr_t PAD_MOTORS = 0x58;
static constexpr uintptr_t PAD_BUTTONS = 0x2;
static constexpr uintptr_t PAD_PREVIOUS = 0x4;
static constexpr uintptr_t PAD_LEFT_TRIGGER = 0x8;
static constexpr uintptr_t PAD_RIGHT_TRIGGER = 0xC;
static constexpr uintptr_t PAD_STICKS = 0x18;
static constexpr uintptr_t KEY_BINDINGS = 0x10;
static constexpr uintptr_t KEY_STRIDE = 16;
static constexpr uintptr_t CURSOR_X = 0xC;
static constexpr uintptr_t CURSOR_Y = 0x10;
static constexpr uintptr_t ROOT_WIDTH = 0x90;
static constexpr uintptr_t ROOT_HEIGHT = 0x94;
static constexpr uintptr_t ROOT_PER_PLAYER_SIZE = 176;
static constexpr uintptr_t ROOT_PER_PLAYER_NAME = 140;
static constexpr uintptr_t ROOT_PER_PLAYER_USED = 172;
static constexpr size_t EVENT_POPULATED = 53;

static constexpr uintptr_t CL_PLAYER_FLAGS = 0xC0;
static constexpr uintptr_t CL_VIEW_MODE = 0x10C;
static constexpr uintptr_t CL_LOOK_BLOCK = 0xA34;
static constexpr uintptr_t CL_VIEW_PITCH = 0xB8D8;
static constexpr uintptr_t CL_VIEW_YAW = 0xB8DC;
static constexpr uint64_t CL_NO_LOOK_FLAGS = 0x400000010000000ULL;
static constexpr int32_t CL_FROZEN_VIEW = 63;
static constexpr uintptr_t CG_ADS_FRACTION = 0x11ABCC;
static constexpr uintptr_t CG_TAN_HALF_FOV_Y = 0x131DBC;

static constexpr int32_t FIRST_CONTROLLER = 0;
static constexpr int32_t LOCAL_CLIENTS = 4;
static constexpr int32_t CATCH_MENUS = 0x18;
static constexpr int32_t CATCH_LUI = 0x10;
static constexpr int32_t CONNECTION_ACTIVE = 11;
static constexpr int32_t CONNECTION_IDLE_MAX = 1;
static constexpr char FRONTEND_MAP[] = "core_frontend";
static constexpr char MATCH_ENDED_DVAR[] = "codx_ended";

static constexpr int32_t INPUT_PAD = 0;
static constexpr int32_t INPUT_MOUSE_MOVE = 1;
static constexpr int32_t INPUT_MOUSE_BUTTON = 2;
static constexpr int32_t INPUT_KEYBOARD = 3;
static constexpr int32_t INPUT_REMOTE_PAD = 4;
static constexpr uint32_t INPUT_SWITCH_MS = 200;

static constexpr int32_t PAD_A = 1;
static constexpr int32_t PAD_B = 2;
static constexpr int32_t PAD_UP = 22;
static constexpr int32_t PAD_DOWN = 23;
static constexpr int32_t PAD_LEFT = 24;
static constexpr int32_t PAD_RIGHT = 25;
static constexpr int32_t PAD_BACK = 15;

static constexpr int32_t KEY_TAB = 9;
static constexpr int32_t KEY_ENTER = 13;
static constexpr int32_t KEY_ESCAPE = 27;
static constexpr int32_t KEY_SPACE = 32;
static constexpr int32_t KEY_CONSOLE = '`';
static constexpr int32_t KEY_BACKSPACE = 127;
static constexpr int32_t KEY_PAUSE = 153;
static constexpr int32_t KEY_UP = 154;
static constexpr int32_t KEY_DOWN = 155;
static constexpr int32_t KEY_LEFT = 156;
static constexpr int32_t KEY_RIGHT = 157;
static constexpr int32_t KEY_CTRL = 159;
static constexpr int32_t KEY_SHIFT = 160;
static constexpr int32_t KEY_PAGE_DOWN = 163;
static constexpr int32_t KEY_PAGE_UP = 164;
static constexpr int32_t KEY_KP_UP = 183;
static constexpr int32_t KEY_KP_LEFT = 185;
static constexpr int32_t KEY_KP_RIGHT = 187;
static constexpr int32_t KEY_KP_DOWN = 189;
static constexpr int32_t KEY_KP_ENTER = 191;
static constexpr int32_t KEY_MOUSE1 = 200;
static constexpr int32_t KEY_MOUSE2 = 201;
static constexpr int32_t KEY_MOUSE3 = 202;
static constexpr int32_t KEY_WHEEL_DOWN = 205;
static constexpr int32_t KEY_WHEEL_UP = 206;
static constexpr uint8_t SWALLOWED = 255;

static constexpr int32_t BIND_FRAG = 5;
static constexpr int32_t BIND_SMOKE = 7;
static constexpr int32_t MOUSE_BUTTONS = 5;
static constexpr int MOUSE_RECORDS = 16;
static constexpr int CONSOLE_PAGE = 2;
static constexpr int CONSOLE_WHEEL = 2;
static constexpr int CONSOLE_WHEEL_FAST = 6;
static constexpr int CONSOLE_ENDS = 1 << 20;
static constexpr int32_t KEY_HOME = 165;
static constexpr int32_t KEY_END = 166;
static constexpr int32_t MOUSE_MOVE_REPORT = 3;
static constexpr uint32_t SETTINGS_FRAMES = 30;
static constexpr uint32_t CONFIG_FRAMES = 60;
static constexpr uint32_t RETRY_FRAMES = 120;
static constexpr uint32_t PRONE_HOLD_MS = 500;

static constexpr float DEFAULT_SENSITIVITY = 5.0f;
static constexpr float DEGREES_PER_COUNT = 0.022f;
static constexpr float MIN_ZOOM_SCALE = 0.05f;
static constexpr float CURSOR_PER_COUNT_X = 1.0f / 2560.0f;
static constexpr float CURSOR_PER_COUNT_Y = 1.0f / 1440.0f;
static constexpr float CURSOR_HIDDEN = -1.0f;
static constexpr float STICK_ACTIVE = 0.25f;
static constexpr float TRIGGER_ACTIVE = 0.1f;
static constexpr float TOUCH_WIDTH = 1920.0f;
static constexpr float TOUCH_HEIGHT = 942.0f;
static constexpr float TOUCH_SPEED = 0.6f;
static constexpr uint64_t MOUSE_MODE_ON_US = 400000;
static constexpr uint64_t MOUSE_MODE_OFF_US = 300000;
static constexpr float ACCEL_RANGE = 50.0f;
static constexpr float FILTER_RANGE = 20.0f;
static constexpr float FILTER_MOST = 0.5f;

static constexpr char SET_WORD[] = "set";
static constexpr size_t ROOT_NAME_MAX = 32;
static constexpr int ROOT_NOTES_MAX = 24;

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

struct alignas(16) lui_event_t
{
    uint8_t bytes[128];
};

enum command_kind_t : uint8_t
{
    KIND_NONE,
    KIND_ENGINE,
    KIND_BUTTON,
    KIND_SCORES,
    KIND_PRONE,
    KIND_HERO,
    KIND_WEAPON_PREVIOUS,
    KIND_CHAT
};

struct command_t
{
    const char*    name;
    command_kind_t kind;
    int32_t        value;
};

static const command_t COMMANDS[] =
{
    { "", KIND_NONE, 0 },
    { "+forward", KIND_BUTTON, 48 },
    { "+back", KIND_BUTTON, 72 },
    { "+moveleft", KIND_BUTTON, 144 },
    { "+moveright", KIND_BUTTON, 168 },
    { "+left", KIND_BUTTON, 0 },
    { "+right", KIND_BUTTON, 24 },
    { "+lookup", KIND_BUTTON, 96 },
    { "+lookdown", KIND_BUTTON, 120 },
    { "+strafe", KIND_BUTTON, 192 },
    { "+gostand", KIND_ENGINE, 27 },
    { "+stance", KIND_ENGINE, 25 },
    { "gocrouch", KIND_ENGINE, 25 },
    { "togglecrouch", KIND_ENGINE, 25 },
    { "+movedown", KIND_ENGINE, 25 },
    { "slide", KIND_ENGINE, 25 },
    { "goprone", KIND_PRONE, 25 },
    { "toggleprone", KIND_PRONE, 25 },
    { "+prone", KIND_PRONE, 25 },
    { "+attack", KIND_ENGINE, 1 },
    { "+speed_throw", KIND_ENGINE, 13 },
    { "+toggleads_throw", KIND_ENGINE, 15 },
    { "+melee", KIND_ENGINE, 3 },
    { "+melee_zoom", KIND_ENGINE, 35 },
    { "+changezoom", KIND_ENGINE, 37 },
    { "+weapnext_inventory", KIND_ENGINE, 39 },
    { "weapnext", KIND_ENGINE, 60 },
    { "weapprev", KIND_WEAPON_PREVIOUS, 0 },
    { "+weaphero", KIND_HERO, 0 },
    { "+activate", KIND_ENGINE, 11 },
    { "+reload", KIND_ENGINE, 11 },
    { "+usereload", KIND_ENGINE, 11 },
    { "+sprint", KIND_ENGINE, 9 },
    { "+breath_sprint", KIND_ENGINE, 9 },
    { "+holdbreath", KIND_ENGINE, 9 },
    { "+frag", KIND_ENGINE, 5 },
    { "+smoke", KIND_ENGINE, 7 },
    { "+actionslot 1", KIND_ENGINE, 17 },
    { "+actionslot 2", KIND_ENGINE, 19 },
    { "+actionslot 3", KIND_ENGINE, 21 },
    { "+actionslot 4", KIND_ENGINE, 23 },
    { "+scores", KIND_SCORES, 63 },
    { "togglescores", KIND_ENGINE, 63 },
    { "inventory", KIND_ENGINE, 62 },
    { "pause", KIND_ENGINE, 61 },
    { "togglemenu", KIND_ENGINE, 59 },
    { "screenshotjpeg", KIND_NONE, 0 },
    { "+talk", KIND_NONE, 0 },
    { "chatmodepublic", KIND_CHAT, INPUT_REQUEST_CHAT },
    { "chatmodeteam", KIND_CHAT, INPUT_REQUEST_CHAT_TEAM },
    { "chatmodeparty", KIND_CHAT, INPUT_REQUEST_CHAT_PARTY },
    { "+mlook", KIND_NONE, 0 },
    { "centerview", KIND_NONE, 0 }
};

static constexpr int32_t COMMAND_COUNT = (int32_t)(sizeof(COMMANDS) / sizeof(COMMANDS[0]));

struct default_bind_t
{
    uint8_t     key;
    const char* command;
};

static const default_bind_t DEFAULT_BINDS[] =
{
    { 'w', "+forward" },
    { 's', "+back" },
    { 'a', "+moveleft" },
    { 'd', "+moveright" },
    { KEY_SHIFT, "+breath_sprint" },
    { KEY_MOUSE1, "+attack" },
    { KEY_MOUSE2, "+toggleads_throw" },
    { 'v', "+melee" },
    { '1', "+actionslot 1" },
    { '2', "+actionslot 2" },
    { '3', "+actionslot 3" },
    { '4', "+actionslot 4" },
    { KEY_WHEEL_UP, "weapnext" },
    { KEY_WHEEL_DOWN, "weapprev" },
    { 'x', "+weapnext_inventory" },
    { 'q', "+weaphero" },
    { KEY_MOUSE3, "+frag" },
    { 'g', "+frag" },
    { 'e', "+smoke" },
    { 'f', "+activate" },
    { 'r', "+reload" },
    { KEY_TAB, "+scores" },
    { KEY_SPACE, "+gostand" },
    { KEY_CTRL, "toggleprone" },
    { 'c', "+stance" },
    { 't', "chatmodepublic" },
    { 'z', "+talk" },
    { 'y', "chatmodeteam" },
    { 'p', "chatmodeparty" },
    { KEY_PAUSE, "pause" }
};

struct alias_t
{
    const char* from;
    const char* to;
};

static const alias_t ALIASES[] =
{
    { "+usereload", "+activate" },
    { "+usereload", "+reload" },
    { "+activate", "+usereload" },
    { "+reload", "+usereload" },
    { "+speed_throw", "+toggleads_throw" },
    { "+toggleads_throw", "+speed_throw" },
    { "gocrouch", "+stance" },
    { "+stance", "gocrouch" },
    { "+stance", "togglecrouch" },
    { "togglecrouch", "+stance" },
    { "togglescores", "+scores" },
    { "+scores", "togglescores" },
    { "+breath_sprint", "+sprint" },
    { "+sprint", "+breath_sprint" },
    { "+holdbreath", "+breath_sprint" },
    { "+melee_breath", "+breath_sprint" },
    { "+melee_zoom", "+melee" },
    { "goprone", "toggleprone" },
    { "toggleprone", "goprone" },
    { "+prone", "toggleprone" }
};

static const alias_t SPECIAL_REDIRECTS[] =
{
    { "+ability", "+weaphero" },
    { "+cybercore_left", "+moveleft" },
    { "+cybercore_right", "+moveright" },
    { "+dwattack_left", "+attack" },
    { "+dwattack_right", "+speed_throw" },
    { "+lsleft", "+moveleft" },
    { "+lsright", "+moveright" },
    { "+lsup", "+forward" },
    { "+lsdown", "+back" }
};

struct key_name_entry_t
{
    uint8_t     key;
    const char* name;
};

static const key_name_entry_t KEY_NAMES[] =
{
    { 9, "TAB" }, { 13, "ENTER" }, { 27, "ESCAPE" }, { 32, "SPACE" }, { 127, "BACKSPACE" },
    { 151, "CAPSLOCK" }, { 153, "PAUSE" }, { 154, "UPARROW" }, { 155, "DOWNARROW" }, { 156, "LEFTARROW" },
    { 157, "RIGHTARROW" }, { 158, "ALT" }, { 159, "CTRL" }, { 160, "SHIFT" }, { 161, "INS" }, { 162, "DEL" },
    { 163, "PGDN" }, { 164, "PGUP" }, { 165, "HOME" }, { 166, "END" },
    { 167, "F1" }, { 168, "F2" }, { 169, "F3" }, { 170, "F4" }, { 171, "F5" }, { 172, "F6" },
    { 173, "F7" }, { 174, "F8" }, { 175, "F9" }, { 176, "F10" }, { 177, "F11" }, { 178, "F12" },
    { 182, "KP_HOME" }, { 183, "KP_UPARROW" }, { 184, "KP_PGUP" }, { 185, "KP_LEFTARROW" }, { 186, "KP_5" },
    { 187, "KP_RIGHTARROW" }, { 188, "KP_END" }, { 189, "KP_DOWNARROW" }, { 190, "KP_PGDN" },
    { 191, "KP_ENTER" }, { 192, "KP_INS" }, { 193, "KP_DEL" }, { 194, "KP_SLASH" }, { 195, "KP_MINUS" },
    { 196, "KP_PLUS" }, { 197, "KP_NUMLOCK" }, { 198, "KP_STAR" }, { 199, "KP_EQUALS" },
    { 200, "MOUSE1" }, { 201, "MOUSE2" }, { 202, "MOUSE3" }, { 203, "MOUSE4" }, { 204, "MOUSE5" },
    { 205, "MWHEELDOWN" }, { 206, "MWHEELUP" }
};

static uintptr_t g_base = 0;
static int32_t g_controller = FIRST_CONTROLLER;
static SceUserServiceUserId g_mouse_users[SCE_USER_SERVICE_MAX_LOGIN_USERS] = {};
static int g_mouse_user_count = 0;
static uint32_t g_mouse_users_next = 0;
static SceUserServiceUserId g_mouse_from = SCE_USER_SERVICE_USER_ID_INVALID;
static uint32_t g_frames = 0;
static bool g_dvars_made = false;
static bool g_config_loaded = false;
static uint32_t g_config_next = 0;
static uint32_t g_mouse_buttons = 0;
static float g_look_x = 0.0f;
static float g_look_y = 0.0f;
static float g_smooth_x = 0.0f;
static float g_smooth_y = 0.0f;
static float g_hip_tan = 0.0f;
static float g_sensitivity = DEFAULT_SENSITIVITY;
static float g_accel = 0.0f;
static float g_filter = 0.0f;
static float g_pitch = DEGREES_PER_COUNT;
static float g_yaw = DEGREES_PER_COUNT;
static bool g_freelook = true;
struct pointer_t
{
    float    x;
    float    y;
    bool     shown;
    uint64_t lua;
    char     root[ROOT_NAME_MAX];
    uint64_t root_lua;
    bool     pad_cursor;
    bool     pad_click;
    bool     touching;
    bool     touch_button;
    bool     back_swallowed;
    int32_t  pad_handle;
    int32_t  touch_id;
    int32_t  touch_x;
    int32_t  touch_y;
    uint32_t pad_retry_at;
    uint64_t press_at;
    bool     mouse_mode;
    bool     click_muted;
};

static pointer_t g_pointers[LOCAL_PLAYERS] = {};
static int g_root_notes = 0;
static int32_t g_controller_input[LOCAL_PLAYERS] = {};
static int32_t g_input_controller = -1;
static int32_t g_clicker = -1;
static bool g_mouse_used = false;
static bool g_simulating = false;
static int32_t g_capture = 0;
static bool g_shift = false;
static bool g_ctrl = false;
static int32_t g_prone_key = 0;
static uint32_t g_prone_down_at = 0;
static uint32_t g_prone_release_at = 0;
static uint32_t g_input_changed_at[4] = {};
static char g_saved_settings[256] = {};

static uint8_t g_hid_to_key[0xE8] = {};
static uint8_t g_sent_as[256] = {};
static uint8_t g_key_command[256] = {};
static uint8_t g_pressed[256] = {};

static void* IME_KeyboardEvent_s = nullptr;
static volatile bool g_real_keyboard = false;
static void* GPad_UpdateFeedbacks_s = nullptr;
static void* IN_Frame_s = nullptr;
static void* CL_CreateCmd_s = nullptr;
static void* CL_KeyEvent_s = nullptr;
static void* CL_SetLastInputDevice_s = nullptr;
static void* Lua_LastInputGamepad_s = nullptr;
static void* Lua_LastInputMouse_s = nullptr;
static void* Key_BindingText_s = nullptr;
static void* Key_SpecialText_s = nullptr;

static bool g_input_ready = false;
static bool g_text_ready = false;

static float absolute(float value)
{
    return value < 0.0f ? -value : value;
}

static float clamp(float value, float low, float high)
{
    if (!(value > low))
        return low;

    return value > high ? high : value;
}

static int32_t lower(int32_t key)
{
    return key >= 'A' && key <= 'Z' ? key + ('a' - 'A') : key;
}

static float parse_number(const char* text)
{
    float value = 0.0f;
    float step = 0.0f;
    float sign = 1.0f;

    if (text && *text == '-')
    {
        sign = -1.0f;
        ++text;
    }

    for (const char* at = text; at && *at; ++at)
    {
        if (*at >= '0' && *at <= '9')
        {
            if (step == 0.0f)
            {
                value = value * 10.0f + (float)(*at - '0');
            }
            else
            {
                value += (float)(*at - '0') * step;
                step *= 0.1f;
            }
        }
        else if (*at == '.' && step == 0.0f)
        {
            step = 0.1f;
        }
        else
        {
            break;
        }
    }

    return value * sign;
}

static void build_key_table()
{
    static const uint8_t fixed[][2] =
    {
        { 0x28, KEY_ENTER }, { 0x29, KEY_ESCAPE }, { 0x2A, KEY_BACKSPACE }, { 0x2B, KEY_TAB }, { 0x2C, KEY_SPACE },
        { 0x2D, '-' }, { 0x2E, '=' }, { 0x2F, '[' }, { 0x30, ']' }, { 0x31, '\\' }, { 0x33, ';' }, { 0x34, '\'' },
        { 0x35, '`' }, { 0x36, ',' }, { 0x37, '.' }, { 0x38, '/' }, { 0x39, 151 }, { 0x48, KEY_PAUSE },
        { 0x49, 161 }, { 0x4A, 165 }, { 0x4B, 164 }, { 0x4C, 162 }, { 0x4D, 166 }, { 0x4E, 163 },
        { 0x4F, KEY_RIGHT }, { 0x50, KEY_LEFT }, { 0x51, KEY_DOWN }, { 0x52, KEY_UP }, { 0x53, 197 },
        { 0x54, 194 }, { 0x55, 198 }, { 0x56, 195 }, { 0x57, 196 }, { 0x58, KEY_KP_ENTER }, { 0x59, 188 },
        { 0x5A, KEY_KP_DOWN }, { 0x5B, 190 }, { 0x5C, KEY_KP_LEFT }, { 0x5D, 186 }, { 0x5E, KEY_KP_RIGHT },
        { 0x5F, 182 }, { 0x60, KEY_KP_UP }, { 0x61, 184 }, { 0x62, 192 }, { 0x63, 193 }, { 0x67, 199 },
        { 0xE0, KEY_CTRL }, { 0xE1, KEY_SHIFT }, { 0xE2, 158 }, { 0xE4, KEY_CTRL }, { 0xE5, KEY_SHIFT }, { 0xE6, 158 }
    };

    for (int i = 0; i < 26; ++i)
        g_hid_to_key[0x04 + i] = (uint8_t)('A' + i);

    for (int i = 0; i < 9; ++i)
        g_hid_to_key[0x1E + i] = (uint8_t)('1' + i);

    g_hid_to_key[0x27] = '0';

    for (int i = 0; i < 12; ++i)
        g_hid_to_key[0x3A + i] = (uint8_t)(167 + i);

    for (const auto& pair : fixed)
        g_hid_to_key[pair[0]] = pair[1];
}

static uint32_t frame_time()
{
    return *(const uint32_t*)(g_base + t7_addr::input::frameTime);
}

static uintptr_t map_entry(int32_t lc)
{
    return g_base + t7_addr::client::localClients + (uintptr_t)lc * LOCAL_CLIENT_MAP_SIZE;
}

static int32_t local_client()
{
    for (int32_t i = 0; i < LOCAL_CLIENTS; ++i)
    {
        const uintptr_t entry = map_entry(i);

        if (*(const int32_t*)(entry + MAP_CONTROLLER) != g_controller)
            continue;

        const int32_t lc = *(const int32_t*)(entry + MAP_CLIENT);

        if (lc >= 0 && lc < LOCAL_CLIENTS)
            return lc;
    }

    return 0;
}

static int32_t last_input_of(int32_t lc)
{
    if (lc < 0 || lc >= LOCAL_CLIENTS)
        return INPUT_PAD;

    return *(const int32_t*)(map_entry(lc) + MAP_LAST_INPUT);
}

static bool kbm_last(int32_t lc)
{
    const int32_t device = last_input_of(lc);

    return device == INPUT_MOUSE_MOVE || device == INPUT_MOUSE_BUTTON || device == INPUT_KEYBOARD;
}

static uintptr_t client_ui(int32_t lc)
{
    return g_base + t7_addr::client::clientUi + (uintptr_t)lc * CLIENT_UI_SIZE;
}

static bool in_menu(int32_t lc)
{
    return (*(const int32_t*)(client_ui(lc) + 4) & CATCH_MENUS) != 0;
}

static bool in_match()
{
    const char* const map = (const char*)(g_base + t7_addr::client::currentMap);

    return map[0] && strcmp(map, FRONTEND_MAP) != 0;
}

static bool touch_pointer_allowed(int32_t lc)
{
    static bool ended_before = false;
    static bool match_over = false;

    const int32_t state = *(const int32_t*)(client_ui(lc) + 8);
    const char* const ended_text = t7_dvar_text(MATCH_ENDED_DVAR);
    const bool ended = ended_text && ended_text[0] == '1';

    if (state > CONNECTION_IDLE_MAX && state < CONNECTION_ACTIVE)
    {
        match_over = false;
        ended_before = ended;
        return false;
    }

    if (!in_match())
    {
        match_over = false;
        ended_before = ended;
        return true;
    }

    if (ended && !ended_before)
        match_over = true;

    ended_before = ended;

    return !match_over;
}

static bool lui_catches(int32_t lc)
{
    return (*(const int32_t*)(client_ui(lc) + 4) & CATCH_LUI) != 0 && t7_lua_mouse_ready();
}

static int32_t language_group()
{
    const uintptr_t dvar = *(const uintptr_t*)(g_base + t7_addr::input::languageDvar);
    const int32_t index = dvar ? ((int32_t (*)(uintptr_t))(g_base + t7_addr::input::Dvar_Int))(dvar) : 0;

    if (index < 0 || index >= (int32_t)sizeof(T7KbmStrings::k_languageGroup))
        return 0;

    return T7KbmStrings::k_languageGroup[index];
}

static const char* key_label(const char* token)
{
    const int32_t group = language_group();
    const char* english = nullptr;

    for (const T7KbmStrings::KeyText& entry : T7KbmStrings::k_keyTexts)
    {
        if (strcmp(entry.token, token) != 0)
            continue;

        if (entry.group == group)
            return entry.text;

        if (entry.group == 0)
            english = entry.text;
    }

    return english;
}

static const char* token_text(const char* token)
{
    const char* const text = ((localize_t)(g_base + t7_addr::input::SEH_Localize))(token, 0);

    if (text && strcmp(text, token) != 0)
        return text;

    const char* const label = key_label(token);

    if (label)
        return label;

    return text ? text : token;
}

static int32_t find_command(const char* name)
{
    if (!name || !name[0])
        return 0;

    for (int32_t i = 1; i < COMMAND_COUNT; ++i)
        if (str_equals_nocase(COMMANDS[i].name, name))
            return i;

    return 0;
}

static int32_t keys_for(int32_t command, int32_t* keys)
{
    if (command <= 0)
        return 0;

    int32_t count = 0;

    for (int32_t key = 1; key < 256 && count < 2; ++key)
        if (g_key_command[key] == command)
            keys[count++] = key;

    return count;
}

static int32_t keys_for_name(const char* name, int32_t* keys)
{
    int32_t count = keys_for(find_command(name), keys);

    for (const alias_t& alias : ALIASES)
    {
        if (count)
            break;

        if (str_equals_nocase(alias.from, name))
            count = keys_for(find_command(alias.to), keys);
    }

    return count;
}

static void key_text(int32_t key, char* out, size_t size)
{
    const char* const name = ((key_name_t)(g_base + t7_addr::input::Key_Name))(key, 1);
    char raw[64];

    str_copy(raw, sizeof(raw), name);

    if (raw[0] && raw[0] != '^' && raw[1])
        str_copy(out, size, token_text(raw));
    else
        str_copy(out, size, raw);
}

static int32_t kbm_binding_text(const char* command, char* out, bool first_only)
{
    int32_t keys[2];
    const int32_t count = keys_for_name(command, keys);

    if (!count)
    {
        str_copy(out, 256, token_text("KEY_UNBOUND"));
        return 0;
    }

    char first[128];

    key_text(keys[0], first, sizeof(first));

    if (count == 1 || first_only)
    {
        str_copy(out, 256, first);
        return 1;
    }

    char second[128];
    char either[64];

    key_text(keys[1], second, sizeof(second));
    str_copy(either, sizeof(either), token_text("KEY_OR"));
    snprintf(out, 256, "%s %s %s", first, either, second);

    return 2;
}

static bool kbm_special_text(const char* command, char* out)
{
    if (str_equals_nocase(command, "+forward") || str_equals_nocase(command, "+back") || str_equals_nocase(command, "+moveleft") || str_equals_nocase(command, "+moveright"))
        return false;

    for (const alias_t& redirect : SPECIAL_REDIRECTS)
    {
        if (str_equals_nocase(command, redirect.from))
        {
            kbm_binding_text(redirect.to, out, false);
            return true;
        }
    }

    char parts[4][128];

    if (str_equals_nocase(command, "+movestick"))
    {
        kbm_binding_text("+forward", parts[0], true);
        kbm_binding_text("+back", parts[1], true);
        kbm_binding_text("+moveleft", parts[2], true);
        kbm_binding_text("+moveright", parts[3], true);
        snprintf(out, 256, "%s,%s,%s,%s", parts[0], parts[1], parts[2], parts[3]);
        return true;
    }

    if (str_equals_nocase(command, "+strafestick"))
    {
        kbm_binding_text("+moveleft", parts[0], true);
        kbm_binding_text("+moveright", parts[1], true);
        snprintf(out, 256, "%s,%s", parts[0], parts[1]);
        return true;
    }

    if (str_equals_nocase(command, "+actionslots"))
    {
        kbm_binding_text("+actionslot 1", parts[0], true);
        kbm_binding_text("+actionslot 2", parts[1], true);
        kbm_binding_text("+actionslot 4", parts[2], true);
        kbm_binding_text("+actionslot 3", parts[3], true);
        snprintf(out, 256, "%s,%s,%s,%s", parts[0], parts[1], parts[2], parts[3]);
        return true;
    }

    if (str_equals_nocase(command, "+lookstick") || str_equals_nocase(command, "+rsleft") || str_equals_nocase(command, "+rsright") || str_equals_nocase(command, "+rsup") || str_equals_nocase(command, "+rsdown"))
    {
        str_copy(out, 256, "MOUSE");
        return true;
    }

    return false;
}

static const char* cfg_key_name(int32_t key, char* single)
{
    for (const key_name_entry_t& entry : KEY_NAMES)
        if (entry.key == key)
            return entry.name;

    if (key > ' ' && key < 127 && key != '"')
    {
        single[0] = ascii_upper((char)key);
        single[1] = 0;
        return single;
    }

    return nullptr;
}

static int32_t parse_cfg_key(const char* name)
{
    if (!name || !name[0])
        return 0;

    for (const key_name_entry_t& entry : KEY_NAMES)
        if (str_equals_nocase(entry.name, name))
            return entry.key;

    if (!name[1] && name[0] > ' ' && name[0] < 127)
        return lower((uint8_t)name[0]);

    return 0;
}

static bool is_pad_key(int32_t key)
{
    return (key >= 1 && key <= 6) || (key >= 14 && key <= 25) || (key >= 28 && key <= 31);
}

static void reset_binds()
{
    memset(g_key_command, 0, sizeof(g_key_command));

    for (const default_bind_t& bind : DEFAULT_BINDS)
        g_key_command[bind.key] = (uint8_t)find_command(bind.command);
}

static void settings_snapshot(char* out, size_t size)
{
    size_t used = 0;

    out[0] = 0;

    for (const t7_setting_t& setting : T7_CONTROLS)
    {
        const char* const value = t7_dvar_text(setting.name);
        const int wrote = snprintf(out + used, size - used, "%s;", value ? value : "");

        if (wrote <= 0 || (size_t)wrote >= size - used)
            break;

        used += (size_t)wrote;
    }
}

static bool config_path(char* out, size_t size)
{
    return t7_user_file(g_controller, T7_BINDS_FILE, out, size);
}

static void save_shared_settings()
{
    char path[260];

    if (!t7_user_file(0, T7_SETTINGS_FILE, path, sizeof(path)))
        return;

    constexpr size_t SHARED_COUNT = T7_CONTROLS_COUNT - T7_CONTROLS_MOUSE_COUNT;
    char keys_text[SHARED_COUNT][64];
    char lines_text[SHARED_COUNT][128];
    const char* keys[SHARED_COUNT];
    const char* lines[SHARED_COUNT];

    for (size_t i = 0; i < SHARED_COUNT; ++i)
    {
        const t7_setting_t& setting = T7_CONTROLS[T7_CONTROLS_MOUSE_COUNT + i];
        const char* const value = t7_dvar_text(setting.name);

        snprintf(keys_text[i], sizeof(keys_text[i]), "%s %s", SET_WORD, setting.name);
        snprintf(lines_text[i], sizeof(lines_text[i]), "%s %s %s", SET_WORD, setting.name, value && value[0] ? value : setting.fallback);
        keys[i] = keys_text[i];
        lines[i] = lines_text[i];
    }

    if (!console_config_set_many_in(path, keys, lines, (int)SHARED_COUNT))
        log_warning("kbm", "Couldn't write %s.", path);
}

static void restore_shared_setting(const console_args_t& args, void*)
{
    if (args.argc < 3 || !str_equals_nocase(args.argv[0], SET_WORD))
        return;

    for (size_t i = T7_CONTROLS_MOUSE_COUNT; i < T7_CONTROLS_COUNT; ++i)
        if (str_equals_nocase(T7_CONTROLS[i].name, args.argv[1]))
            t7_dvar_set(T7_CONTROLS[i].name, args.argv[2]);
}

static void load_shared_settings()
{
    char path[260];

    if (t7_user_file(0, T7_SETTINGS_FILE, path, sizeof(path)))
        console_config_each(path, restore_shared_setting, nullptr);
}

static char* next_word(char*& at);

static bool foreign_line(const char* line)
{
    std::string copy = line;
    char* at = copy.data();
    char* const verb = next_word(at);

    if (!verb)
        return false;

    if (str_equals_nocase(verb, "bind"))
    {
        char* const key = next_word(at);

        return key && !parse_cfg_key(key);
    }

    if (!str_equals_nocase(verb, SET_WORD))
        return true;

    char* const name = next_word(at);

    if (!name)
        return false;

    for (const t7_setting_t& setting : T7_CONTROLS)
        if (str_equals_nocase(setting.name, name))
            return false;

    return true;
}

static void keep_foreign_lines(const char* path, std::string& out)
{
    size_t length = 0;
    uint8_t* const data = file_read_all(path, SIZE_MAX, &length);

    if (!data)
        return;

    for (char* line = (char*)data; line && *line;)
    {
        char* const end = strchr(line, '\n');

        if (end)
            *end = 0;

        const size_t span = strlen(line);

        if (span && line[span - 1] == '\r')
            line[span - 1] = 0;

        if (foreign_line(line))
            out += std::string(line) + "\n";

        line = end ? end + 1 : nullptr;
    }

    codx_free(data);
}

static void save_config()
{
    char path[260];

    if (!g_config_loaded || !config_path(path, sizeof(path)))
        return;

    save_shared_settings();

    std::string text;
    char single[2];

    for (int32_t key = 1; key < 256; ++key)
    {
        const int32_t command = g_key_command[key];
        const char* const name = command ? cfg_key_name(key, single) : nullptr;

        if (!name)
            continue;

        text += std::string("bind ") + name + " \"" + COMMANDS[command].name + "\"\n";
    }

    for (size_t i = 0; i < T7_CONTROLS_MOUSE_COUNT; ++i)
    {
        const t7_setting_t& setting = T7_CONTROLS[i];
        const char* const value = t7_dvar_text(setting.name);

        text += std::string(SET_WORD) + " " + setting.name + " \"" + (value && value[0] ? value : setting.fallback) + "\"\n";
    }

    keep_foreign_lines(path, text);

    if (!file_write_atomic(path, text.data(), text.size()))
    {
        log_warning("kbm", "Couldn't write %s.", path);
        return;
    }

    settings_snapshot(g_saved_settings, sizeof(g_saved_settings));
}

static char* next_word(char*& at)
{
    while (*at == ' ' || *at == '\t')
        ++at;

    if (!*at)
        return nullptr;

    char* const start = at;

    while (*at && *at != ' ' && *at != '\t')
        ++at;

    if (*at)
        *at++ = 0;

    return start;
}

static void apply_config_line(char* line, bool& any_bind)
{
    char* at = line;
    char* const verb = next_word(at);
    char* const name = verb ? next_word(at) : nullptr;

    if (!name)
        return;

    while (*at == ' ' || *at == '\t')
        ++at;

    size_t length = strlen(at);

    while (length && (at[length - 1] == ' ' || at[length - 1] == '\t' || at[length - 1] == '\r'))
        at[--length] = 0;

    if (length >= 2 && at[0] == '"' && at[length - 1] == '"')
    {
        at[--length] = 0;
        ++at;
    }

    if (str_equals_nocase(verb, "bind"))
    {
        const int32_t key = parse_cfg_key(name);
        const int32_t command = find_command(at);

        if (key > 0 && key < 256 && !is_pad_key(key) && command)
        {
            g_key_command[key] = (uint8_t)command;
            any_bind = true;
        }

        return;
    }

    if (str_equals_nocase(verb, "set") && at[0])
        for (const t7_setting_t& setting : T7_CONTROLS)
            if (str_equals_nocase(setting.name, name))
                t7_dvar_set(setting.name, at);
}

static bool g_binds_missing = false;

static bool load_config()
{
    char path[260];

    if (!config_path(path, sizeof(path)) || !t7_user_id(g_controller))
        return false;

    for (const t7_setting_t& setting : T7_CONTROLS)
        t7_dvar_set(setting.name, setting.fallback);

    load_shared_settings();

    size_t size = 0;
    uint8_t* const data = file_read_all(path, SIZE_MAX, &size);

    if (!data)
    {
        reset_binds();
        g_binds_missing = true;
        return true;
    }

    char* const text = (char*)data;

    memset(g_key_command, 0, sizeof(g_key_command));

    bool any_bind = false;

    for (char* line = text; line && *line;)
    {
        char* const end = strchr(line, '\n');

        if (end)
            *end = 0;

        apply_config_line(line, any_bind);
        line = end ? end + 1 : nullptr;
    }

    codx_free(text);

    if (!any_bind)
    {
        reset_binds();
        g_binds_missing = true;
    }

    return true;
}

static void read_settings()
{
    const char* const sensitivity = t7_dvar_text(T7_CONTROLS[T7_CONTROLS_SENSITIVITY].name);
    const float value = sensitivity ? parse_number(sensitivity) : DEFAULT_SENSITIVITY;

    g_sensitivity = value > 0.0f ? value : DEFAULT_SENSITIVITY;

    const char* const pitch = t7_dvar_text(T7_CONTROLS[T7_CONTROLS_PITCH].name);

    g_pitch = pitch ? clamp(parse_number(pitch), -1.0f, 1.0f) : DEGREES_PER_COUNT;

    const char* const yaw = t7_dvar_text(T7_CONTROLS[T7_CONTROLS_YAW].name);

    g_yaw = yaw ? clamp(parse_number(yaw), -1.0f, 1.0f) : DEGREES_PER_COUNT;

    const char* const accel = t7_dvar_text(T7_CONTROLS[T7_CONTROLS_ACCEL].name);

    g_accel = accel ? clamp(parse_number(accel), 0.0f, 1.0f) : 0.0f;

    const char* const filter = t7_dvar_text(T7_CONTROLS[T7_CONTROLS_FILTER].name);

    g_filter = filter ? clamp(parse_number(filter), 0.0f, 10.0f) : 0.0f;

    const char* const freelook = t7_dvar_text(T7_CONTROLS[T7_CONTROLS_FREELOOK].name);

    g_freelook = !freelook || atoi(freelook) != 0;

    if (!g_config_loaded)
        return;

    char snapshot[256];

    settings_snapshot(snapshot, sizeof(snapshot));

    if (strcmp(snapshot, g_saved_settings) != 0)
        save_config();
}

static void sync_engine_binds()
{
    const uintptr_t keys = g_base + t7_addr::input::keyStates + (uintptr_t)local_client() * KEY_STATES_SIZE + KEY_BINDINGS;

    for (int32_t key = 1; key < 256; ++key)
    {
        if (is_pad_key(key) || key == KEY_ESCAPE || key == KEY_CONSOLE || (key >= 'A' && key <= 'Z'))
            continue;

        int32_t* const slot = (int32_t*)(keys + (uintptr_t)key * KEY_STRIDE);
        const command_t& command = COMMANDS[g_key_command[key]];
        const int32_t wanted = command.kind == KIND_ENGINE ? command.value : 0;

        if (slot[0] != wanted)
            slot[0] = wanted;

        if (slot[1] != 0)
            slot[1] = 0;
    }
}

static bool valid_player(int32_t controller)
{
    return controller >= 0 && controller < LOCAL_PLAYERS;
}

static int32_t client_for(int32_t controller)
{
    for (int32_t i = 0; i < LOCAL_CLIENTS; ++i)
    {
        const uintptr_t entry = map_entry(i);

        if (*(const int32_t*)(entry + MAP_CONTROLLER) != controller)
            continue;

        const int32_t lc = *(const int32_t*)(entry + MAP_CLIENT);

        if (lc >= 0 && lc < LOCAL_CLIENTS)
            return lc;
    }

    return 0;
}

static void note_clicker(int32_t controller)
{
    if (!valid_player(controller) || controller == g_clicker)
        return;

    char text[8];

    g_clicker = controller;
    snprintf(text, sizeof(text), "%d", controller);
    t7_dvar_set(T7_KBM_CLICKER, text);
}

static const char* root_name_for(int32_t controller)
{
    if (*(const uint8_t*)(g_base + t7_addr::lua::luiRootSplit) == 0)
    {
        const uintptr_t player = g_base + t7_addr::lua::luiRootPerPlayer + (uintptr_t)controller * ROOT_PER_PLAYER_SIZE;

        if (*(const uint8_t*)(player + ROOT_PER_PLAYER_USED) != 0)
            return (const char*)(player + ROOT_PER_PLAYER_NAME);
    }

    return (const char*)(g_base + t7_addr::lua::luiRootShared);
}

static void post_event(const char* name)
{
    const uint64_t L = *(const uint64_t*)(g_base + t7_addr::lua::luaState);

    if (!L || !t7_lua_mouse_ready())
        return;

    lui_event_t event;

    memset(&event, 0, sizeof(event));

    ((event_begin_t)(g_base + t7_addr::lua::LUI_EventBegin))(&event, L, root_name_for(g_controller), name);

    if (!event.bytes[EVENT_POPULATED])
    {
        ((field_int_t)(g_base + t7_addr::lua::LUI_FieldInt))("controller", (int32_t)g_controller, L);
        ((field_bool_t)(g_base + t7_addr::lua::LUI_FieldBool))("immediate", 1, L);
        event.bytes[EVENT_POPULATED] = 1;
    }

    ((event_end_t)(g_base + t7_addr::lua::LUI_EventEnd))(&event);
}

static void post_mouse_move(uint64_t L, const char* root, uintptr_t element, float x, float y, int32_t controller)
{
    lui_event_t event;

    memset(&event, 0, sizeof(event));

    ((event_begin_t)(g_base + t7_addr::lua::LUI_EventBegin))(&event, L, root, "mousemove");

    if (!event.bytes[EVENT_POPULATED])
    {
        const float width = element ? *(const float*)(element + ROOT_WIDTH) : 1280.0f;
        const float height = element ? *(const float*)(element + ROOT_HEIGHT) : 720.0f;

        ((field_string_t)(g_base + t7_addr::lua::LUI_FieldString))("rootName", root, L);
        ((field_float_t)(g_base + t7_addr::lua::LUI_FieldFloat))("x", L, (x - 0.5f) * width);
        ((field_float_t)(g_base + t7_addr::lua::LUI_FieldFloat))("y", L, (y - 0.5f) * height);
        ((field_int_t)(g_base + t7_addr::lua::LUI_FieldInt))("controller", controller, L);
        ((field_bool_t)(g_base + t7_addr::lua::LUI_FieldBool))("immediate", 1, L);
        ((field_bool_t)(g_base + t7_addr::lua::LUI_FieldBool))("waitingForKeyBind", g_capture != 0 && controller == g_controller ? 1 : 0, L);
        event.bytes[EVENT_POPULATED] = 1;
    }

    ((event_end_t)(g_base + t7_addr::lua::LUI_EventEnd))(&event);
}

static void send_mouse_move(int32_t controller, float x, float y)
{
    const uint64_t L = *(const uint64_t*)(g_base + t7_addr::lua::luaState);

    if (!L || !t7_lua_mouse_ready() || !valid_player(controller))
        return;

    pointer_t& pointer = g_pointers[controller];
    const char* const root = root_name_for(controller);

    if ((L != pointer.root_lua || strcmp(pointer.root, root) != 0) && g_root_notes < ROOT_NOTES_MAX)
    {
        ++g_root_notes;
    }

    if (pointer.root[0] && L == pointer.root_lua && strcmp(pointer.root, root) != 0)
    {
        const uintptr_t old = ((find_root_t)(g_base + t7_addr::lua::LUI_FindRoot))(pointer.root, L);

        if (old)
            post_mouse_move(L, pointer.root, old, CURSOR_HIDDEN, CURSOR_HIDDEN, controller);
    }

    snprintf(pointer.root, sizeof(pointer.root), "%s", root);
    pointer.root_lua = L;

    post_mouse_move(L, root, ((find_root_t)(g_base + t7_addr::lua::LUI_FindRoot))(root, L), x, y, controller);
}

static void hide_cursor(int32_t controller)
{
    if (!valid_player(controller) || !g_pointers[controller].shown)
        return;

    g_pointers[controller].shown = false;
    send_mouse_move(controller, CURSOR_HIDDEN, CURSOR_HIDDEN);
}

static void cancel_capture()
{
    if (!g_capture)
        return;

    g_capture = 0;
    post_event("key_bound");
}

static bool pad_active(int32_t controller)
{
    if (controller < 0 || controller >= LOCAL_CLIENTS)
        return false;

    const uintptr_t pad = g_base + t7_addr::input::gamepads + (uintptr_t)controller * GAMEPAD_SIZE;
    const uint16_t buttons = *(const uint16_t*)(pad + PAD_BUTTONS);
    const uint16_t previous = *(const uint16_t*)(pad + PAD_PREVIOUS);

    if ((buttons & (uint16_t)~previous) != 0)
        return true;

    for (uintptr_t at = 0; at < 4; ++at)
        if (absolute(*(const float*)(pad + PAD_STICKS + at * 4)) > STICK_ACTIVE)
            return true;

    return *(const float*)(pad + PAD_LEFT_TRIGGER) > TRIGGER_ACTIVE || *(const float*)(pad + PAD_RIGHT_TRIGGER) > TRIGGER_ACTIVE;
}

static void end_pad_cursor(int32_t controller);
static void on_key(int32_t key, bool down, bool repeat);

static void set_last_input_for(int32_t controller, int32_t lc, int32_t device)
{
    if (!g_input_ready || lc < 0 || lc >= LOCAL_CLIENTS || !valid_player(controller))
        return;

    const pointer_t& pointer = g_pointers[controller];
    const bool pad = device == INPUT_PAD || device == INPUT_REMOTE_PAD;

    if (pad && pointer.mouse_mode && pointer.pad_cursor)
        return;

    if (pad && !pad_active(controller))
        return;

    if (pad)
        end_pad_cursor(controller);

    g_input_controller = controller;
    g_controller_input[controller] = device;

    if (t7_user_controller_of(lc) != controller)
        return;

    int32_t* const last = (int32_t*)(map_entry(lc) + MAP_LAST_INPUT);
    const int32_t old = *last;

    if (old == device)
        return;

    const uint32_t now = frame_time();

    if (device != INPUT_MOUSE_BUTTON && now - g_input_changed_at[lc] < INPUT_SWITCH_MS)
        return;

    g_input_changed_at[lc] = now;
    *last = device;

    const bool gamepad_switch = old == INPUT_PAD || device == INPUT_PAD;

    ((input_notify_t)(g_base + t7_addr::input::CL_NotifyInputDevice))(lc, gamepad_switch ? 1 : 0);

    if (gamepad_switch)
        ((pad_bindings_t)(g_base + t7_addr::input::CL_LoadPadBindings))(controller);

    if (pad)
    {
        if (controller == g_controller)
            cancel_capture();

        hide_cursor(controller);
    }
}

static void set_last_input(int32_t lc, int32_t device)
{
    const int32_t controller = t7_user_controller_of(lc);

    set_last_input_for(valid_player(controller) ? controller : g_controller, lc, device);
}

static uint64_t CL_SetLastInputDevice_d(uint64_t a1, uint64_t a2, uint64_t, uint64_t, uint64_t, uint64_t, double, double, double, double, double, double, double, double)
{
    const int32_t device = (int32_t)a2;

    if (device == INPUT_PAD || device == INPUT_REMOTE_PAD)
        set_last_input((int32_t)a1, device);

    return 0;
}

static int32_t device_for_argument(uintptr_t L)
{
    const uintptr_t first = *(const uintptr_t*)(L + LUA_STATE_BASE);
    const uintptr_t top = *(const uintptr_t*)(L + LUA_STATE_TOP);
    int32_t controller = -1;

    if (first < top && (*(const uint32_t*)first & 0xF) == LUA_NUMBER)
        controller = (int32_t)*(const float*)(first + 8);

    if (controller < 0)
        controller = g_input_controller;

    if (controller < 0)
        return last_input_of(*(const int32_t*)(g_base + t7_addr::input::primaryClient));

    for (int32_t i = 0; i < LOCAL_CLIENTS; ++i)
    {
        const uintptr_t entry = map_entry(i);

        if (*(const int32_t*)(entry + MAP_CONTROLLER) == controller)
            return last_input_of(*(const int32_t*)(entry + MAP_CLIENT));
    }

    return controller < LOCAL_PLAYERS ? g_controller_input[controller] : INPUT_PAD;
}

static uint64_t push_bool(uintptr_t L, bool value)
{
    uint32_t* const top = *(uint32_t**)(L + LUA_STATE_TOP);

    top[2] = value ? 1u : 0u;
    top[0] = LUA_BOOL;
    *(uint32_t**)(L + LUA_STATE_TOP) = top + 4;

    return 1;
}

static uint64_t Lua_LastInputGamepad_d(uint64_t L)
{
    const int32_t device = device_for_argument((uintptr_t)L);

    return push_bool((uintptr_t)L, device == INPUT_PAD || device == INPUT_REMOTE_PAD);
}

static uint64_t Lua_LastInputMouse_d(uint64_t L)
{
    const int32_t device = device_for_argument((uintptr_t)L);

    return push_bool((uintptr_t)L, device == INPUT_MOUSE_MOVE || device == INPUT_MOUSE_BUTTON);
}

static uint64_t Key_BindingText_d(HOOK_ARGS)
{
    const char* const command = (const char*)a2;
    char* const out = (char*)a3;

    if (!command || !out || !kbm_last((int32_t)a1))
        return ((hook_passthrough_t)Key_BindingText_s)(HOOK_FORWARD);

    return (uint64_t)(uint32_t)kbm_binding_text(command, out, (a5 & 0xFF) != 0);
}

static uint64_t Key_SpecialText_d(HOOK_ARGS)
{
    const char* const command = (const char*)a2;
    char* const out = (char*)a3;

    if (!command || !out || !kbm_last((int32_t)a1))
        return ((hook_passthrough_t)Key_SpecialText_s)(HOOK_FORWARD);

    return kbm_special_text(command, out) ? 1 : 0;
}

static void send_key(int32_t lc, int32_t key, int32_t down, bool repeat)
{
    ((key_event_t)(g_base + t7_addr::input::CL_KeyEvent))(lc, key, down, (int32_t)frame_time(), 0, repeat ? 1 : 0);
}

static void send_menu_key(int32_t lc, int32_t key, int32_t down, bool repeat)
{
    t7_pad_binds_quiet(lc, key, true);
    send_key(lc, key, down, repeat);
    t7_pad_binds_quiet(lc, key, false);
}

static void exec_binding(int32_t lc, int32_t command, int32_t key)
{
    ((exec_binding_t)(g_base + t7_addr::input::CL_ExecBinding))(lc, command, key, 1.0f);
}

static kbutton_t* button_at(int32_t lc, int32_t offset)
{
    return (kbutton_t*)(g_base + t7_addr::input::kButtons + (uintptr_t)lc * KBUTTONS_SIZE + (uintptr_t)offset);
}

static void press_button(kbutton_t* button, int32_t key)
{
    button->value = 1.0f;

    if (button->down[0] == key || button->down[1] == key)
        return;

    if (!button->down[0])
        button->down[0] = key;
    else if (!button->down[1])
        button->down[1] = key;
    else
        return;

    if (button->active)
        return;

    button->downtime = frame_time();
    button->active = 1;
    button->was_pressed = 1;
}

static void release_button(kbutton_t* button, int32_t key)
{
    if (button->down[0] == key)
        button->down[0] = 0;
    else if (button->down[1] == key)
        button->down[1] = 0;
    else
        return;

    if (button->down[0] || button->down[1])
        return;

    button->active = 0;
    button->msec += frame_time() - button->downtime;
    button->value = 0.0f;
}

static void open_chat(int32_t lc, int32_t mode)
{
    if (overlay_visible() || input_dialog_open())
        return;

    if (mode == INPUT_REQUEST_CHAT_TEAM)
        edit_chat_open("say_team", "Say Team:", lc);
    else if (mode == INPUT_REQUEST_CHAT_PARTY)
        edit_chat_open("say_party", "Say Party:", lc);
    else
        edit_chat_open("say", "Say:", lc);
}

static void run_command(int32_t lc, int32_t key, int32_t id, bool down)
{
    const command_t& command = COMMANDS[id];
    const uint32_t now = frame_time();

    switch (command.kind)
    {
    case KIND_BUTTON:
        if (down)
            press_button(button_at(lc, command.value), key);
        else
            release_button(button_at(lc, command.value), key);
        break;
    case KIND_SCORES:
        exec_binding(lc, command.value, key);
        break;
    case KIND_PRONE:
        if (down)
        {
            if (g_prone_key)
                exec_binding(lc, command.value + 1, g_prone_key);

            exec_binding(lc, command.value, key);
            g_prone_key = key;
            g_prone_down_at = now;
            g_prone_release_at = 0;
        }
        else if (g_prone_key == key)
        {
            if (now - g_prone_down_at >= PRONE_HOLD_MS)
            {
                exec_binding(lc, command.value + 1, key);
                g_prone_key = 0;
            }
            else
            {
                g_prone_release_at = g_prone_down_at + PRONE_HOLD_MS;
            }
        }
        break;
    case KIND_HERO:
        exec_binding(lc, down ? BIND_FRAG : BIND_FRAG + 1, key);
        exec_binding(lc, down ? BIND_SMOKE : BIND_SMOKE + 1, key);
        break;
    case KIND_WEAPON_PREVIOUS:
        if (down)
            ((cbuf_add_text_t)(g_base + t7_addr::console::Cbuf_AddText))(lc, "weapprev\n");
        break;
    case KIND_CHAT:
        if (down)
            open_chat(lc, (int32_t)command.value);
        break;
    default:
        break;
    }
}

static void release_prone(int32_t lc)
{
    if (!g_prone_key || !g_prone_release_at || (int32_t)(frame_time() - g_prone_release_at) < 0)
        return;

    exec_binding(lc, 26, g_prone_key);
    g_prone_key = 0;
    g_prone_release_at = 0;
}

static void poll_capture()
{
    const char* const text = t7_dvar_text(T7_KBM_CAPTURE);

    if (!text || !text[0] || (text[0] == '0' && !text[1]))
        return;

    const int32_t command = find_command(text);

    t7_dvar_set(T7_KBM_CAPTURE, "0");

    if (command)
        g_capture = command;
    else
        post_event("key_bound");
}

static void poll_reset()
{
    const char* const text = t7_dvar_text(T7_KBM_RESET);

    if (!text || atoi(text) == 0)
        return;

    t7_dvar_set(T7_KBM_RESET, "0");
    reset_binds();

    for (size_t i = 0; i < T7_CONTROLS_MOUSE_COUNT; ++i)
        t7_dvar_set(T7_CONTROLS[i].name, T7_CONTROLS[i].fallback);

    read_settings();
    sync_engine_binds();
    save_config();
    post_event("options_refresh");
}

static bool capture_key(int32_t key)
{
    poll_capture();

    if (!g_capture)
        return false;

    g_sent_as[key] = SWALLOWED;

    if (key == KEY_CONSOLE)
        return true;

    if (key == KEY_ESCAPE)
    {
        cancel_capture();
        return true;
    }

    int32_t keys[2];
    const int32_t count = keys_for(g_capture, keys);

    if (key == KEY_BACKSPACE || count >= 2)
        for (int32_t i = 0; i < count; ++i)
            g_key_command[keys[i]] = 0;

    if (key != KEY_BACKSPACE)
        g_key_command[key] = (uint8_t)g_capture;

    g_capture = 0;
    sync_engine_binds();
    save_config();
    post_event("key_bound");

    return true;
}

static int32_t menu_key(int32_t key, bool mouse)
{
    switch (key)
    {
    case KEY_MOUSE1:
        return mouse ? key : PAD_A;
    case KEY_MOUSE2:
        return mouse ? key : PAD_B;
    case KEY_ENTER:
    case KEY_KP_ENTER:
        return PAD_A;
    case KEY_BACKSPACE:
        return PAD_B;
    case KEY_UP:
    case KEY_KP_UP:
    case KEY_WHEEL_UP:
        return PAD_UP;
    case KEY_DOWN:
    case KEY_KP_DOWN:
    case KEY_WHEEL_DOWN:
        return PAD_DOWN;
    case KEY_LEFT:
    case KEY_KP_LEFT:
        return PAD_LEFT;
    case KEY_RIGHT:
    case KEY_KP_RIGHT:
        return PAD_RIGHT;
    default:
        return key;
    }
}

static void console_wheel(int direction)
{
    if (g_shift)
        edit_history_browse(-direction);
    else
        overlay_scroll(direction * (g_ctrl ? CONSOLE_WHEEL_FAST : CONSOLE_WHEEL));
}

static void console_scroll_key(int32_t key, bool repeat)
{
    switch (key)
    {
    case KEY_ESCAPE:
        if (!repeat && !edit_cancel_selection())
            input_request(INPUT_REQUEST_CONSOLE, 0);
        break;
    case KEY_WHEEL_UP:
    case KEY_WHEEL_DOWN:
        console_wheel(key == KEY_WHEEL_UP ? 1 : -1);
        break;
    case KEY_HOME:
        if (g_ctrl)
            overlay_scroll(CONSOLE_ENDS);
        break;
    case KEY_END:
        if (g_ctrl)
            overlay_scroll(-CONSOLE_ENDS);
        break;
    case KEY_PAGE_UP:
        overlay_scroll(CONSOLE_PAGE);
        break;
    case KEY_PAGE_DOWN:
        overlay_scroll(-CONSOLE_PAGE);
        break;
    default:
        break;
    }
}

struct shortcut_t
{
    int32_t controller;
    char key;
    bool down;
};

static constexpr int32_t SHORTCUT_QUEUE = 16;
static shortcut_t g_shortcuts[SHORTCUT_QUEUE];
static int32_t g_shortcut_count = 0;

static void queue_shortcut(int32_t lc, int32_t lowered, bool down)
{
    char key = 0;

    if (lowered >= 'a' && lowered <= 'z')
        key = (char)(lowered - 'a' + 'A');
    else if (lowered >= '0' && lowered <= '9')
        key = (char)lowered;

    if (!key || g_shortcut_count >= SHORTCUT_QUEUE || edit_text_active() || !lui_catches(lc))
        return;

    g_shortcuts[g_shortcut_count++] = { t7_user_controller_of(lc), key, down };
}

static void shortcut_frame()
{
    if (g_shortcut_count == 0)
        return;

    char lua[256];

    for (int32_t index = 0; index < g_shortcut_count; ++index)
    {
        const shortcut_t& shortcut = g_shortcuts[index];

        snprintf(lua, sizeof(lua),
            "local m=Engine.GetModel(Engine.GetModelForController(%d),\"KeyPressBits\") "
            "if m then Engine.SetModelValue(Engine.CreateModel(m,\"%c\"),%d) end",
            shortcut.controller, shortcut.key, shortcut.down ? 1 : 0);
        t7_lua_run(lua);
    }

    g_shortcut_count = 0;
}

static void on_key(int32_t key, bool down, bool repeat)
{
    const int32_t lc = local_client();
    const int32_t lowered = lower(key);

    if (lowered <= 0 || lowered > 255)
        return;

    if (lowered == KEY_SHIFT)
        g_shift = down;

    if (lowered == KEY_CTRL)
        g_ctrl = down;

    if (lowered == KEY_CONSOLE)
    {
        poll_capture();

        if (!g_capture)
        {
            if (down && !repeat && !input_dialog_open())
                input_request(g_shift ? INPUT_REQUEST_LOG : INPUT_REQUEST_CONSOLE, lc);

            return;
        }
    }

    if (down && overlay_visible())
    {
        console_scroll_key(key, repeat);
        return;
    }

    if (down && input_dialog_open())
        return;

    if (down && !repeat)
    {
        if (lowered == KEY_MOUSE1)
            note_clicker(g_controller);

        set_last_input_for(g_controller, lc, lowered >= KEY_MOUSE1 ? INPUT_MOUSE_BUTTON : INPUT_KEYBOARD);

        if (!g_sent_as[lowered] && capture_key(lowered))
            return;
    }

    const bool menu = in_menu(lc);

    if (down && repeat)
    {
        const uint8_t sent = g_sent_as[lowered];

        if (menu && sent && sent != SWALLOWED)
        {
            if (is_pad_key(sent))
                send_menu_key(lc, sent, 2, false);
            else
                send_key(lc, sent, 1, true);
        }

        return;
    }

    if (down)
    {
        if (g_sent_as[lowered])
            return;

        const int32_t send = menu ? menu_key(key, lui_catches(lc)) : key;

        g_sent_as[lowered] = (uint8_t)send;

        if (menu)
            send_menu_key(lc, send, 1, false);
        else
            send_key(lc, send, 1, false);

        if (menu)
        {
            queue_shortcut(lc, lowered, true);
            return;
        }

        g_pressed[lowered] = g_key_command[lowered];

        if (g_pressed[lowered])
            run_command(lc, lowered, g_pressed[lowered], true);

        return;
    }

    const uint8_t sent = g_sent_as[lowered];

    g_sent_as[lowered] = 0;

    if (sent != SWALLOWED)
    {
        if (menu)
            send_menu_key(lc, sent ? sent : key, 0, false);
        else
            send_key(lc, sent ? sent : key, 0, false);
    }

    if (menu)
        queue_shortcut(lc, lowered, false);

    if (g_pressed[lowered])
    {
        run_command(lc, lowered, g_pressed[lowered], false);
        g_pressed[lowered] = 0;
    }
}

static void release_keyboard()
{
    g_shift = false;

    for (int32_t key = 1; key < KEY_MOUSE1; ++key)
        if (g_sent_as[key])
            on_key(key, false, false);
}

static void claim_controller(int32_t controller);

static void IME_KeyboardEvent_d(void* arg, const SceImeEvent* event)
{
    if (event != nullptr && event->id == SCE_IME_KEYBOARD_EVENT_CONNECTION)
        g_real_keyboard = true;

    if (event != nullptr && event->id == SCE_IME_KEYBOARD_EVENT_DISCONNECTION)
        g_real_keyboard = false;

    if (event != nullptr && (event->id == SCE_IME_KEYBOARD_EVENT_ABORT || event->id == SCE_IME_KEYBOARD_EVENT_DISCONNECTION))
    {
        release_keyboard();
        edit_keyboard_lost();
    }

    if (event != nullptr && (event->id == SCE_IME_KEYBOARD_EVENT_KEYCODE_DOWN || event->id == SCE_IME_KEYBOARD_EVENT_KEYCODE_UP || event->id == SCE_IME_KEYBOARD_EVENT_KEYCODE_REPEAT))
    {
        const SceImeKeycode& code = event->param.keycode;

        const bool down = event->id != SCE_IME_KEYBOARD_EVENT_KEYCODE_UP;
        const bool repeat = event->id == SCE_IME_KEYBOARD_EVENT_KEYCODE_REPEAT;

        if (event->id == SCE_IME_KEYBOARD_EVENT_KEYCODE_DOWN)
            claim_controller(t7_user_player(code.userId));

        if ((code.status & SCE_IME_KEYCODE_STATE_KEYCODE_VALID) == 0 || (code.status & (SCE_IME_KEYCODE_STATE_FROM_OSK | SCE_IME_KEYCODE_STATE_FROM_OSK_SHORTCUT)) != 0)
            return;

        g_real_keyboard = true;

        if ((!down || !input_dialog_open()) && edit_key(code.keycode, (uint32_t)code.character, code.status, down, repeat))
            return;

        if (code.keycode < sizeof(g_hid_to_key))
        {
            const int32_t key = g_hid_to_key[code.keycode];

            if (key != 0)
                on_key(key, down, repeat);
        }

        return;
    }

    ((ime_handler_t)IME_KeyboardEvent_s)(arg, event);
}

static void set_mouse_buttons(uint32_t buttons)
{
    const uint32_t changed = buttons ^ g_mouse_buttons;

    g_mouse_buttons = buttons;

    for (int32_t i = 0; i < MOUSE_BUTTONS; ++i)
        if (changed & (1u << i))
            on_key(KEY_MOUSE1 + i, ((buttons >> i) & 1u) != 0, false);
}

static void wheel_key(int32_t key)
{
    on_key(key, true, false);
    on_key(key, false, false);
}

static void place_cursor(int32_t controller, float move_x, float move_y, uint64_t lua)
{
    pointer_t& pointer = g_pointers[controller];

    pointer.x = clamp(pointer.x + move_x, 0.0f, 1.0f);
    pointer.y = clamp(pointer.y + move_y, 0.0f, 1.0f);

    const uintptr_t cursor = g_base + t7_addr::input::inputLock + (uintptr_t)controller * INPUT_LOCK_SIZE;

    *(float*)(cursor + CURSOR_X) = pointer.x;
    *(float*)(cursor + CURSOR_Y) = pointer.y;

    send_mouse_move(controller, pointer.x, pointer.y);
    pointer.shown = true;
    pointer.lua = lua;
}

static void move_cursor(int32_t dx, int32_t dy, bool menu, bool kbm)
{
    if (!valid_player(g_controller))
        return;

    if (!menu || !kbm)
    {
        if (!g_pointers[g_controller].pad_cursor)
            hide_cursor(g_controller);

        return;
    }

    if (!t7_lua_mouse_ready())
        return;

    const uint64_t L = *(const uint64_t*)(g_base + t7_addr::lua::luaState);
    const bool moved = dx != 0 || dy != 0;
    const pointer_t& pointer = g_pointers[g_controller];

    if (!moved && (!g_mouse_used || (pointer.shown && L == pointer.lua)))
        return;

    place_cursor(g_controller, (float)dx * CURSOR_PER_COUNT_X, (float)dy * CURSOR_PER_COUNT_Y, L);
}

static void touch_click(int32_t controller, bool down)
{
    const int32_t lc = client_for(controller);
    const bool catches = lui_catches(lc);
    const bool mouse = catches || g_pointers[controller].mouse_mode;

    if (down)
    {
        note_clicker(controller);
    }

    if (mouse && !catches)
    {
        int32_t* const catchers = (int32_t*)(client_ui(lc) + 4);

        *catchers |= CATCH_LUI;
        send_key(lc, KEY_MOUSE1, down ? 1 : 0, false);
        *catchers &= ~CATCH_LUI;
        return;
    }

    send_key(lc, mouse ? KEY_MOUSE1 : PAD_A, down ? 1 : 0, false);
}

static void end_pad_cursor(int32_t controller)
{
    if (!valid_player(controller))
        return;

    pointer_t& pointer = g_pointers[controller];

    if (!pointer.pad_cursor)
        return;

    pointer.pad_cursor = false;

    if (pointer.pad_click)
    {
        pointer.pad_click = false;

        if (!pointer.click_muted)
            touch_click(controller, false);

        pointer.click_muted = false;
    }

    hide_cursor(controller);
}

static SceUserServiceUserId pad_user(int32_t controller)
{
    const SceUserServiceUserId user = *(const int32_t*)(g_base + t7_addr::input::gamepads + (uintptr_t)controller * GAMEPAD_SIZE + PAD_USER);

    if (user != SCE_USER_SERVICE_USER_ID_INVALID && user != 0)
        return user;

    if (controller != FIRST_CONTROLLER)
        return SCE_USER_SERVICE_USER_ID_INVALID;

    SceUserServiceUserId initial = SCE_USER_SERVICE_USER_ID_INVALID;

    if (sceUserServiceGetInitialUser(&initial) == 0)
        return initial;

    return SCE_USER_SERVICE_USER_ID_INVALID;
}

static void reset_touch(pointer_t& pointer)
{
    pointer.touching = false;
    pointer.touch_button = false;
    pointer.touch_id = -1;
}

static void mouse_mode_press(int32_t controller, int32_t lc, uint64_t now)
{
    pointer_t& pointer = g_pointers[controller];
    const uint64_t window = pointer.mouse_mode ? MOUSE_MODE_OFF_US : MOUSE_MODE_ON_US;
    const bool twice = pointer.press_at && now - pointer.press_at <= window;

    if (!twice)
    {
        pointer.press_at = now;
        return;
    }

    pointer.press_at = 0;

    if (pointer.mouse_mode)
    {
        end_pad_cursor(controller);
        pointer.mouse_mode = false;
        notify("CoD-x: mouse cursor off");
        return;
    }

    pointer.mouse_mode = true;
    set_last_input_for(controller, lc, INPUT_MOUSE_BUTTON);
    pointer.pad_cursor = true;
    pointer.pad_click = true;
    pointer.click_muted = true;
    pointer.back_swallowed = true;
    pointer.x = 0.5f;
    pointer.y = 0.5f;
    notify("CoD-x: mouse cursor on, double press the touchpad to turn it off");
}

static void pad_cursor_for(int32_t controller)
{
    pointer_t& pointer = g_pointers[controller];
    const int32_t lc = client_for(controller);

    if (!t7_user_id(controller) || !touch_pointer_allowed(lc) || !t7_lua_mouse_ready() || overlay_visible() || input_dialog_open())
    {
        end_pad_cursor(controller);
        reset_touch(pointer);
        return;
    }

    if (pointer.pad_handle < 0)
    {
        if (g_frames < pointer.pad_retry_at)
            return;

        pointer.pad_retry_at = g_frames + RETRY_FRAMES;

        const SceUserServiceUserId user = pad_user(controller);

        if (user == SCE_USER_SERVICE_USER_ID_INVALID)
            return;

        pointer.pad_handle = scePadGetHandle(user, SCE_PAD_PORT_TYPE_STANDARD, 0);

        if (pointer.pad_handle < 0)
            return;
    }

    ScePadData data;

    memset(&data, 0, sizeof(data));

    if (scePadReadState(pointer.pad_handle, &data) != 0 || !data.connected)
    {
        pointer.pad_handle = -1;
        reset_touch(pointer);
        return;
    }

    const uint32_t chord = SCE_PAD_BUTTON_L1 | SCE_PAD_BUTTON_R1;

    if ((data.buttons & chord) == chord)
    {
        end_pad_cursor(controller);
        reset_touch(pointer);
        return;
    }

    const uint64_t now = sceKernelGetProcessTime();
    const bool touching = data.touchData.touchNum > 0;
    const bool button = (data.buttons & SCE_PAD_BUTTON_TOUCH_PAD) != 0;
    float move_x = 0.0f;
    float move_y = 0.0f;

    if (button && !pointer.touch_button)
        mouse_mode_press(controller, lc, now);

    pointer.touching = touching;
    pointer.touch_button = button;

    if (!pointer.mouse_mode)
    {
        end_pad_cursor(controller);
        pointer.touch_id = -1;
        return;
    }

    if (!pointer.pad_cursor)
    {
        set_last_input_for(controller, lc, INPUT_MOUSE_BUTTON);
        pointer.pad_cursor = true;
    }

    if (touching)
    {
        const ScePadTouch& touch = data.touchData.touch[0];

        if (pointer.touch_id != (int32_t)touch.id)
        {
            pointer.touch_id = (int32_t)touch.id;
        }
        else
        {
            move_x = (float)((int32_t)touch.x - pointer.touch_x) / TOUCH_WIDTH * TOUCH_SPEED;
            move_y = (float)((int32_t)touch.y - pointer.touch_y) / TOUCH_HEIGHT * TOUCH_SPEED;
        }

        pointer.touch_x = (int32_t)touch.x;
        pointer.touch_y = (int32_t)touch.y;
    }
    else
    {
        pointer.touch_id = -1;
    }

    if (button != pointer.pad_click)
    {
        pointer.pad_click = button;

        if (!pointer.click_muted)
            touch_click(controller, button);

        if (!button)
            pointer.click_muted = false;
    }

    const uint64_t L = *(const uint64_t*)(g_base + t7_addr::lua::luaState);

    if (move_x == 0.0f && move_y == 0.0f && pointer.shown && L == pointer.lua)
        return;

    place_cursor(controller, move_x, move_y, L);
}

static void pad_cursors()
{
    static bool module_ok = false;
    static bool module_checked = false;

    if (!module_checked)
    {
        module_checked = true;
        module_ok = module_loaded(PAD_MODULE);
    }

    if (!module_ok)
        return;

    for (int32_t controller = 0; controller < LOCAL_PLAYERS; ++controller)
        pad_cursor_for(controller);
}

static uint64_t CL_KeyEvent_d(HOOK_ARGS)
{
    const int32_t controller = t7_user_controller_of((int32_t)a1);

    if (valid_player(controller))
        g_input_controller = controller;

    const bool menu_open = in_menu((int32_t)a1);

    t7_autorun_key((int32_t)a1, (int32_t)a2, (int32_t)a3 != 0, (uint8_t)a6 != 0);

    if (!g_simulating && !(menu_open && (int32_t)a3 != 0))
        t7_pad_binds_key((int32_t)a1, (int32_t)a2, (int32_t)a3 != 0, (uint8_t)a6 != 0);

    if ((int32_t)a2 == PAD_BACK && !g_simulating && valid_player(controller))
    {
        pointer_t& pointer = g_pointers[controller];
        const bool down = (int32_t)a3 != 0;

        if (down && (pointer.pad_cursor || pointer.back_swallowed))
        {
            pointer.back_swallowed = true;
            return 0;
        }

        if (!down && pointer.back_swallowed)
        {
            pointer.back_swallowed = false;
            return 0;
        }
    }

    return ((hook_passthrough_t)CL_KeyEvent_s)(HOOK_FORWARD);
}

static void claim_controller(int32_t controller)
{
    if (controller < 0 || controller >= LOCAL_PLAYERS || controller == g_controller)
        return;

    release_keyboard();
    set_mouse_buttons(0);
    cancel_capture();

    if (valid_player(g_controller) && !g_pointers[g_controller].pad_cursor)
        hide_cursor(g_controller);

    g_look_x = 0.0f;
    g_look_y = 0.0f;
    g_smooth_x = 0.0f;
    g_smooth_y = 0.0f;
    g_controller = controller;
    g_config_loaded = false;
    g_config_next = 0;

    for (const t7_setting_t& setting : T7_CONTROLS)
        t7_dvar_set(setting.name, setting.fallback);

    reset_binds();
    read_settings();
    sync_engine_binds();

    log_info("kbm", "Keyboard and mouse are now used by player %d.", controller + 1);
}

static bool records_active(const mouse_record_t* records, int count)
{
    for (int i = 0; i < count; ++i)
        if (records[i].dx || records[i].dy || records[i].wheel || records[i].buttons)
            return true;

    return false;
}

static void refresh_mouse_users()
{
    if (g_mouse_user_count > 0 && g_frames < g_mouse_users_next)
        return;

    g_mouse_users_next = g_frames + RETRY_FRAMES;

    SceUserServiceLoginUserIdList list;

    memset(&list, 0, sizeof(list));

    if (sceUserServiceGetLoginUserIdList(&list) != 0)
        return;

    g_mouse_user_count = 0;

    for (int i = 0; i < SCE_USER_SERVICE_MAX_LOGIN_USERS; ++i)
        if (list.userId[i] != SCE_USER_SERVICE_USER_ID_INVALID)
            g_mouse_users[g_mouse_user_count++] = list.userId[i];
}

static int read_mouse(mouse_record_t* records)
{
    refresh_mouse_users();

    if (g_mouse_user_count == 0)
        return mouse_poll(pad_user(valid_player(g_controller) ? g_controller : FIRST_CONTROLLER), records, MOUSE_RECORDS);

    static mouse_record_t polled[SCE_USER_SERVICE_MAX_LOGIN_USERS][MOUSE_RECORDS];
    int counts[SCE_USER_SERVICE_MAX_LOGIN_USERS] = {};
    int current = -1;
    int other = -1;

    for (int i = 0; i < g_mouse_user_count; ++i)
    {
        counts[i] = mouse_poll(g_mouse_users[i], polled[i], MOUSE_RECORDS);

        if (counts[i] <= 0)
            continue;

        if (g_mouse_users[i] == g_mouse_from)
            current = i;
        else if (other < 0 && records_active(polled[i], counts[i]))
            other = i;
    }

    int pick = current;

    if (other >= 0 && (current < 0 || !records_active(polled[current], counts[current])))
    {
        pick = other;
        g_mouse_from = g_mouse_users[other];
        claim_controller(t7_user_player(g_mouse_from));
    }

    if (pick < 0)
        return 0;

    memcpy(records, polled[pick], sizeof(mouse_record_t) * (size_t)counts[pick]);

    return counts[pick];
}

static uint64_t GPad_UpdateFeedbacks_d(HOOK_ARGS)
{
    const int32_t controller = (int32_t)a1;

    if (controller == g_controller && kbm_last(local_client()))
    {
        float* const motors = (float*)(g_base + t7_addr::input::gamepads + (uintptr_t)controller * GAMEPAD_SIZE + PAD_MOTORS);

        motors[0] = 0.0f;
        motors[1] = 0.0f;
    }

    return ((hook_passthrough_t)GPad_UpdateFeedbacks_s)(HOOK_FORWARD);
}

static void poll_mouse(int32_t lc)
{
    mouse_record_t records[MOUSE_RECORDS];
    const int count = read_mouse(records);
    const bool console = overlay_visible();
    const bool blocked = console || input_dialog_open();
    int32_t dx = 0;
    int32_t dy = 0;

    for (int i = 0; i < count; ++i)
    {
        const mouse_record_t& record = records[i];

        set_mouse_buttons(blocked ? 0 : record.buttons);

        if (blocked)
        {
            if (console && record.wheel != 0)
                console_wheel(record.wheel > 0 ? 1 : -1);

            continue;
        }

        dx += record.dx;
        dy += record.dy;

        if (record.dx || record.dy || record.buttons || record.wheel)
            g_mouse_used = true;

        if (record.wheel > 0)
            wheel_key(KEY_WHEEL_UP);
        else if (record.wheel < 0)
            wheel_key(KEY_WHEEL_DOWN);
    }

    if (absolute((float)dx) + absolute((float)dy) >= (float)MOUSE_MOVE_REPORT)
        set_last_input_for(g_controller, lc, INPUT_MOUSE_BUTTON);

    const bool menu = in_menu(lc);

    if (blocked || menu)
    {
        g_look_x = 0.0f;
        g_look_y = 0.0f;
        g_smooth_x = 0.0f;
        g_smooth_y = 0.0f;
    }
    else
    {
        const float keep = clamp(g_filter / FILTER_RANGE, 0.0f, FILTER_MOST);

        g_smooth_x = (float)dx * (1.0f - keep) + g_smooth_x * keep;
        g_smooth_y = (float)dy * (1.0f - keep) + g_smooth_y * keep;

        const float speed = clamp(absolute(g_smooth_x) + absolute(g_smooth_y), 0.0f, ACCEL_RANGE);
        const float boost = 1.0f + g_accel * speed / ACCEL_RANGE;

        g_look_x += g_smooth_x * boost;
        g_look_y += g_smooth_y * boost;
    }

    if (blocked)
        return;

    move_cursor(dx, dy, menu, kbm_last(lc) || (valid_player(g_controller) && g_pointers[g_controller].pad_cursor));
}

static float zoom_scale(int32_t lc)
{
    const uintptr_t clients = *(const uintptr_t*)(g_base + t7_addr::client::cgArray);

    if (!clients)
        return 1.0f;

    const uintptr_t cg = clients + (uintptr_t)lc * CG_SIZE;
    const float tan_y = *(const float*)(cg + CG_TAN_HALF_FOV_Y);
    const float ads = *(const float*)(cg + CG_ADS_FRACTION);

    if (!(tan_y > 0.0f))
        return 1.0f;

    if (!(ads > 0.001f))
    {
        g_hip_tan = tan_y;
        return 1.0f;
    }

    if (!(g_hip_tan > 0.0f))
        return 1.0f;

    return clamp(tan_y / g_hip_tan, MIN_ZOOM_SCALE, 1.0f);
}

static void apply_look(int32_t lc)
{
    const float dx = g_look_x;
    const float dy = g_look_y;

    if (dx == 0.0f && dy == 0.0f)
        return;

    if (lc != local_client())
        return;

    g_look_x = 0.0f;
    g_look_y = 0.0f;

    const uintptr_t ui = client_ui(lc);

    if ((*(const int32_t*)(ui + 4) & CATCH_MENUS) != 0 || *(const int32_t*)(ui + 8) != CONNECTION_ACTIVE)
        return;

    if (*(const int32_t*)(g_base + t7_addr::input::clsFrameTime) == 0 || *(const uint8_t*)(g_base + t7_addr::input::inputLock + g_controller * INPUT_LOCK_SIZE) != 0)
        return;

    const uintptr_t clients = *(const uintptr_t*)(g_base + t7_addr::client::clientActives);

    if (!clients)
        return;

    const uintptr_t cl = clients + (uintptr_t)lc * CLIENT_ACTIVE_SIZE;

    if ((*(const uint64_t*)(cl + CL_PLAYER_FLAGS) & CL_NO_LOOK_FLAGS) != 0 || *(const int32_t*)(cl + CL_VIEW_MODE) == CL_FROZEN_VIEW || (*(const uint8_t*)(cl + CL_LOOK_BLOCK) & 8) != 0)
        return;

    const float scale = g_sensitivity * zoom_scale(lc);

    *(float*)(cl + CL_VIEW_YAW) -= dx * g_yaw * scale;

    if (g_freelook)
        *(float*)(cl + CL_VIEW_PITCH) += dy * g_pitch * scale;
}

static void load_config_when_ready()
{
    if (g_config_loaded || g_frames < g_config_next)
        return;

    g_config_next = g_frames + CONFIG_FRAMES;

    if (!load_config())
        return;

    g_config_loaded = true;
    settings_snapshot(g_saved_settings, sizeof(g_saved_settings));
    read_settings();
    sync_engine_binds();
    output_exec(T7_BINDS_FILE);

    if (g_binds_missing)
    {
        g_binds_missing = false;
        save_config();
    }
}

static void send_simulated(int32_t lc, int32_t key, int32_t down)
{
    g_simulating = true;
    send_key(lc, key, down, false);
    g_simulating = false;
}

static void poll_press(int32_t lc)
{
    static int32_t pressed_client = -1;
    static int32_t pressed_key = 0;

    if (pressed_client >= 0)
    {
        send_simulated(pressed_client, pressed_key, 0);
        pressed_client = -1;
        return;
    }

    const char* const text = t7_dvar_text(T7_KBM_PRESS);

    if (!text || !text[0] || (text[0] == '0' && !text[1]))
        return;

    const int32_t key = atoi(text);
    const char* const space = strchr(text, ' ');
    const int32_t asked = space ? atoi(space + 1) : g_controller;
    const int32_t controller = valid_player(asked) ? asked : g_controller;
    const int32_t client = valid_player(controller) ? client_for(controller) : lc;

    t7_dvar_set(T7_KBM_PRESS, "0");

    if (!is_pad_key(key) || overlay_visible() || input_dialog_open())
        return;

    pressed_client = client;
    pressed_key = key;
    send_simulated(client, key, 1);
}

static constexpr size_t KEYBOARD_TEXT_CHARS = 256;
static constexpr char KEYBOARD_EDIT_DVAR[] = "ui_keyboard_dvar_edit";
static constexpr char KEYBOARD_TITLE_DVAR[] = "ui_keyboardtitle";
static constexpr char KEYBOARD_OPEN_LUA[] =
    "pcall(require,\"ui.uieditor.menus.PC.KeyboardInputOverlay\") local c=%d local r=LUI.roots.UIRootFull local t=nil local e=r:getFirstChild() "
    "while e do if e.menuName then t=e end e=e:getNextSibling() end "
    "local p=CoD.isPC CoD.isPC=true if t and OpenOverlay then pcall(OpenOverlay,t,\"KeyboardInputOverlay\",c) else Engine.Exec(c,\"ui_keyboard_cancel\") end CoD.isPC=p";
static constexpr char KEYBOARD_UPDATE_LUA[] = "LUI.roots.UIRootFull:processEvent({name=\"ui_keyboard_update\",cursorPos=%d,overstrike=%s})";

using keyboard_result_t = void (*)(uint32_t, uint16_t*, int32_t, int32_t);

static void* UI_KeyboardOpen_s = nullptr;
static int32_t g_text_client = -1;
static volatile bool g_text_open_pending = false;

static void wide_to_text(const uint16_t* wide, char* out, size_t size)
{
    size_t used = 0;

    for (size_t i = 0; wide && wide[i] && i < KEYBOARD_TEXT_CHARS && used + 1 < size; ++i)
        if (wide[i] >= 0x20 && wide[i] < 0x7F)
            out[used++] = (char)wide[i];

    out[used] = 0;
}

static uint64_t UI_KeyboardOpen_d(HOOK_ARGS)
{
    const int32_t lc = (int32_t)a1;
    const int32_t limit = (int32_t)a3;

    if (lc < 0 || lc >= LOCAL_CLIENTS || !g_real_keyboard || limit <= 1 || limit > (int32_t)KEYBOARD_TEXT_CHARS)
        return ((hook_passthrough_t)UI_KeyboardOpen_s)(HOOK_FORWARD);

    char title[OVERLAY_LABEL_LEN];
    char initial[KEYBOARD_TEXT_CHARS];
    const uint16_t* const wide_title = (const uint16_t*)a2;

    wide_to_text(wide_title && readable((uintptr_t)wide_title, 2) ? wide_title : nullptr, title, sizeof(title));
    wide_to_text((const uint16_t*)(g_base + t7_addr::input::keyboardDefaultText), initial, sizeof(initial));

    t7_dvar_set(KEYBOARD_TITLE_DVAR, title);
    t7_dvar_set(KEYBOARD_EDIT_DVAR, initial);
    g_text_client = lc;
    edit_text_open(title, initial, limit - 1, lc);
    g_text_open_pending = true;
    return 1;
}

static void deliver_text(bool submitted)
{
    if (g_text_client < 0)
        return;

    char text[OVERLAY_INPUT_LEN];
    int cursor = 0;
    bool overwrite = false;

    if (!edit_text_changed(text, sizeof(text), &cursor, &overwrite))
    {
        const char* const typed = t7_dvar_text(KEYBOARD_EDIT_DVAR);

        str_copy(text, sizeof(text), typed ? typed : "");
    }

    edit_text_finish(submitted);

    const int32_t lc = g_text_client;

    g_text_client = -1;
    g_text_open_pending = false;

    if (!submitted)
    {
        *(uint8_t*)(g_base + t7_addr::input::keyboardActive) = 0;
        *(int32_t*)(g_base + t7_addr::input::keyboardType) = 0;
        return;
    }

    uint16_t* const wide = (uint16_t*)(g_base + t7_addr::input::keyboardText);
    int32_t length = 0;

    for (; text[length] && length < (int32_t)KEYBOARD_TEXT_CHARS - 1; ++length)
        wide[length] = (uint8_t)text[length];

    wide[length] = 0;
    ((keyboard_result_t)(g_base + t7_addr::input::UI_KeyboardResult))((uint32_t)lc, wide, length, 0);
}

void t7_kbm_text_done(bool complete)
{
    deliver_text(complete);
}

static void text_field_frame()
{
    if (g_text_client < 0)
        return;

    char lua[sizeof(KEYBOARD_OPEN_LUA) + 32];

    if (g_text_open_pending)
    {
        g_text_open_pending = false;
        snprintf(lua, sizeof(lua), KEYBOARD_OPEN_LUA, g_text_client);
        t7_lua_run(lua);
    }

    char text[OVERLAY_INPUT_LEN];
    int cursor = 0;
    bool overwrite = false;

    if (!edit_text_changed(text, sizeof(text), &cursor, &overwrite))
        return;

    t7_dvar_set(KEYBOARD_EDIT_DVAR, text);

    char update[sizeof(KEYBOARD_UPDATE_LUA) + 32];

    snprintf(update, sizeof(update), KEYBOARD_UPDATE_LUA, cursor, overwrite ? "true" : "false");
    t7_lua_run(update);
}

static uint64_t IN_Frame_d(HOOK_ARGS)
{
    shortcut_frame();
    text_field_frame();

    const uint64_t result = ((hook_passthrough_t)IN_Frame_s)(HOOK_FORWARD);

    ++g_frames;

    const int32_t lc = local_client();

    if (!g_dvars_made)
    {
        g_dvars_made = true;
        t7_controls_settings_register();
        read_settings();
        sync_engine_binds();
    }

    load_config_when_ready();
    poll_capture();
    poll_reset();
    poll_press(lc);

    if (g_capture && !in_menu(lc))
        cancel_capture();

    release_prone(lc);

    if ((g_frames % SETTINGS_FRAMES) == 0)
    {
        read_settings();
        sync_engine_binds();
    }

    for (int32_t controller = 0; controller < LOCAL_PLAYERS; ++controller)
        if (g_controller_input[controller] != INPUT_PAD && !g_pointers[controller].pad_cursor && pad_active(controller))
            g_controller_input[controller] = INPUT_PAD;

    pad_cursors();
    poll_mouse(lc);

    if (g_controller != FIRST_CONTROLLER && !t7_user_id(g_controller))
        claim_controller(FIRST_CONTROLLER);

    return result;
}

static uint64_t CL_CreateCmd_d(HOOK_ARGS)
{
    apply_look((int32_t)a1);

    return ((hook_passthrough_t)CL_CreateCmd_s)(HOOK_FORWARD);
}

bool t7_kbm_install()
{
    g_base = (uintptr_t)get_base_address();

    for (pointer_t& pointer : g_pointers)
    {
        pointer.x = 0.5f;
        pointer.y = 0.5f;
        pointer.pad_handle = -1;
        pointer.touch_id = -1;
    }

    build_key_table();
    reset_binds();

    const bool mouse = mouse_start();
    const bool keyboard = HOOK(IME_KeyboardEvent, g_base + t7_addr::input::IME_KeyboardEvent);
    const bool frame = HOOK(IN_Frame, g_base + t7_addr::input::IN_Frame);
    const bool command = HOOK(CL_CreateCmd, g_base + t7_addr::input::CL_CreateCmd);
    const bool key_event = HOOK(CL_KeyEvent, g_base + t7_addr::input::CL_KeyEvent);
    const bool rumble = HOOK(GPad_UpdateFeedbacks, g_base + t7_addr::input::GPad_UpdateFeedbacks);

    g_input_ready = HOOK(CL_SetLastInputDevice, g_base + t7_addr::input::CL_SetLastInputDevice);
    g_input_ready = HOOK(Lua_LastInputGamepad, g_base + t7_addr::input::Lua_LastInputGamepad) && g_input_ready;
    g_input_ready = HOOK(Lua_LastInputMouse, g_base + t7_addr::input::Lua_LastInputMouse) && g_input_ready;

    const bool text_fields = HOOK(UI_KeyboardOpen, g_base + t7_addr::input::UI_KeyboardOpen);

    g_text_ready = HOOK(Key_BindingText, g_base + t7_addr::input::Key_BindingText);
    g_text_ready = HOOK(Key_SpecialText, g_base + t7_addr::input::Key_SpecialText) && g_text_ready;

    if (!mouse || !keyboard || !frame || !command || !key_event || !rumble || !text_fields || !g_input_ready || !g_text_ready)
        log_warning("kbm", "Keyboard and mouse may not work fully, a hook failed.");

    return keyboard && frame && command;
}

void t7_kbm_remove()
{
    mouse_stop();
}
