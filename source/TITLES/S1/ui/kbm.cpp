#include "TITLES/S1/includes.hpp"

using cl_key_event_t = void (*)(int client, int controller, int key, int down, int time);
using sys_milliseconds_t = int (*)();
using controller_t = int (*)(int client);
using lui_root_data_t = uintptr_t (*)(const char* root, uintptr_t state);
using lui_set_float_t = void (*)(const char* name, uintptr_t state, float value);
using lui_begin_event_t = uint8_t (*)(int client, const char* name, uintptr_t state);
using lui_set_number_t = void (*)(const char* name, int value, uintptr_t state);
using lui_set_string_t = void (*)(const char* name, const char* value, uintptr_t state);
using lui_end_event_t = void (*)(uintptr_t state);

static constexpr int CLIENT = 0;
static constexpr float CURSOR_SPEED = 1.0f;
static constexpr float CURSOR_REFERENCE_WIDTH = 1920.0f;
static constexpr float CURSOR_REFERENCE_HEIGHT = 1080.0f;
static constexpr size_t LUI_CLIENT_STRIDE = 44;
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

static int controller_index()
{
    return ((controller_t)(base() + s1_addr::input::CL_ControllerIndexFromClientNum))(CLIENT);
}

void s1_kbm_key_event(int key, bool down)
{
    const int time = ((sys_milliseconds_t)(base() + s1_addr::input::Sys_Milliseconds))();

    ((cl_key_event_t)(base() + s1_addr::input::CL_KeyEvent))(CLIENT, controller_index(), key, down ? 1 : 0, time);
}

static const char* cursor_root(int controller)
{
    const uintptr_t quadrant = base() + s1_addr::input::luiRoots + LUI_ROOT_STRIDE * (size_t)controller;

    if (!*(const uint8_t*)(base() + s1_addr::input::luiFullscreenOnly) && *(const uint8_t*)(quadrant + LUI_ROOT_ACTIVE))
        return (const char*)(quadrant + LUI_ROOT_NAME);

    return (const char*)(base() + s1_addr::input::UIRootFull);
}

void s1_kbm_cursor_send(float x, float y)
{
    const uintptr_t g_base = base();
    const uintptr_t state = *(const uintptr_t*)(g_base + s1_addr::input::luaVM);

    if (!state)
        return;

    const int controller = controller_index();
    const char* const root = cursor_root(controller);
    const uintptr_t data = ((lui_root_data_t)(g_base + s1_addr::input::LUI_GetRootData))(root, state);

    if (!data || !readable(data + ROOT_PIXEL_LEFT, ROOT_UNITS_HEIGHT + sizeof(float) - ROOT_PIXEL_LEFT))
        return;

    const uintptr_t client = g_base + s1_addr::input::luiClients + LUI_CLIENT_STRIDE * (size_t)controller;

    *(float*)(client + LUI_CURSOR_X) = x * (*(const float*)(data + ROOT_PIXEL_RIGHT) - *(const float*)(data + ROOT_PIXEL_LEFT));
    *(float*)(client + LUI_CURSOR_Y) = y * (*(const float*)(data + ROOT_PIXEL_BOTTOM) - *(const float*)(data + ROOT_PIXEL_TOP));

    if (((lui_begin_event_t)(g_base + s1_addr::input::LUI_BeginEvent))(CLIENT, "mousemove", state) != 1)
        return;

    ((lui_set_number_t)(g_base + s1_addr::input::LUI_SetTableBool))("immediate", 1, state);
    ((lui_set_string_t)(g_base + s1_addr::input::LUI_SetTableString))("rootName", root, state);
    ((lui_set_float_t)(g_base + s1_addr::input::LUI_SetTableNumber))("x", state, (x - 0.5f) * *(const float*)(data + ROOT_UNITS_WIDTH));
    ((lui_set_float_t)(g_base + s1_addr::input::LUI_SetTableNumber))("y", state, (y - 0.5f) * *(const float*)(data + ROOT_UNITS_HEIGHT));
    ((lui_set_number_t)(g_base + s1_addr::input::LUI_SetTableInt))("controller", controller, state);
    ((lui_end_event_t)(g_base + s1_addr::input::LUI_EndEvent))(state);
}

bool s1_kbm_cursor_move(float* x, float* y, int dx, int dy)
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

bool s1_kbm_cursor_screen(float x, float y, float* screen_x, float* screen_y)
{
    *screen_x = x * IW_SCREEN_WIDTH;
    *screen_y = y * IW_SCREEN_HEIGHT;

    return true;
}
