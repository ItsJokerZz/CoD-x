#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/input/cursor.hpp"

using lui_root_data_t = uintptr_t (*)(const char* root, uintptr_t state);

static constexpr float CURSOR_SPEED = 1.0f;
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

bool iw_cursor_move(float* x, float* y, int dx, int dy)
{
    if (*x < 0.0f || *y < 0.0f)
    {
        *x = 0.5f;
        *y = 0.5f;
    }

    *x += (float)dx * CURSOR_SPEED / IW_SCREEN_WIDTH;
    *y += (float)dy * CURSOR_SPEED / IW_SCREEN_HEIGHT;
    *x = *x < 0.0f ? 0.0f : (*x > 1.0f ? 1.0f : *x);
    *y = *y < 0.0f ? 0.0f : (*y > 1.0f ? 1.0f : *y);

    return true;
}

bool iw_cursor_screen(float x, float y, float* screen_x, float* screen_y)
{
    *screen_x = x * IW_SCREEN_WIDTH;
    *screen_y = y * IW_SCREEN_HEIGHT;

    return true;
}

static const char* cursor_root(uintptr_t base, int controller)
{
    const uintptr_t quadrant = base + g_iw->luiRoots + LUI_ROOT_STRIDE * (size_t)controller;

    if (!*(const uint8_t*)(base + g_iw->luiFullscreenOnly) && *(const uint8_t*)(quadrant + LUI_ROOT_ACTIVE))
        return (const char*)(quadrant + LUI_ROOT_NAME);

    return (const char*)(base + g_iw->UIRootFull);
}

bool iw_cursor_place(float x, float y, int controller, uintptr_t state, iw_cursor_t* out)
{
    const uintptr_t base = (uintptr_t)get_base_address();

    out->root = cursor_root(base, controller);

    const uintptr_t data = ((lui_root_data_t)(base + g_iw->LUI_GetRootData))(out->root, state);

    if (!data || !readable(data + ROOT_PIXEL_LEFT, ROOT_UNITS_HEIGHT + sizeof(float) - ROOT_PIXEL_LEFT))
        return false;

    out->client = base + g_iw->luiClients + LUI_CLIENT_STRIDE * (size_t)controller;
    *(float*)(out->client + LUI_CURSOR_X) = x * (*(const float*)(data + ROOT_PIXEL_RIGHT) - *(const float*)(data + ROOT_PIXEL_LEFT));
    *(float*)(out->client + LUI_CURSOR_Y) = y * (*(const float*)(data + ROOT_PIXEL_BOTTOM) - *(const float*)(data + ROOT_PIXEL_TOP));
    out->x = (x - 0.5f) * *(const float*)(data + ROOT_UNITS_WIDTH);
    out->y = (y - 0.5f) * *(const float*)(data + ROOT_UNITS_HEIGHT);

    return true;
}
