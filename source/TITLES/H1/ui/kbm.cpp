#include "TITLES/H1/includes.hpp"

using cl_key_event_t = void (*)(int client, int controller, int key, int down, int time);
using client_of_controller_t = bool (*)(int controller, int* client);
using lui_root_data_t = uintptr_t (*)(const char* root, uintptr_t state);
using lui_begin_event_t = uint8_t (*)(int client, const char* name, uintptr_t state);
using lui_call_event_t = void (*)(int mode, uintptr_t state);
using lua_setfield_t = void (*)(uintptr_t state, int index, const char* name);
using lua_pushlstring_t = void (*)(uintptr_t state, const char* text, size_t length);
using mutex_unlock_t = int (*)(void* mutex);
using key_name_t = void (*)(int key, char* out);
using open_popup_t = void (*)(int controller, const char* menu, int popup, uintptr_t state);

static constexpr int CLIENT = 0;
static constexpr int CONTROLLERS = 4;
static constexpr int LUA_TBOOLEAN = 1;
static constexpr int LUA_TNUMBER = 3;
static constexpr size_t LUA_TOP = 72;
static constexpr size_t LUA_VALUE = 8;
static constexpr size_t LUA_VALUE_SIZE = 16;
static constexpr int LUA_TABLE_INDEX = -2;
static constexpr int LUI_CALL_MODE = 3;
static constexpr size_t KEY_NAME_SIZE = 128;
static constexpr float CURSOR_SPEED = 1.0f;
static constexpr float CURSOR_REFERENCE_WIDTH = 1920.0f;
static constexpr float CURSOR_REFERENCE_HEIGHT = 1080.0f;
static constexpr size_t LUI_CLIENT_STRIDE = 44;
static constexpr size_t LUI_CURSOR_MOVED = 4;
static constexpr size_t LUI_CURSOR_X = 16;
static constexpr size_t LUI_CURSOR_Y = 20;
static constexpr size_t LUI_ROOT_STRIDE = 176;
static constexpr size_t LUI_ROOT_NAME = 128;
static constexpr size_t LUI_ROOT_ACTIVE = 160;
static constexpr size_t ROOT_PIXEL_LEFT = 132;
static constexpr size_t ROOT_PIXEL_TOP = 136;
static constexpr size_t ROOT_PIXEL_RIGHT = 140;
static constexpr size_t ROOT_PIXEL_BOTTOM = 144;
static constexpr size_t ROOT_UNITS_WIDTH = 148;
static constexpr size_t ROOT_UNITS_HEIGHT = 152;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static uintptr_t lua_state()
{
    return *(const uintptr_t*)(base() + h1_addr::input::luaVM);
}

int h1_kbm_controller_index()
{
    const uintptr_t g_base = base();

    if (*(const uint8_t*)(g_base + h1_addr::input::controllerSplitscreenFlag) & 1)
        return *(const int32_t*)(g_base + h1_addr::input::controllerSplitscreenIndex);

    const int32_t* const clients = (const int32_t*)(g_base + h1_addr::input::controllerClients);

    for (int i = 0; i < CONTROLLERS; ++i)
        if (clients[i] == CLIENT)
            return i;

    return CLIENT;
}

int h1_kbm_client_of_controller(int controller)
{
    int client = CLIENT;

    if (!((client_of_controller_t)(base() + h1_addr::input::CL_LocalClientNumFromControllerIndex))(controller, &client))
        return CLIENT;

    return client;
}

static void push_field(uintptr_t state, const char* name, int type, uint32_t bits)
{
    const uintptr_t top = *(const uintptr_t*)(state + LUA_TOP);

    *(uint32_t*)(top + LUA_VALUE) = bits;
    *(int32_t*)top = type;
    *(uintptr_t*)(state + LUA_TOP) = top + LUA_VALUE_SIZE;
    ((lua_setfield_t)(base() + h1_addr::input::lua_setfield))(state, LUA_TABLE_INDEX, name);
}

static void push_bool(uintptr_t state, const char* name, bool value)
{
    push_field(state, name, LUA_TBOOLEAN, value ? 1 : 0);
}

static void push_number(uintptr_t state, const char* name, float value)
{
    uint32_t bits = 0;

    memcpy(&bits, &value, sizeof(bits));
    push_field(state, name, LUA_TNUMBER, bits);
}

static void push_string(uintptr_t state, const char* name, const char* value)
{
    ((lua_pushlstring_t)(base() + h1_addr::input::lua_pushlstring))(state, value, strlen(value));
    ((lua_setfield_t)(base() + h1_addr::input::lua_setfield))(state, LUA_TABLE_INDEX, name);
}

static bool begin_event(uintptr_t state, const char* name)
{
    return ((lui_begin_event_t)(base() + h1_addr::input::LUI_BeginEvent))(CLIENT, name, state) == 1;
}

static void end_event(uintptr_t state)
{
    const uintptr_t g_base = base();

    ((lui_call_event_t)(g_base + h1_addr::input::LUI_CallEvent))(LUI_CALL_MODE, state);

    if (--*(int32_t*)(g_base + h1_addr::input::luiEventDepth) == 0)
    {
        *(uint8_t*)(g_base + h1_addr::input::luiEventMainThread) = 0;
        *(uint8_t*)(g_base + h1_addr::input::luiEventRenderThread) = 0;
    }

    ((mutex_unlock_t)(g_base + h1_addr::input::scePthreadMutexUnlock))((void*)(g_base + h1_addr::input::luiEventMutex));
}

bool h1_kbm_lui_event(const char* name, int controller, bool immediate, bool dispatch_children)
{
    const uintptr_t state = lua_state();

    if (!state || !begin_event(state, name))
        return false;

    if (controller >= 0)
        push_number(state, "controller", (float)controller);

    if (immediate)
        push_bool(state, "immediate", true);

    if (dispatch_children)
        push_bool(state, "dispatchChildren", true);

    end_event(state);
    return true;
}

bool h1_kbm_key_name(int key, char* out, size_t size)
{
    if (size < KEY_NAME_SIZE)
        return false;

    out[0] = 0;
    ((key_name_t)(base() + h1_addr::input::Key_KeynumToLocalizedString))(key, out);
    return out[0] != 0;
}

void h1_kbm_open_menu(int client, const char* menu)
{
    const uintptr_t state = lua_state();

    if (state)
        ((open_popup_t)(base() + h1_addr::input::LUI_OpenPopup))(h1_kbm_controller_index(), menu, 1, state);
}

void h1_kbm_key_event(int key, bool down)
{
    const int time = *(const int32_t*)(base() + h1_addr::input::frameTime);

    ((cl_key_event_t)(base() + h1_addr::input::CL_KeyEvent))(CLIENT, h1_kbm_controller_index(), key, down ? 1 : 0, time);
}

static const char* cursor_root(int controller)
{
    const uintptr_t quadrant = base() + h1_addr::input::luiRoots + LUI_ROOT_STRIDE * (size_t)controller;

    if (!*(const uint8_t*)(base() + h1_addr::input::luiFullscreenOnly) && *(const uint8_t*)(quadrant + LUI_ROOT_ACTIVE))
        return (const char*)(quadrant + LUI_ROOT_NAME);

    return (const char*)(base() + h1_addr::input::UIRootFull);
}

void h1_kbm_cursor_send(float x, float y)
{
    const uintptr_t g_base = base();
    const uintptr_t state = lua_state();

    if (!state)
        return;

    const int controller = h1_kbm_controller_index();
    const char* const root = cursor_root(controller);
    const uintptr_t data = ((lui_root_data_t)(g_base + h1_addr::input::LUI_GetRootData))(root, state);

    if (!data || !readable(data + ROOT_PIXEL_LEFT, ROOT_UNITS_HEIGHT + sizeof(float) - ROOT_PIXEL_LEFT))
        return;

    const uintptr_t client = g_base + h1_addr::input::luiClients + LUI_CLIENT_STRIDE * (size_t)controller;

    *(float*)(client + LUI_CURSOR_X) = x * (*(const float*)(data + ROOT_PIXEL_RIGHT) - *(const float*)(data + ROOT_PIXEL_LEFT));
    *(float*)(client + LUI_CURSOR_Y) = y * (*(const float*)(data + ROOT_PIXEL_BOTTOM) - *(const float*)(data + ROOT_PIXEL_TOP));
    *(int32_t*)(client + LUI_CURSOR_MOVED) = 1;

    if (!begin_event(state, "mousemove"))
        return;

    push_bool(state, "immediate", true);
    push_string(state, "rootName", root);
    push_bool(state, "waitingForKeyBind", *(const uint8_t*)(g_base + h1_addr::input::luiWaitingForKeyBind) != 0);
    push_number(state, "x", (x - 0.5f) * *(const float*)(data + ROOT_UNITS_WIDTH));
    push_number(state, "y", (y - 0.5f) * *(const float*)(data + ROOT_UNITS_HEIGHT));
    push_number(state, "controller", (float)controller);
    end_event(state);
}

bool h1_kbm_cursor_move(float* x, float* y, int dx, int dy)
{
    if (*x < 0.0f || *y < 0.0f)
    {
        *x = 0.5f;
        *y = 0.5f;
    }

    *x += (float)dx * CURSOR_SPEED / CURSOR_REFERENCE_WIDTH;
    *y += (float)dy * CURSOR_SPEED / CURSOR_REFERENCE_HEIGHT;
    *x = *x < 0.0f ? 0.0f : (*x > 1.0f ? 1.0f : *x);
    *y = *y < 0.0f ? 0.0f : (*y > 1.0f ? 1.0f : *y);

    return true;
}

bool h1_kbm_cursor_screen(float x, float y, float* screen_x, float* screen_y)
{
    *screen_x = x * IW_SCREEN_WIDTH;
    *screen_y = y * IW_SCREEN_HEIGHT;

    return true;
}
