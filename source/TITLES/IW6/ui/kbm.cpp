#include "TITLES/IW6/includes.hpp"

using cl_key_event_t = void (*)(int client, int key, int down);
using lui_mouse_move_t = void (*)(int client, int x, int y);

static constexpr int CLIENT = 0;
static constexpr size_t VID_HEIGHT = 4;
static constexpr float CURSOR_SPEED = 1.0f;
static constexpr float CURSOR_REFERENCE_HEIGHT = 1080.0f;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

static bool vid_size(uint32_t* width, uint32_t* height)
{
    *width = *(const uint32_t*)(base() + iw6_addr::input::vidConfig);
    *height = *(const uint32_t*)(base() + iw6_addr::input::vidConfig + VID_HEIGHT);

    return *width && *height;
}

void iw6_kbm_key_event(int key, bool down)
{
    ((cl_key_event_t)(base() + iw6_addr::input::CL_KeyEvent))(CLIENT, key, down ? 1 : 0);
}

void iw6_kbm_cursor_send(float x, float y)
{
    ((lui_mouse_move_t)(base() + iw6_addr::input::LUI_MouseMove))(CLIENT, (int)x, (int)y);
}

bool iw6_kbm_cursor_move(float* x, float* y, int dx, int dy)
{
    uint32_t width = 0;
    uint32_t height = 0;

    if (!vid_size(&width, &height))
        return false;

    if (*x < 0.0f || *y < 0.0f)
    {
        *x = width * 0.5f;
        *y = height * 0.5f;
    }

    const float speed = CURSOR_SPEED * (float)height / CURSOR_REFERENCE_HEIGHT;

    *x += (float)dx * speed;
    *y += (float)dy * speed;
    *x = *x < 0.0f ? 0.0f : (*x > (float)(width - 1) ? (float)(width - 1) : *x);
    *y = *y < 0.0f ? 0.0f : (*y > (float)(height - 1) ? (float)(height - 1) : *y);

    return true;
}

bool iw6_kbm_cursor_screen(float x, float y, float* screen_x, float* screen_y)
{
    uint32_t width = 0;
    uint32_t height = 0;

    if (!vid_size(&width, &height))
        return false;

    *screen_x = x * IW_SCREEN_WIDTH / (float)width;
    *screen_y = y * IW_SCREEN_HEIGHT / (float)height;

    return true;
}
