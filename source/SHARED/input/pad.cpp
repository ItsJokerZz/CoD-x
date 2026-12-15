#include "includes.hpp"

using pad_read_state_t = int (*)(int32_t handle, ScePadData* data);

static constexpr size_t INPUT_STACK = 256 * 1024;
static constexpr unsigned TICK_US = 16 * 1000;
static constexpr int FIND_EVERY_TICKS = 60;
static constexpr int CLOSE_GRACE_TICKS = 12;
static constexpr int REPEAT_TICKS = 12;
static constexpr int SCROLL_END = 1 << 20;
static constexpr int USERS_MAX = LOCAL_PLAYERS;
static constexpr int PORTS_MAX = 3;
static constexpr int PADS_MAX = SCE_USER_SERVICE_MAX_LOGIN_USERS;
static constexpr uint8_t STICK_LOW = 64;
static constexpr uint8_t STICK_HIGH = 192;
static constexpr uint8_t STICK_CENTER = 128;
static constexpr uint8_t TRIGGER_ACTIVE = 64;
static constexpr int PRESS_SLOTS = 8;
static constexpr int SWIPE_TRAVEL = 300;
static constexpr int SWIPE_TICKS = 60;
static constexpr char PAD_MODULE[] = "libScePad.sprx";
static constexpr char USER_MODULE[] = "libSceUserService.sprx";
static constexpr char KEYBOARD_TITLE[] = "CoD-x console";

struct buttons_t
{
    bool press;
    bool circle;
    bool cross;
    bool up;
    bool down;
};

struct pad_t
{
    int32_t   handle;
    int32_t   user;
    buttons_t was;
    int       repeat;
    bool      cross_held;
    bool      touching;
    bool      touch_used;
    uint8_t   touch_id;
    int       touch_ticks;
    int       start_x;
    int       start_y;
    int       last_x;
    int       last_y;
};

static ScePthread g_thread;
static bool g_running = false;
static volatile int g_stop = 0;
static volatile int g_grace = 0;
static volatile bool g_enabled = false;
static volatile int32_t g_owner = -1;
static volatile int g_request = INPUT_REQUEST_NONE;
static volatile int g_request_player = 0;
static volatile bool g_dialog = false;
static volatile uint32_t g_cross_presses = 0;
static volatile uint32_t g_pad_activity = 0;
static volatile uint32_t g_pad_presses = 0;
static volatile uint8_t g_stick_y[USERS_MAX] = { STICK_CENTER, STICK_CENTER };
static input_player_t g_resolver = nullptr;
static void* scePadReadState_s = nullptr;
static pad_t g_pads[PADS_MAX] = {};
static int g_pad_count = 0;

static bool blocking(int32_t handle)
{
    return g_enabled && (overlay_visible() || g_grace > 0) && (g_owner < 0 || g_owner == handle);
}

static void filter(int32_t handle, ScePadData* data)
{
    if (blocking(handle))
    {
        data->buttons = 0;
        data->leftStick.x = STICK_CENTER;
        data->leftStick.y = STICK_CENTER;
        data->rightStick.x = STICK_CENTER;
        data->rightStick.y = STICK_CENTER;
        data->analogButtons.l2 = 0;
        data->analogButtons.r2 = 0;
        data->touchData.touchNum = 0;
    }
}

static bool stick_moved(const ScePadAnalogStick& stick)
{
    return stick.x < STICK_LOW || stick.x > STICK_HIGH || stick.y < STICK_LOW || stick.y > STICK_HIGH;
}

static bool pad_active(const ScePadData* data)
{
    return data->connected && (data->buttons || stick_moved(data->leftStick) || stick_moved(data->rightStick) ||
        data->analogButtons.l2 > TRIGGER_ACTIVE || data->analogButtons.r2 > TRIGGER_ACTIVE);
}

struct press_slot_t
{
    int32_t  handle;
    uint32_t buttons;
    bool     used;
};

static press_slot_t g_press_slots[PRESS_SLOTS] = {};

static void count_presses(int32_t handle, uint32_t buttons)
{
    press_slot_t* slot = nullptr;

    for (press_slot_t& entry : g_press_slots)
    {
        if (entry.used && entry.handle == handle)
        {
            slot = &entry;
            break;
        }

        if (!slot && !entry.used)
            slot = &entry;
    }

    if (!slot)
        return;

    if (!slot->used)
    {
        slot->used = true;
        slot->handle = handle;
        slot->buttons = 0;
    }

    if (buttons & ~slot->buttons)
        g_pad_presses = g_pad_presses + 1;

    slot->buttons = buttons;
}

static int scePadReadState_d(int32_t handle, ScePadData* data)
{
    const int result = scePadReadState_s ? ((pad_read_state_t)scePadReadState_s)(handle, data) : -1;

    if (result >= 0 && data)
    {
        if (pad_active(data))
            g_pad_activity = g_pad_activity + 1;

        if (data->connected)
            count_presses(handle, data->buttons);

        filter(handle, data);
    }

    return result;
}

void input_set_player_resolver(input_player_t resolver)
{
    g_resolver = resolver;
}

static int player_of(int32_t user)
{
    const int player = g_resolver ? g_resolver(user) : 0;

    return player < 0 || player >= LOCAL_PLAYERS ? 0 : player;
}

static int32_t handle_of(int32_t user)
{
    for (int port = 0; port < PORTS_MAX; ++port)
    {
        const int handle = scePadGetHandle(user, 0, port);

        if (handle >= 0)
            return handle;
    }

    return -1;
}

static void refresh_pads()
{
    pad_t found[PADS_MAX] = {};
    int count = 0;
    SceUserServiceLoginUserIdList users;

    memset(&users, 0, sizeof(users));

    if (sceUserServiceGetLoginUserIdList(&users) >= 0)
    {
        for (int i = 0; i < PADS_MAX && count < PADS_MAX; ++i)
        {
            if (users.userId[i] < 0)
                continue;

            const int32_t handle = handle_of(users.userId[i]);

            if (handle >= 0)
                found[count++] = { handle, users.userId[i], {}, 0 };
        }
    }

    for (int user = 0; !count && user < USERS_MAX; ++user)
    {
        const int32_t handle = handle_of(user);

        if (handle >= 0)
            found[count++] = { handle, user, {}, 0 };
    }

    for (int i = 0; i < count; ++i)
    {
        for (int j = 0; j < g_pad_count; ++j)
        {
            if (g_pads[j].handle == found[i].handle)
            {
                const int32_t user = found[i].user;

                found[i] = g_pads[j];
                found[i].user = user;
            }
        }
    }

    if (count != g_pad_count)
        printf("[input] %d pad(s) found, swipe down on the touchpad of any of them to open the console\n", count);

    memcpy(g_pads, found, sizeof(found));
    g_pad_count = count;
}

static bool open_dialog(const char* title, const char* initial, char* typed, size_t size)
{
    g_dialog = true;

    const bool ok = keyboard_open(title, initial, typed, size, &g_stop);

    g_dialog = false;

    return ok && typed[0];
}

static void type_command()
{
    char typed[KEYBOARD_TEXT_MAX];

    if (!open_dialog(KEYBOARD_TITLE, "", typed, sizeof(typed)))
        return;

    edit_console_submit(typed);
}

static void type_chat(const char* command, const char* title)
{
    char typed[KEYBOARD_TEXT_MAX];

    if (!open_dialog(title, "", typed, sizeof(typed)))
        return;

    char line[KEYBOARD_TEXT_MAX + 16];

    snprintf(line, sizeof(line), "%s %s", command, typed);
    console_push(line);
}

static void open_console(int player)
{
    g_owner = -1;
    console_set_player(player);
    overlay_set_visible(true);
    overlay_scroll(-SCROLL_END);
}

static void close_console()
{
    overlay_set_visible(false);
    console_set_player(0);
}

static void toggle_log()
{
    overlay_set_log_visible(!overlay_log_visible());

    if (overlay_log_visible())
        overlay_scroll(-SCROLL_END);
}

static void service_request()
{
    const int request = g_request;

    if (request == INPUT_REQUEST_NONE)
        return;

    g_request = INPUT_REQUEST_NONE;

    switch (request)
    {
    case INPUT_REQUEST_CONSOLE:
        if (overlay_visible())
            close_console();
        else
            open_console(g_request_player);
        break;
    case INPUT_REQUEST_LOG:
        if (overlay_visible())
            toggle_log();
        break;
    case INPUT_REQUEST_TYPE:
        if (overlay_visible())
            type_command();
        break;
    case INPUT_REQUEST_CHAT:
        if (!overlay_visible())
            type_chat("say", "Chat");
        break;
    case INPUT_REQUEST_CHAT_TEAM:
        if (!overlay_visible())
            type_chat("say_team", "Team chat");
        break;
    case INPUT_REQUEST_CHAT_PARTY:
        if (!overlay_visible())
            type_chat("say_party", "Party chat");
        break;
    default:
        break;
    }
}

void input_request(input_request_t request, int player)
{
    g_request_player = player < 0 || player >= LOCAL_PLAYERS ? 0 : player;
    g_request = request;
}

bool input_dialog_open()
{
    return g_dialog;
}

uint32_t input_pad_activity()
{
    return g_pad_activity;
}

uint32_t input_pad_presses()
{
    return g_pad_presses;
}

uint32_t input_cross_presses()
{
    return g_cross_presses;
}

uint8_t input_left_stick_y(int player)
{
    return player >= 0 && player < USERS_MAX ? g_stick_y[player] : STICK_CENTER;
}

static void open_from_pad(pad_t* pad)
{
    g_owner = pad->handle;
    console_set_player(player_of(pad->user));
    overlay_set_visible(true);
    overlay_scroll(-SCROLL_END);
}

static void track_touch(const ScePadData& data, pad_t* pad)
{
    if (data.touchData.touchNum > 0)
    {
        const ScePadTouch& point = data.touchData.touch[0];

        if (!pad->touching || point.id != pad->touch_id)
        {
            pad->touching = true;
            pad->touch_used = data.touchData.touchNum > 1;
            pad->touch_id = point.id;
            pad->touch_ticks = 0;
            pad->start_x = pad->last_x = point.x;
            pad->start_y = pad->last_y = point.y;
            return;
        }

        pad->last_x = point.x;
        pad->last_y = point.y;
        ++pad->touch_ticks;

        if (data.touchData.touchNum > 1)
            pad->touch_used = true;

        const int across = abs(pad->last_x - pad->start_x);
        const int down = pad->last_y - pad->start_y;

        if (pad->touch_used || g_dialog || pad->touch_ticks > SWIPE_TICKS)
            return;

        if (!overlay_visible() && down >= SWIPE_TRAVEL && down > across * 2)
        {
            pad->touch_used = true;
            open_from_pad(pad);
        }
        else if (overlay_visible() && -down >= SWIPE_TRAVEL && -down > across * 2)
        {
            pad->touch_used = true;
            g_owner = pad->handle;
            close_console();
            g_grace = CLOSE_GRACE_TICKS;
        }

        return;
    }

    pad->touching = false;
}

static void run_tick(const ScePadData& data, pad_t* pad)
{
    buttons_t* const was = &pad->was;
    int* const repeat = &pad->repeat;

    const buttons_t now = {
        (data.buttons & SCE_PAD_BUTTON_TOUCH_PAD) != 0,
        (data.buttons & SCE_PAD_BUTTON_CIRCLE) != 0,
        (data.buttons & SCE_PAD_BUTTON_CROSS) != 0,
        (data.buttons & SCE_PAD_BUTTON_UP) != 0 || data.rightStick.y < STICK_LOW,
        (data.buttons & SCE_PAD_BUTTON_DOWN) != 0 || data.rightStick.y > STICK_HIGH
    };

    if (now.cross && !pad->cross_held && !overlay_visible() && !g_dialog)
        __sync_fetch_and_add(&g_cross_presses, 1u);

    pad->cross_held = now.cross;

    if (overlay_visible() && g_owner >= 0 && pad->handle != g_owner)
    {
        *was = {};
        *repeat = 0;
        pad->touching = false;
        return;
    }

    track_touch(data, pad);

    if (now.press && !was->press && overlay_visible())
        toggle_log();

    if (now.circle && !was->circle && overlay_visible())
    {
        g_owner = pad->handle;
        close_console();
        g_grace = CLOSE_GRACE_TICKS;
    }

    if (g_grace > 0 && pad->handle == g_owner)
        g_grace = now.circle ? CLOSE_GRACE_TICKS : g_grace - 1;

    if (!overlay_visible())
    {
        *was = { now.press, now.circle, false, false, false };
        *repeat = 0;
        return;
    }

    if (now.up || now.down)
    {
        const bool fresh = (now.up && !was->up) || (now.down && !was->down);

        ++*repeat;

        if (fresh || *repeat > REPEAT_TICKS)
            overlay_scroll(now.up ? 1 : -1);
    }
    else
    {
        *repeat = 0;
    }

    const bool pressed = now.cross && !was->cross;

    *was = now;

    if (pressed)
        type_command();
}

static void* run(void*)
{
    scePadInit();

    for (int tick = 0; !g_stop; ++tick)
    {
        sceKernelUsleep(TICK_US);

        if (tick % FIND_EVERY_TICKS == 0)
            refresh_pads();

        service_request();

        for (int i = 0; i < g_pad_count && !g_stop; ++i)
        {
            ScePadData data;

            memset(&data, 0, sizeof(data));

            if (scePadReadState(g_pads[i].handle, &data) < 0 || !data.connected)
            {
                g_pads[i].was = {};
                g_pads[i].touching = false;

                if (const int player = player_of(g_pads[i].user); player >= 0 && player < USERS_MAX)
                    g_stick_y[player] = STICK_CENTER;

                if (g_grace > 0 && g_pads[i].handle == g_owner)
                    g_grace = g_grace - 1;

                continue;
            }

            if (const int player = player_of(g_pads[i].user); player >= 0 && player < USERS_MAX)
                g_stick_y[player] = data.leftStick.y;

            run_tick(data, &g_pads[i]);
        }
    }

    return nullptr;
}

bool input_block_install()
{
    return HOOK_IMPORT(scePadReadState);
}

bool input_start()
{
    if (g_running)
        return true;

    if (!module_loaded(PAD_MODULE) || !module_loaded(USER_MODULE))
    {
        printf("[input] the pad library is not loaded in this game, the console cannot be opened from the pad\n");
        return false;
    }

    g_stop = 0;
    g_grace = 0;
    g_running = thread_start(&g_thread, run, "CoD-x Input", INPUT_STACK, false);
    g_enabled = g_running;

    if (!g_running)
        printf("[input] could not start the pad thread\n");

    return g_running;
}

void input_stop()
{
    g_enabled = false;

    if (!g_running)
        return;

    g_stop = 1;
    scePthreadJoin(g_thread, nullptr);
    g_running = false;
}
