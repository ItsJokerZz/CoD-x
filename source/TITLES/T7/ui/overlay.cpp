#include "TITLES/T7/includes.hpp"

static constexpr uintptr_t RENDER_BUFFER_OFFSETS = 0x28;

using draw_text_t = void (*)(void* place, const char* text, int max_chars, void* font, int horz, int vert, float x, float y, float scale, const float* color, int style);
using draw_pic_t = void (*)(void* place, int horz, int vert, const float* color, void* material, float x, float y, float w, float h);
static constexpr int ALIGN_NOSCALE = 5;
static constexpr int TEXT_MAX_CHARS = 0x7FFFFFFF;
static constexpr float GLYPH_UNITS = 48.0f;
static constexpr float DEV_ADVANCE = 0.5f;
static constexpr float DEFAULT_ADVANCE = 0.45f;
static constexpr float DISPLAY_ADVANCE = 0.338f;
static constexpr float BACKDROP = 0.05f;
static constexpr float REFERENCE_HEIGHT = 1080.0f;
static constexpr float DEV_GLYPH = 16.0f;
static constexpr float DEV_LINE = 18.0f;
static constexpr float DEFAULT_GLYPH = 20.0f;
static constexpr float DEFAULT_LINE = 22.0f;
static constexpr float FALLBACK_WIDTH = 1920.0f;
static constexpr float FALLBACK_HEIGHT = 1080.0f;
static constexpr size_t TTF_NAME_SPAN = 32;
static constexpr size_t SIZED_TEXT_MAX = 256;

static constexpr size_t PLACE_ORIGIN_X = 0x38 / sizeof(float);
static constexpr size_t PLACE_ORIGIN_Y = 0x3C / sizeof(float);
static constexpr size_t PLACE_WIDTH = 0x40 / sizeof(float);
static constexpr size_t PLACE_HEIGHT = 0x44 / sizeof(float);
static constexpr size_t PLACE_SAFE_X = 0x50 / sizeof(float);
static constexpr size_t PLACE_SAFE_Y = 0x54 / sizeof(float);
static constexpr size_t PLACE_SAFE_RIGHT = 0x58 / sizeof(float);
static constexpr size_t PLACE_SAFE_BOTTOM = 0x5C / sizeof(float);
static constexpr size_t PLACE_GLOBAL = 0x78 / sizeof(float);

struct view_t
{
    float global;
    float origin_x;
    float origin_y;
    float glyph;
};

static uintptr_t g_base = 0;
static void* g_font = nullptr;
static bool g_dev_font = false;
static volatile bool g_active = false;
static view_t g_view = { 1.0f, 0.0f, 0.0f, 0.0f };
static draw_text_t g_draw_text = nullptr;
static draw_pic_t g_draw_pic = nullptr;
static void* LUI_Render_s = nullptr;
static void* SCR_FlushDrawQueue_s = nullptr;
static volatile uint32_t g_lui_frames = 0;
static volatile uint32_t g_top_frame = 0;
static constexpr uint32_t TOP_FRAME_GRACE = 2;

static void* place()
{
    return (void*)(g_base + t7_addr::drawing::scrPlaceFull);
}

static void* white_material()
{
    return *(void* const*)(g_base + t7_addr::drawing::whiteMaterial);
}

static bool plausible(float width, float height)
{
    return width >= 320.0f && width <= 8192.0f && height >= 240.0f && height <= 8192.0f;
}

static bool resolve_font()
{
    if (g_font)
        return true;

    if (!white_material())
        return false;

    const uintptr_t ttf = *(const uintptr_t*)(g_base + t7_addr::drawing::devTtf);
    bool dev = false;

    if (ttf && readable(ttf, sizeof(uintptr_t)))
    {
        const uintptr_t name = *(const uintptr_t*)ttf;

        if (name && readable(name, TTF_NAME_SPAN))
        {
            const char* text = (const char*)name;

            dev = memchr(text, 0, TTF_NAME_SPAN) && strstr(text, "dev.ttf");
        }
    }

    g_dev_font = dev;
    g_font = (void*)(g_base + (dev ? t7_addr::drawing::Font_dev16 : t7_addr::drawing::Font_default20));

    return true;
}

static bool backend_ready(void*)
{
    return g_draw_text && g_draw_pic && resolve_font();
}

static bool backend_metrics(void*, overlay_metrics_t* out)
{
    const float* p = (const float*)place();

    float global = p[PLACE_GLOBAL];
    float width = p[PLACE_WIDTH];
    float height = p[PLACE_HEIGHT];
    float origin_x = p[PLACE_ORIGIN_X];
    float origin_y = p[PLACE_ORIGIN_Y];

    if (!(global > 0.1f && global < 10.0f))
        global = 1.0f;

    if (!plausible(width, height) || width < p[PLACE_SAFE_RIGHT] || height < p[PLACE_SAFE_BOTTOM])
    {
        width = p[PLACE_SAFE_X] + p[PLACE_SAFE_RIGHT];
        height = p[PLACE_SAFE_Y] + p[PLACE_SAFE_BOTTOM];

        if (!plausible(width, height))
        {
            width = FALLBACK_WIDTH;
            height = FALLBACK_HEIGHT;
        }
    }

    if (!(origin_x >= 0.0f && origin_x < width))
        origin_x = 0.0f;

    if (!(origin_y >= 0.0f && origin_y < height))
        origin_y = 0.0f;

    const float scale = height / REFERENCE_HEIGHT;

    g_view.global = global;
    g_view.origin_x = origin_x;
    g_view.origin_y = origin_y;
    g_view.glyph = (g_dev_font ? DEV_GLYPH : DEFAULT_GLYPH) * scale;

    out->width = width;
    out->height = height;
    out->font_height = (g_dev_font ? DEV_LINE : DEFAULT_LINE) * scale;

    return true;
}

static void backend_rect(void*, float x, float y, float w, float h, const float* color)
{
    void* white = white_material();

    if (!white)
        return;

    float fill[4];

    for (int i = 0; i < 3; ++i)
        fill[i] = color[i] * color[3] + BACKDROP * (1.0f - color[3]);

    fill[3] = 1.0f;

    const float g = g_view.global;

    g_draw_pic(place(), ALIGN_NOSCALE, ALIGN_NOSCALE, fill, white, (x + g_view.origin_x) / g, (y + g_view.origin_y) / g, w / g, h / g);
}

static void backend_text(void*, const char* text, float x, float baseline, const float* color)
{
    if (!g_font || g_view.glyph <= 0.0f)
        return;

    const float g = g_view.global;

    g_draw_text(place(), text, TEXT_MAX_CHARS, g_font, ALIGN_NOSCALE, ALIGN_NOSCALE, (x + g_view.origin_x) / g, (baseline + g_view.origin_y) / g, g_view.glyph / (GLYPH_UNITS * g), color, 0);
}

static float backend_sized_width(void*, const char* text, float glyph)
{
    return (float)text_visible_length(text) * glyph * (g_dev_font ? DEV_ADVANCE : DEFAULT_ADVANCE);
}

static float backend_width(void* context, const char* text)
{
    return backend_sized_width(context, text, g_view.glyph);
}

static float backend_display_width(void*, const char* text, float glyph)
{
    return (float)strlen(text) * glyph * DISPLAY_ADVANCE;
}

static void backend_display(void*, const char* text, float x, float baseline, float glyph, const float* color)
{
    if (glyph <= 0.0f)
        return;

    const float g = g_view.global;

    g_draw_text(place(), text, TEXT_MAX_CHARS, (void*)(g_base + t7_addr::drawing::Font_default48), ALIGN_NOSCALE, ALIGN_NOSCALE, (x + g_view.origin_x) / g, (baseline + g_view.origin_y) / g, glyph / (GLYPH_UNITS * g), color, 0);
}

static void backend_shade(void*, float x, float y, float w, float h, const float* color)
{
    void* white = white_material();

    if (!white)
        return;

    const float g = g_view.global;

    g_draw_pic(place(), ALIGN_NOSCALE, ALIGN_NOSCALE, color, white, (x + g_view.origin_x) / g, (y + g_view.origin_y) / g, w / g, h / g);
}

static void backend_sized_text(void*, const char* text, float x, float baseline, float glyph, float max_width, const float* color)
{
    if (!g_font || glyph <= 0.0f)
        return;

    const float advance = glyph * (g_dev_font ? DEV_ADVANCE : DEFAULT_ADVANCE);
    const int limit = advance > 0.0f ? (int)(max_width / advance) : 0;
    char clipped[SIZED_TEXT_MAX];
    size_t used = 0;
    int glyphs = 0;

    for (const char* p = text; *p && used + 2 < sizeof(clipped); ++p)
    {
        if (p[0] == '^' && p[1] >= '0' && p[1] <= '9')
        {
            clipped[used++] = *p++;
            clipped[used++] = *p;
            continue;
        }

        if (glyphs >= limit)
            break;

        clipped[used++] = *p;
        ++glyphs;
    }

    clipped[used] = 0;

    const float g = g_view.global;

    g_draw_text(place(), clipped, TEXT_MAX_CHARS, g_font, ALIGN_NOSCALE, ALIGN_NOSCALE, (x + g_view.origin_x) / g, (baseline + g_view.origin_y) / g, glyph / (GLYPH_UNITS * g), color, 0);
}

static constexpr int UI_ACTIVE_BIT = 26;

static volatile bool g_chat_allowed = false;
static volatile bool g_chat_lowered = false;
static uintptr_t g_scoreboard_dvar = 0;
static int g_scoreboard_bit = -1;
static volatile bool g_in_game = false;
static uintptr_t g_gameplay_dvar = 0;
static uintptr_t g_paused_dvar = 0;

static bool dvar_flag(uintptr_t dvar)
{
    const char* text = t7_dvar_checked(dvar);

    return text && text[0] && strcmp(text, "0") && strcmp(text, "false") && strcmp(text, "Off") && strcmp(text, "off");
}

static uintptr_t g_fps_dvar = 0;
static int g_fps_seen = -1;

void t7_overlay_poll()
{
    const uintptr_t base = (uintptr_t)get_base_address();

    if (!g_fps_dvar)
        g_fps_dvar = t7_dvar_find("cg_drawFPS");

    if (g_fps_dvar)
    {
        const int shown = dvar_flag(g_fps_dvar) ? 1 : 0;

        if (shown != g_fps_seen)
        {
            g_fps_seen = shown;
            overlay_set_fps_visible(shown != 0);
        }
    }

    if (!g_gameplay_dvar)
        g_gameplay_dvar = t7_dvar_find("cg_isGameplayActive");

    if (!g_paused_dvar)
        g_paused_dvar = t7_dvar_find("cl_paused");

    const uintptr_t bits = base + t7_addr::drawing::uiVisibilityBits;
    const bool menu_open = readable(bits, sizeof(uint64_t)) && ((*(const uint64_t*)bits >> UI_ACTIVE_BIT) & 1);

    if (g_scoreboard_bit < 0)
    {
        if (!g_scoreboard_dvar)
            g_scoreboard_dvar = t7_dvar_find("codx_ui_bit_scoreboard");

        if (g_scoreboard_dvar)
        {
            const char* const text = t7_dvar_checked(g_scoreboard_dvar);
            const int bit = text && text[0] ? atoi(text) : -1;

            if (bit >= 0 && bit < 64)
                g_scoreboard_bit = bit;
        }
    }

    const bool scoreboard = g_scoreboard_bit >= 0 && readable(bits, sizeof(uint64_t)) && ((*(const uint64_t*)bits >> g_scoreboard_bit) & 1);
    const bool gameplay = dvar_flag(g_gameplay_dvar);
    const bool allowed = gameplay && !dvar_flag(g_paused_dvar) && (!menu_open || scoreboard);

    g_in_game = gameplay;
    g_chat_allowed = allowed;
    g_chat_lowered = allowed && scoreboard;
}

static bool backend_chat_visible(void*)
{
    return g_chat_allowed;
}

static bool backend_chat_lowered(void*)
{
    return g_chat_lowered;
}

static bool backend_in_game(void*)
{
    return g_in_game;
}

static const overlay_backend_t g_backend = { nullptr, backend_ready, backend_metrics, backend_rect, backend_text, backend_width, backend_shade, backend_sized_text, backend_sized_width, backend_chat_visible, backend_in_game, backend_display, backend_display_width, backend_chat_lowered };

static uint64_t LUI_Render_d(uint64_t client, uint64_t a2, uint64_t a3, uint64_t a4, uint64_t a5, uint64_t a6, double x0, double x1, double x2, double x3, double x4, double x5, double x6, double x7)
{
    const uint64_t result = ((hook_passthrough_t)LUI_Render_s)(client, a2, a3, a4, a5, a6, x0, x1, x2, x3, x4, x5, x6, x7);

    if (g_active && (int32_t)client == 0)
    {
        g_lui_frames = g_lui_frames + 1;

        if (g_lui_frames - g_top_frame > TOP_FRAME_GRACE)
            overlay_frame(g_backend);
    }

    return result;
}

static bool render_buffer_ready()
{
    const uintptr_t info = *(const uintptr_t*)(g_base + t7_addr::drawing::renderCmdBufferInfo);

    return info && *(const uintptr_t*)info && *(const uintptr_t*)(info + RENDER_BUFFER_OFFSETS);
}

static uint64_t SCR_FlushDrawQueue_d(HOOK_ARGS)
{
    if (g_active && render_buffer_ready())
    {
        overlay_frame(g_backend);
        g_top_frame = g_lui_frames;
    }

    return ((hook_passthrough_t)SCR_FlushDrawQueue_s)(HOOK_FORWARD);
}

bool t7_overlay_install()
{
    g_base = get_base_address();
    g_draw_text = (draw_text_t)(g_base + t7_addr::drawing::UI_DrawText);
    g_draw_pic = (draw_pic_t)(g_base + t7_addr::drawing::UI_DrawHandlePic);
    g_font = nullptr;
    g_active = true;

    if (!HOOK(LUI_Render, g_base + t7_addr::lua::LUI_Render))
    {
        g_active = false;
        log_error("overlay", "The console and messages are off, a hook failed.");
        return false;
    }

    const bool top = HOOK(SCR_FlushDrawQueue, g_base + t7_addr::drawing::SCR_FlushDrawQueue);

    if (!top)
        log_warning("overlay", "The console draws below some screens, a hook failed.");

    static constexpr uint8_t RETURN_AT_ENTRY[] = { 0xC3 };

    const bool counter = patch_code(g_base + t7_addr::client::CG_DrawFPS, RETURN_AT_ENTRY, sizeof(RETURN_AT_ENTRY));

    if (!counter)
        log_warning("overlay", "The game's own FPS counter could not be turned off.");

    overlay_commands_register();
    input_block_install();
    input_set_player_resolver(t7_user_player);
    input_start();

    return true;
}

void t7_overlay_remove()
{
    input_stop();
    g_active = false;
}
