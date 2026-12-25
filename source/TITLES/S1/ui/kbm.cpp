#include "TITLES/S1/includes.hpp"

using cl_key_event_t = void (*)(int client, int controller, int key, int down, int time);
using sys_milliseconds_t = int (*)();
using controller_t = int (*)(int client);
using lui_set_float_t = void (*)(const char* name, uintptr_t state, float value);
using lui_begin_event_t = uint8_t (*)(int client, const char* name, uintptr_t state);
using lui_set_number_t = void (*)(const char* name, int value, uintptr_t state);
using lui_set_string_t = void (*)(const char* name, const char* value, uintptr_t state);
using lui_end_event_t = void (*)(uintptr_t state);

static constexpr int CLIENT = 0;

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

void s1_kbm_cursor_send(float x, float y)
{
    const uintptr_t g_base = base();
    const uintptr_t state = *(const uintptr_t*)(g_base + s1_addr::input::luaVM);

    if (!state)
        return;

    const int controller = controller_index();
    iw_cursor_t cursor = {};

    if (!iw_cursor_place(x, y, controller, state, &cursor))
        return;

    if (((lui_begin_event_t)(g_base + s1_addr::input::LUI_BeginEvent))(CLIENT, "mousemove", state) != 1)
        return;

    ((lui_set_number_t)(g_base + s1_addr::input::LUI_SetTableBool))("immediate", 1, state);
    ((lui_set_string_t)(g_base + s1_addr::input::LUI_SetTableString))("rootName", cursor.root, state);
    ((lui_set_float_t)(g_base + s1_addr::input::LUI_SetTableNumber))("x", state, cursor.x);
    ((lui_set_float_t)(g_base + s1_addr::input::LUI_SetTableNumber))("y", state, cursor.y);
    ((lui_set_number_t)(g_base + s1_addr::input::LUI_SetTableInt))("controller", controller, state);
    ((lui_end_event_t)(g_base + s1_addr::input::LUI_EndEvent))(state);
}
