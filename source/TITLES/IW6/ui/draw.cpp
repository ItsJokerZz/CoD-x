#include "TITLES/IW6/includes.hpp"

using draw_text_t = void (*)(const char* text, int max_chars, void* font, const float* color, int style, int cursor, float x, float y, float x_scale, float y_scale, float rotation, char cursor_char);
using draw_pic_t = void (*)(const float* color, void* material, float x, float y, float w, float h, float s0, float t0, float s1, float t1);
using register_font_t = void* (*)(const char* name, int image_track);
using register_material_t = void* (*)(const char* name);
using text_width_t = int (*)(const char* text, int max_chars, void* font);

static constexpr char CONSOLE_FONT[] = "fonts/consoleFont";
static constexpr char WHITE_MATERIAL[] = "white";
static constexpr int FONT_IMAGE_TRACK = 3;
static constexpr int TEXT_MAX_CHARS = 0x7FFFFFFF;
static constexpr int NO_CURSOR = -1;
static constexpr size_t FONT_PIXEL_HEIGHT = 8;
static constexpr int FONT_HEIGHT_MIN = 4;
static constexpr int FONT_HEIGHT_MAX = 256;

static draw_text_t g_draw_text = nullptr;
static draw_pic_t g_draw_pic = nullptr;
static register_font_t g_register_font = nullptr;
static register_material_t g_register_material = nullptr;
static text_width_t g_text_width = nullptr;
static void* g_font = nullptr;
static void* g_white = nullptr;
static float g_font_height = 0.0f;
static bool g_noted = false;

bool iw6_draw_install()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    g_draw_text = (draw_text_t)(base + iw6_addr::drawing::R_AddCmdDrawText);
    g_draw_pic = (draw_pic_t)(base + iw6_addr::drawing::R_AddCmdDrawStretchPic);
    g_register_font = (register_font_t)(base + iw6_addr::drawing::R_RegisterFont);
    g_register_material = (register_material_t)(base + iw6_addr::drawing::Material_RegisterHandle);
    g_text_width = (text_width_t)(base + iw6_addr::drawing::R_TextWidth);

    return true;
}

bool iw6_draw_ready()
{
    if (!g_draw_text)
        return false;

    if (!g_font)
    {
        void* const font = g_register_font(CONSOLE_FONT, FONT_IMAGE_TRACK);

        if (!font || !readable((uintptr_t)font + FONT_PIXEL_HEIGHT, sizeof(int32_t)))
            return false;

        const int32_t height = *(const int32_t*)((uintptr_t)font + FONT_PIXEL_HEIGHT);

        if (height < FONT_HEIGHT_MIN || height > FONT_HEIGHT_MAX)
            return false;

        g_font = font;
        g_font_height = (float)height;
    }

    if (!g_white)
        g_white = g_register_material(WHITE_MATERIAL);

    if (g_white && !g_noted)
    {
        g_noted = true;
        printf("[overlay] %s (%d px) and the white material are loaded, the console draws from R_EndFrame\n", CONSOLE_FONT, (int)g_font_height);
    }

    return g_white != nullptr;
}

void iw6_draw_rect(float x, float y, float w, float h, const float* color)
{
    if (g_white)
        g_draw_pic(color, g_white, x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f);
}

void* iw6_draw_material(const char* name)
{
    return g_register_material && name ? g_register_material(name) : nullptr;
}

void iw6_draw_image(void* material, float x, float y, float w, float h, const float* color)
{
    if (g_draw_pic && material)
        g_draw_pic(color, material, x, y, w, h, 0.0f, 0.0f, 1.0f, 1.0f);
}

static void draw_limited(const char* text, int max_chars, float x, float baseline, float glyph, const float* color)
{
    if (!g_font || glyph <= 0.0f || !text[0])
        return;

    const float scale = glyph / g_font_height;

    g_draw_text(text, max_chars, g_font, color, 0, NO_CURSOR, x, baseline, scale, scale, 0.0f, 0);
}

void iw6_draw_text(const char* text, float x, float baseline, float glyph, const float* color)
{
    draw_limited(text, TEXT_MAX_CHARS, x, baseline, glyph, color);
}

static float font_height(void* font)
{
    if (!font || !readable((uintptr_t)font + FONT_PIXEL_HEIGHT, sizeof(int32_t)))
        return 0.0f;

    const int32_t height = *(const int32_t*)((uintptr_t)font + FONT_PIXEL_HEIGHT);

    return height >= FONT_HEIGHT_MIN && height <= FONT_HEIGHT_MAX ? (float)height : 0.0f;
}

float iw6_draw_font_height(void* font)
{
    return font_height(font);
}

void* iw6_draw_font(const char* name)
{
    if (!g_register_font || !name)
        return nullptr;

    void* const font = g_register_font(name, FONT_IMAGE_TRACK);

    return font_height(font) > 0.0f ? font : nullptr;
}

void iw6_draw_font_text(void* font, const char* text, float x, float baseline, float glyph, const float* color, int style)
{
    const float height = font_height(font);

    if (height <= 0.0f || glyph <= 0.0f || !text || !text[0])
        return;

    const float scale = glyph / height;

    g_draw_text(text, TEXT_MAX_CHARS, font, color, style, NO_CURSOR, x, baseline, scale, scale, 0.0f, 0);
}

float iw6_draw_font_width(void* font, const char* text, float glyph)
{
    const float height = font_height(font);

    if (height <= 0.0f || glyph <= 0.0f || !text)
        return 0.0f;

    return (float)g_text_width(text, TEXT_MAX_CHARS, font) * glyph / height;
}

static float width_of(const char* text, int max_chars, float glyph)
{
    if (!g_font || glyph <= 0.0f)
        return 0.0f;

    return (float)g_text_width(text, max_chars, g_font) * glyph / g_font_height;
}

float iw6_draw_text_width(const char* text, float glyph)
{
    return width_of(text, TEXT_MAX_CHARS, glyph);
}

void iw6_draw_text_clipped(const char* text, float x, float baseline, float glyph, float max_width, const float* color)
{
    const int length = (int)strlen(text);

    if (width_of(text, TEXT_MAX_CHARS, glyph) <= max_width)
    {
        draw_limited(text, TEXT_MAX_CHARS, x, baseline, glyph, color);
        return;
    }

    int low = 0;
    int high = length;

    while (low < high)
    {
        const int middle = (low + high + 1) / 2;

        if (width_of(text, middle, glyph) <= max_width)
            low = middle;
        else
            high = middle - 1;
    }

    if (low > 0)
        draw_limited(text, low, x, baseline, glyph, color);
}
