#include "TITLES/H1/includes.hpp"

using draw_text_t = void* (*)(const char* text, int max_chars, void* font, int font_height, const float* color, int style, float x, float y, float x_scale, float y_scale, float rotation, const float* glow, void* left, void* right, int a, int b, int c, int d, void* style_data);
using draw_pic_t = void (*)(const float* color, void* material, float x, float y, float w, float h, float s0, float t0, float s1, float t1);
using find_asset_t = void* (*)(int type, const char* name, int create_default);

static constexpr size_t FONT_PIXEL_HEIGHT = 8;
static constexpr size_t REAL_VIEWPORT_WIDTH = 0x24;
static constexpr int ASSET_MATERIAL = 8;

static float screen_scale()
{
    const float width = *(const float*)((uintptr_t)get_base_address() + h1_addr::drawing::scrPlaceFull + REAL_VIEWPORT_WIDTH);

    return width > 0.0f ? width / IW_SCREEN_WIDTH : 1.0f;
}

void* h1_register_material(const char* name)
{
    if (h1_cursor_name(name))
        return h1_cursor_material();

    return ((find_asset_t)((uintptr_t)get_base_address() + h1_addr::drawing::DB_FindXAssetHeader))(ASSET_MATERIAL, name, 1);
}

void h1_draw_text(const char* text, int max_chars, void* font, const float* color, int style, int, float x, float y, float x_scale, float y_scale, float rotation, char)
{
    const int height = *(const int32_t*)((uintptr_t)font + FONT_PIXEL_HEIGHT);
    const float scale = screen_scale();

    ((draw_text_t)((uintptr_t)get_base_address() + h1_addr::drawing::R_AddCmdDrawText))(text, max_chars, font, height, color, style, x * scale, y * scale, x_scale * scale, y_scale * scale, rotation, nullptr, nullptr, nullptr, 0, 0, 0, 0, nullptr);
}

void h1_draw_pic(const float* color, void* material, float x, float y, float w, float h, float s0, float t0, float s1, float t1)
{
    const float scale = screen_scale();

    ((draw_pic_t)((uintptr_t)get_base_address() + h1_addr::drawing::R_AddCmdDrawStretchPic))(color, material, x * scale, y * scale, w * scale, h * scale, s0, t0, s1, t1);
}
