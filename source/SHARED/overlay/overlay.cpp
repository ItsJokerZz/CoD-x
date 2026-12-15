#include "includes.hpp"

static constexpr float CHAT_BASELINE = 0.78f;
static constexpr float SIZE_LIMIT = 65536.0f;
static constexpr float FPS_EDGE = 6.0f;
static constexpr float CARET_WIDTH = 2.0f;
static constexpr float CARET_TOP = 0.15f;
static constexpr uint64_t CARET_BLINK_US = 256000;

static constexpr float CON_REFERENCE_HEIGHT = 1080.0f;
static constexpr float CON_VIRTUAL_HEIGHT = 480.0f;
static constexpr float CON_MARGIN = 4.0f;
static constexpr float CON_LINE = 16.0f;
static constexpr float CON_PAD = 6.0f;
static constexpr float CON_EDGE = 2.0f;
static constexpr float CON_EDGE_SHADE = 0.5f;
static constexpr float CON_VALUE_COLUMN = 450.0f;
static constexpr size_t CON_NAME_CHARS = 24;
static constexpr float CON_VALUE_CHARS_IN = 25.0f;
static constexpr size_t CON_VALUE_CHARS = 40;
static constexpr float CON_OUTPUT_TOP = 32.0f;
static constexpr float CON_BAR_WIDTH = 10.0f;
static constexpr float CON_BAR_MIN = 10.0f;
static constexpr float CON_BUILD_RAISE = 18.0f;
static constexpr float CON_LINES_RESERVE = 24.0f;
static constexpr char CON_TOO_MANY[] = "%i matches (too many to show here, press shift+tilde to open full console)";
static constexpr char CON_LATCHED[] = "  latched value";
static constexpr char CON_DEFAULT[] = "  default";
static constexpr char CON_CURSOR[] = "|";
static constexpr char CON_OVERWRITE_CURSOR[] = "_";

static const float WHITE[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
static const float YELLOW[4] = { 1.0f, 0.92f, 0.1f, 1.0f };
static const float WATERMARK_COLOR[4] = { 0.666f, 0.666f, 0.666f, 0.666f };
static float g_con_colors[OVERLAY_COLORS][4] = {
    { 0.25f, 0.25f, 0.2f, 1.0f },
    { 0.4f, 0.4f, 0.35f, 1.0f },
    { 0.35f, 0.35f, 0.3f, 0.75f },
    { 1.0f, 1.0f, 0.95f, 0.6f },
    { 0.15f, 0.15f, 0.1f, 0.6f },
};
static float* const CON_INPUT_BOX = g_con_colors[OVERLAY_COLOR_INPUT];
static float* const CON_HINT_BOX = g_con_colors[OVERLAY_COLOR_HINT];
static float* const CON_OUTPUT_BOX = g_con_colors[OVERLAY_COLOR_OUTPUT];
static float* const CON_BAR = g_con_colors[OVERLAY_COLOR_BAR];
static float* const CON_SLIDER = g_con_colors[OVERLAY_COLOR_SLIDER];
static constexpr float CON_WRAP_SPARE = 18.0f;
static constexpr char CON_WIDTH_SAMPLE[] = "0123456789";
static constexpr int CON_WRAP_DEFAULT = 150;
static constexpr char CON_DEFAULT_COLOR = '7';

static volatile uint32_t g_hidden_channels = 0;
static volatile bool g_noprint = false;
static volatile int g_wrap_chars = CON_WRAP_DEFAULT;
static const float CON_PROMPT_COLOR[4] = { 1.0f, 1.0f, 0.0f, 1.0f };
static const float CON_TEXT[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
static const float CON_DVAR_NAME[4] = { 1.0f, 1.0f, 0.8f, 1.0f };
static const float CON_COMMAND_NAME[4] = { 0.8f, 0.8f, 1.0f, 1.0f };
static const float CON_DIM[4] = { 0.8f, 0.8f, 0.8f, 1.0f };

struct overlay_state_t
{
    volatile bool     visible;
    volatile bool     log_visible;
    volatile bool     fps_visible;
    volatile int      scroll;
    volatile int      visible_lines;
    volatile uint32_t frames;
    overlay_clock_t   clock;
    volatile int      text_lock;
    char              input[OVERLAY_INPUT_LEN];
    int               input_cursor;
    bool              input_overwrite;
    char              prompt[OVERLAY_LABEL_LEN];
    char              hint[OVERLAY_LABEL_LEN];
    overlay_matches_t matches;
    bool              chat_input;
    char              chat_prompt[OVERLAY_LABEL_LEN];
    char              chat_text[OVERLAY_INPUT_LEN];
    int               chat_cursor;
    bool              chat_overwrite;
    volatile bool     chat_native;
    volatile bool     chat_native_input;
    bool              fps_primed;
    uint64_t          fps_start;
    uint32_t          fps_count;
    float             fps_value;
    char              fps_text[32];
    line_ring_t       log;
    line_ring_t       chat;
};

struct console_frame_t
{
    float scale;
    float line;
    float pad;
    float min_x;
    float min_y;
    float max_x;
    float max_y;
};

static overlay_state_t g_overlay;
static overlay_matches_t g_matches_drawn;

static uint64_t now_us()
{
    return g_overlay.clock ? g_overlay.clock() : sceKernelGetProcessTime();
}

static void store_text(char* target, size_t size, const char* text)
{
    spin_lock(&g_overlay.text_lock);
    str_copy(target, size, text);
    spin_unlock(&g_overlay.text_lock);
}

static void load_text(char* out, size_t size, const char* source)
{
    spin_lock(&g_overlay.text_lock);
    str_copy(out, size, source);
    spin_unlock(&g_overlay.text_lock);
}

static float text_width(const overlay_backend_t& b, const char* text)
{
    return b.width ? b.width(b.user, text) : 0.0f;
}

static void measure_fps(uint64_t now)
{
    if (!g_overlay.fps_primed)
    {
        g_overlay.fps_primed = true;
        g_overlay.fps_start = now;
    }

    ++g_overlay.fps_count;

    const uint64_t elapsed = now - g_overlay.fps_start;

    if (elapsed < OVERLAY_FPS_WINDOW_US)
        return;

    g_overlay.fps_value = (float)g_overlay.fps_count * 1000000.0f / (float)elapsed;
    g_overlay.fps_start = now;
    g_overlay.fps_count = 0;

    snprintf(g_overlay.fps_text, sizeof(g_overlay.fps_text), "%d", (int)(g_overlay.fps_value + 0.5f));
}

static constexpr char CHAT_PREFIX_CODE = ';';
static constexpr float CHAT_GLYPH_ADVANCE = 0.5f;

static const float CHAT_PREFIX_RGB[3] = { 0.941f, 0.902f, 0.549f };

static bool chat_code(const char* p)
{
    return p[0] == '^' && (p[1] == CHAT_PREFIX_CODE || (p[1] >= '0' && p[1] <= '9'));
}

static float chat_run_width(const overlay_backend_t& b, const char* run, float glyph)
{
    if (b.sized_width)
        return b.sized_width(b.user, run, glyph);

    return (float)strlen(run) * glyph * CHAT_GLYPH_ADVANCE;
}

static void draw_chat_run(const overlay_backend_t& b, const char* run, float* at, float baseline, float glyph, float right, const float* rgb, float alpha)
{
    if (!run[0] || *at >= right)
        return;

    const float color[4] = { rgb ? rgb[0] : 1.0f, rgb ? rgb[1] : 1.0f, rgb ? rgb[2] : 1.0f, alpha };

    b.sized(b.user, run, *at, baseline, glyph, right - *at, color);
    *at += chat_run_width(b, run, glyph);
}

static void draw_chat_line(const overlay_backend_t& b, const char* line, float x, float baseline, float glyph, float right, float alpha)
{
    char run[LINES_LEN];
    size_t used = 0;
    const float* rgb = nullptr;
    float at = x;

    for (const char* p = line;; ++p)
    {
        if (*p && !chat_code(p))
        {
            if (used + 1 < sizeof(run))
                run[used++] = *p;

            continue;
        }

        run[used] = 0;
        draw_chat_run(b, run, &at, baseline, glyph, right, rgb, alpha);
        used = 0;

        if (!*p)
            break;

        const char code = p[1];

        ++p;

        if (code == CHAT_PREFIX_CODE)
        {
            rgb = CHAT_PREFIX_RGB;
        }
        else
        {
            rgb = nullptr;
            run[used++] = '^';
            run[used++] = code;
        }
    }
}

static void draw_chat(const overlay_backend_t& b, const overlay_metrics_t& m, uint64_t now)
{
    const int count = lines_count(&g_overlay.chat);
    const bool typing = g_overlay.chat_input;

    if (!count || g_overlay.chat_native || !b.shade || !b.sized || (b.chat_visible && !b.chat_visible(b.user)))
        return;

    const int show = count < OVERLAY_CHAT_LINES ? count : OVERLAY_CHAT_LINES;
    const float unit = m.height / OVERLAY_CHAT_SCREEN;
    const float row = OVERLAY_CHAT_ROW * unit;
    const float width = OVERLAY_CHAT_WIDTH * unit;
    const float indent = OVERLAY_CHAT_INDENT * unit;
    const bool lowered = b.chat_lowered && b.chat_lowered(b.user);
    int visible = 0;

    if (lowered)
    {
        for (int i = 0; i < show; ++i)
        {
            char probe[LINES_LEN];
            uint64_t stamp = 0;

            if (lines_get(&g_overlay.chat, count - show + i, probe, sizeof(probe), &stamp) && probe[0] && (typing || (now > stamp ? now - stamp : 0) < OVERLAY_CHAT_HOLD_US + OVERLAY_CHAT_FADE_US))
                ++visible;
        }
    }

    const float top = lowered ? (OVERLAY_CHAT_LOWERED_BOTTOM - (float)visible * OVERLAY_CHAT_ROW) * unit : OVERLAY_CHAT_TOP * unit;
    int slot = 0;

    for (int i = 0; i < show; ++i)
    {
        char line[LINES_LEN];
        uint64_t stamp = 0;

        if (!lines_get(&g_overlay.chat, count - show + i, line, sizeof(line), &stamp) || !line[0])
            continue;

        const uint64_t age = typing ? 0 : now > stamp ? now - stamp : 0;

        if (age >= OVERLAY_CHAT_HOLD_US + OVERLAY_CHAT_FADE_US)
            continue;

        float alpha = 1.0f;

        if (age > OVERLAY_CHAT_HOLD_US)
            alpha = (float)(OVERLAY_CHAT_HOLD_US + OVERLAY_CHAT_FADE_US - age) / (float)OVERLAY_CHAT_FADE_US;

        const float y = top + (float)(lowered ? slot++ : i) * row;
        const float shade[4] = { 0.0f, 0.0f, 0.0f, OVERLAY_CHAT_SHADE * alpha };

        b.shade(b.user, 0.0f, y, width, row, shade);
        draw_chat_line(b, line, indent, y + row * CHAT_BASELINE, OVERLAY_CHAT_TEXT * unit, width, alpha);
    }
}

static void draw_fps(const overlay_backend_t& b, const overlay_metrics_t& m)
{
    if (!g_overlay.fps_visible || !g_overlay.fps_text[0])
        return;

    const float unit = m.height / OVERLAY_FPS_SCREEN;
    const float right = m.width - FPS_EDGE;

    if (!b.display || !b.display_width)
    {
        b.text(b.user, g_overlay.fps_text, right - text_width(b, g_overlay.fps_text), FPS_EDGE + m.font_height, YELLOW);
        return;
    }

    const float glyph = OVERLAY_FPS_GLYPH * unit;
    float x = right - OVERLAY_FPS_INSET * unit - b.display_width(b.user, g_overlay.fps_text, glyph);

    if (x < FPS_EDGE)
        x = FPS_EDGE;

    b.display(b.user, g_overlay.fps_text, x, OVERLAY_FPS_BASELINE * unit, glyph, YELLOW);
}

static void draw_watermark(const overlay_backend_t& b, const overlay_metrics_t& m)
{
    if (g_overlay.visible || (b.in_game && b.in_game(b.user)))
        return;

    b.text(b.user, OVERLAY_WATERMARK, OVERLAY_WATERMARK_X, m.font_height, WATERMARK_COLOR);
}

static bool caret_on(uint64_t now)
{
    return (now / CARET_BLINK_US) % 2 == 0;
}

static float part_width(const overlay_backend_t& b, const char* text, int from, int to, float glyph, bool sized)
{
    char part[OVERLAY_INPUT_LEN];
    const int length = to > from ? to - from : 0;

    if (length <= 0)
        return 0.0f;

    str_copy(part, length + 1 < (int)sizeof(part) ? (size_t)length + 1 : sizeof(part), text + from);

    if (sized)
        return chat_run_width(b, part, glyph);

    return text_width(b, part);
}

static int window_start(const overlay_backend_t& b, const char* text, int cursor, float room, float glyph, bool sized)
{
    int start = 0;

    while (start < cursor && part_width(b, text, start, cursor, glyph, sized) > room)
        ++start;

    return start;
}

static void draw_chat_input(const overlay_backend_t& b, const overlay_metrics_t& m, uint64_t now)
{
    char prompt[OVERLAY_LABEL_LEN];
    char text[OVERLAY_INPUT_LEN];

    spin_lock(&g_overlay.text_lock);

    const bool active = g_overlay.chat_input;
    const bool overwrite = g_overlay.chat_overwrite;
    int cursor = g_overlay.chat_cursor;

    str_copy(prompt, sizeof(prompt), g_overlay.chat_prompt);
    str_copy(text, sizeof(text), g_overlay.chat_text);
    spin_unlock(&g_overlay.text_lock);

    if (!active || g_overlay.chat_native_input || !b.shade || !b.sized)
        return;

    const float unit = m.height / OVERLAY_CHAT_SCREEN;
    const float row = OVERLAY_CHAT_ROW * unit;
    const float width = OVERLAY_CHAT_WIDTH * unit;
    const float indent = OVERLAY_CHAT_INDENT * unit;
    const float glyph = OVERLAY_CHAT_TEXT * unit;
    const bool lowered = b.chat_lowered && b.chat_lowered(b.user);
    const float y = (lowered ? OVERLAY_CHAT_LOWERED_BOTTOM : OVERLAY_CHAT_TOP + (float)OVERLAY_CHAT_LINES * OVERLAY_CHAT_ROW) * unit;
    const float baseline = y + row * CHAT_BASELINE;
    const float shade[4] = { 0.0f, 0.0f, 0.0f, OVERLAY_CHAT_INPUT_SHADE };
    const float prompt_color[4] = { CHAT_PREFIX_RGB[0], CHAT_PREFIX_RGB[1], CHAT_PREFIX_RGB[2], 1.0f };

    b.shade(b.user, 0.0f, y, width, row, shade);
    b.sized(b.user, prompt, indent, baseline, glyph, width - indent, prompt_color);

    const float x = indent + chat_run_width(b, prompt, glyph) + glyph * CHAT_GLYPH_ADVANCE;
    const int length = (int)strlen(text);

    if (cursor < 0 || cursor > length)
        cursor = length;

    const float room = width - x - indent - CARET_WIDTH;
    const int start = window_start(b, text, cursor, room, glyph, true);

    if (text[start])
        b.sized(b.user, text + start, x, baseline, glyph, room, WHITE);

    if (!caret_on(now))
        return;

    const float at = x + part_width(b, text, start, cursor, glyph, true);

    if (overwrite)
        b.sized(b.user, CON_OVERWRITE_CURSOR, at, baseline, glyph, width - at, WHITE);
    else
        b.rect(b.user, at, y + row * CARET_TOP, CARET_WIDTH, row * (1.0f - 2.0f * CARET_TOP), WHITE);
}

static void fill(const overlay_backend_t& b, float x, float y, float w, float h, const float* color)
{
    if (b.shade)
        b.shade(b.user, x, y, w, h, color);
    else
        b.rect(b.user, x, y, w, h, color);
}

static void console_box(const overlay_backend_t& b, const console_frame_t& f, float x, float y, float w, float h, const float* color)
{
    if (color[3] == 0.0f)
        return;

    const float edge[4] = { color[0] * CON_EDGE_SHADE, color[1] * CON_EDGE_SHADE, color[2] * CON_EDGE_SHADE, color[3] };
    const float thick = CON_EDGE * f.scale;

    fill(b, x, y, w, h, color);
    fill(b, x, y, thick, h, edge);
    fill(b, (x + w) - thick, y, thick, h, edge);
    fill(b, x, y, w, thick, edge);
    fill(b, x, (y + h) - thick, w, thick, edge);
}

static void console_text(const overlay_backend_t& b, const char* text, size_t limit, float x, float baseline, const float* color)
{
    char clipped[OVERLAY_INPUT_LEN];
    size_t used = 0;
    size_t shown = 0;

    for (const char* p = text; *p && used + 2 < sizeof(clipped); ++p)
    {
        if (p[0] == '^' && p[1] && p[1] != '^')
        {
            clipped[used++] = *p++;
            clipped[used++] = *p;
            continue;
        }

        if (shown >= limit)
            break;

        clipped[used++] = *p;
        ++shown;
    }

    clipped[used] = 0;
    b.text(b.user, clipped, x, baseline, color);
}

static void highlight_name(const char* name, const char* stem, bool fuzzy, char* out, size_t size)
{
    size_t used = 0;
    const size_t stem_length = strlen(stem);

    if (!stem_length)
    {
        str_copy(out, size, name);
        return;
    }

    if (fuzzy)
    {
        size_t matched = 0;
        bool lit = false;

        for (const char* p = name; *p && used + 6 < size; ++p)
        {
            const bool hit = matched < stem_length && tolower((uint8_t)*p) == tolower((uint8_t)stem[matched]);

            if (hit != lit)
            {
                out[used++] = '^';
                out[used++] = hit ? '2' : '7';
                lit = hit;
            }

            if (hit)
                ++matched;

            out[used++] = *p;
        }

        if (lit && used + 2 < size)
        {
            out[used++] = '^';
            out[used++] = '7';
        }

        out[used] = 0;
        return;
    }

    const char* at = nullptr;

    for (const char* p = name; *p && !at; ++p)
        if (!strncasecmp(p, stem, stem_length))
            at = p;

    if (!at)
    {
        str_copy(out, size, name);
        return;
    }

    snprintf(out, size, "%.*s^2%.*s^7%s", (int)(at - name), name, (int)stem_length, at, at + stem_length);
}

static bool console_frame(const overlay_metrics_t& m, console_frame_t* out)
{
    if (!(m.width > 0.0f && m.width < SIZE_LIMIT && m.height > 0.0f && m.height < SIZE_LIMIT))
        return false;

    const float margin = floorf(CON_MARGIN * m.height / CON_VIRTUAL_HEIGHT);

    out->scale = m.height / CON_REFERENCE_HEIGHT;
    out->line = CON_LINE * out->scale;
    out->pad = CON_PAD * out->scale;
    out->min_x = margin;
    out->min_y = margin;
    out->max_x = floorf(m.width - margin);
    out->max_y = floorf(m.height - margin);

    return out->max_x > out->min_x && out->max_y > out->min_y;
}

static void draw_output(const overlay_backend_t& b, const console_frame_t& f)
{
    const float top = f.min_y + CON_OUTPUT_TOP * f.scale;

    console_box(b, f, f.min_x, top, f.max_x - f.min_x, f.max_y - top, CON_OUTPUT_BOX);

    const float glyph = b.width ? b.width(b.user, CON_WIDTH_SAMPLE) / (float)(sizeof(CON_WIDTH_SAMPLE) - 1) : 0.0f;

    if (glyph > 0.0f)
        g_wrap_chars = (int)(((f.max_x - f.min_x) - (CON_BAR_WIDTH + CON_WRAP_SPARE) * f.scale - 2.0f * f.pad) / glyph);

    const float x = f.min_x + f.pad;
    const float y = top + f.pad;
    const float w = (f.max_x - f.min_x) - 2.0f * f.pad;
    const float h = (f.max_y - top) - 2.0f * f.pad;

    b.text(b.user, console_build_line(), x, (y + h - CON_BUILD_RAISE * f.scale) + f.line, CON_PROMPT_COLOR);

    const int stored = lines_count(&g_overlay.log);
    const int visible = (int)(((f.max_y - f.min_y) - 2.0f * f.line - CON_LINES_RESERVE * f.scale) / f.line);
    int scroll = g_overlay.scroll;

    if (scroll > stored - visible)
        scroll = stored - visible > 0 ? stored - visible : 0;

    if (scroll < 0)
        scroll = 0;

    g_overlay.scroll = scroll;
    g_overlay.visible_lines = visible;

    const int display = stored - scroll;
    const float bar = CON_BAR_WIDTH * f.scale;
    const float bar_x = (x + w) - bar;

    console_box(b, f, bar_x, y, bar, h, CON_BAR);

    if (stored <= visible || visible <= 0)
    {
        console_box(b, f, bar_x, y, bar, h, CON_SLIDER);
    }
    else
    {
        const float per_line = 1.0f / (float)(stored - visible);
        float place = (float)(display - visible) * per_line;

        place = place < 0.0f ? 0.0f : place > 1.0f ? 1.0f : place;

        float slider = ceilf((float)visible * per_line * h);

        if (slider < CON_BAR_MIN * f.scale)
            slider = CON_BAR_MIN * f.scale;

        if (slider > h)
            slider = h;

        console_box(b, f, bar_x, y + (h - slider) * place, bar, slider, CON_SLIDER);
    }

    int first = display - visible;
    int rows = visible;
    float line_y = y;

    if (first < 0)
    {
        line_y -= f.line * (float)first;
        rows += first;
        first = 0;
    }

    for (int i = 0; i < rows; ++i)
    {
        char line[LINES_LEN];

        line_y += f.line;

        if (lines_get(&g_overlay.log, first + i, line, sizeof(line), nullptr) && line[0])
            b.text(b.user, line, x, line_y, CON_TEXT);
    }
}

static float draw_input(const overlay_backend_t& b, const console_frame_t& f, uint64_t now)
{
    char prompt[OVERLAY_LABEL_LEN];
    char input[OVERLAY_INPUT_LEN];

    load_text(prompt, sizeof(prompt), g_overlay.prompt[0] ? g_overlay.prompt : OVERLAY_PROMPT);
    spin_lock(&g_overlay.text_lock);
    str_copy(input, sizeof(input), g_overlay.input);
    int cursor = g_overlay.input_cursor;
    const bool overwrite = g_overlay.input_overwrite;
    spin_unlock(&g_overlay.text_lock);

    const float x = f.min_x + f.pad;
    const float y = f.min_y + f.pad;

    console_box(b, f, f.min_x, f.min_y, f.max_x - f.min_x, f.line + 2.0f * f.pad, CON_INPUT_BOX);
    b.text(b.user, prompt, x, y + f.line, CON_PROMPT_COLOR);

    const float left = x + text_width(b, prompt);
    const int length = (int)strlen(input);

    if (cursor < 0 || cursor > length)
        cursor = length;

    const float room = (f.max_x - f.pad) - left;
    const int start = window_start(b, input, cursor, room, 0.0f, false);
    const float advance = text_width(b, "M");
    const size_t fits = advance > 0.0f ? (size_t)(room / advance) : (size_t)length;

    if (input[start])
        console_text(b, input + start, fits, left, y + f.line, CON_TEXT);

    if (caret_on(now))
        b.text(b.user, overwrite ? CON_OVERWRITE_CURSOR : CON_CURSOR, left + part_width(b, input, start, cursor, 0.0f, false), y + f.line, CON_TEXT);

    return left;
}

static void draw_matches(const overlay_backend_t& b, const console_frame_t& f, float left)
{
    spin_lock(&g_overlay.text_lock);
    memcpy(&g_matches_drawn, &g_overlay.matches, sizeof(g_matches_drawn));
    spin_unlock(&g_overlay.text_lock);

    const overlay_matches_t& m = g_matches_drawn;

    if (m.mode == OVERLAY_MATCH_NONE)
        return;

    const float box_x = left - f.pad;
    const float box_w = f.max_x - box_x;
    const float glyph = b.width ? b.width(b.user, CON_WIDTH_SAMPLE) / (float)(sizeof(CON_WIDTH_SAMPLE) - 1) : 0.0f;
    const float column = left + (glyph > 0.0f ? glyph * CON_VALUE_CHARS_IN : CON_VALUE_COLUMN * f.scale);
    float y = f.min_y + f.pad + 2.0f * f.line;

    if (m.mode == OVERLAY_MATCH_TOO_MANY)
    {
        char text[OVERLAY_LABEL_LEN];

        snprintf(text, sizeof(text), CON_TOO_MANY, m.count);
        console_box(b, f, box_x, y - f.pad, box_w, f.line + 2.0f * f.pad, CON_HINT_BOX);
        b.text(b.user, text, left, y + f.line, CON_DVAR_NAME);

        return;
    }

    if (m.mode == OVERLAY_MATCH_COMMAND)
    {
        console_box(b, f, box_x, y - f.pad, box_w, f.line + 2.0f * f.pad, CON_HINT_BOX);
        console_text(b, m.rows[0].name, CON_NAME_CHARS, left, y + f.line, CON_COMMAND_NAME);

        return;
    }

    if (m.mode == OVERLAY_MATCH_LIST)
    {
        const int count = m.count < OVERLAY_MATCHES_MAX ? m.count : OVERLAY_MATCHES_MAX;

        console_box(b, f, box_x, y - f.pad, box_w, (float)count * f.line + 2.0f * f.pad, CON_HINT_BOX);

        for (int i = 0; i < count; ++i)
        {
            char shown[OVERLAY_MATCH_NAME * 3];

            highlight_name(m.rows[i].name, m.stem, m.fuzzy, shown, sizeof(shown));
            console_text(b, shown, CON_NAME_CHARS, left, y + f.line, m.rows[i].command ? CON_COMMAND_NAME : CON_DVAR_NAME);

            if (!m.rows[i].command)
                console_text(b, m.rows[i].value, CON_VALUE_CHARS, column, y + f.line, CON_TEXT);

            y += f.line;
        }

        return;
    }

    const int lines = m.has_latched ? 3 : 2;

    console_box(b, f, box_x, y - f.pad, box_w, (float)lines * f.line + 2.0f * f.pad, CON_HINT_BOX);
    console_text(b, m.rows[0].name, CON_NAME_CHARS, left, y + f.line, CON_DVAR_NAME);
    console_text(b, m.rows[0].value, CON_VALUE_CHARS, column, y + f.line, CON_TEXT);
    y += f.line;

    if (m.has_latched)
    {
        b.text(b.user, CON_LATCHED, left, y + f.line, CON_DIM);
        console_text(b, m.latched, CON_VALUE_CHARS, column, y + f.line, CON_DIM);
        y += f.line;
    }

    b.text(b.user, CON_DEFAULT, left, y + f.line, CON_DIM);
    console_text(b, m.reset, CON_VALUE_CHARS, column, y + f.line, CON_DIM);
    y += 2.0f * f.line;

    if (!m.domain[0])
        return;

    int domain_lines = 1;

    for (const char* p = m.domain; *p; ++p)
        if (*p == '\n')
            ++domain_lines;

    console_box(b, f, box_x, y - f.pad, box_w, (float)domain_lines * f.line + 2.0f * f.pad, CON_HINT_BOX);

    char line[OVERLAY_DOMAIN_LEN];
    const char* at = m.domain;

    while (*at)
    {
        const char* end = strchr(at, '\n');
        const size_t length = end ? (size_t)(end - at) : strlen(at);
        const size_t size = length < sizeof(line) - 1 ? length : sizeof(line) - 1;

        memcpy(line, at, size);
        line[size] = 0;
        b.text(b.user, line, left, y + f.line, CON_COMMAND_NAME);
        y += f.line;

        if (!end)
            break;

        at = end + 1;
    }
}

void overlay_frame(const overlay_backend_t& backend)
{
    __sync_add_and_fetch(&g_overlay.frames, 1);

    const uint64_t now = now_us();

    measure_fps(now);

    if (!backend.rect || !backend.text || !backend.metrics || (backend.ready && !backend.ready(backend.user)))
        return;

    overlay_metrics_t metrics = {};

    if (!backend.metrics(backend.user, &metrics) || !(metrics.width > 0.0f && metrics.height > 0.0f && metrics.font_height > 0.0f))
        return;

    draw_chat(backend, metrics, now);
    draw_chat_input(backend, metrics, now);
    draw_fps(backend, metrics);
    draw_watermark(backend, metrics);

    console_frame_t frame = {};

    if (!g_overlay.visible || !console_frame(metrics, &frame))
        return;

    if (g_overlay.log_visible)
        draw_output(backend, frame);

    const float left = draw_input(backend, frame, now);

    draw_matches(backend, frame, left);
}

uint32_t overlay_frames()
{
    return g_overlay.frames;
}

void overlay_add_line(const char* text)
{
    overlay_add_line_channel(text, OVERLAY_CHANNEL_DONTFILTER);
}

void overlay_add_line_channel(const char* text, int channel)
{
    if (!text || g_noprint || (channel != OVERLAY_CHANNEL_DONTFILTER && !overlay_channel_visible(channel)))
        return;

    const int columns = g_wrap_chars > 8 ? g_wrap_chars : CON_WRAP_DEFAULT;
    char color = 0;
    const char* at = text;
    bool first = true;

    while (*at)
    {
        char line[LINES_LEN];
        size_t used = 0;
        int shown = 0;

        if (!first)
        {
            while (*at == ' ')
                ++at;

            if (!*at)
                break;

            if (color)
            {
                line[used++] = '^';
                line[used++] = color;
            }
        }

        while (*at && used + 3 < sizeof(line))
        {
            if (at[0] == '^' && at[1] >= '0' && at[1] <= '9')
            {
                color = at[1];
                line[used++] = *at++;
                line[used++] = *at++;
                continue;
            }

            if (shown >= columns)
                break;

            line[used++] = *at++;
            ++shown;
        }

        line[used] = 0;
        lines_add(&g_overlay.log, line, 0);
        first = false;

        if (color == CON_DEFAULT_COLOR)
            color = 0;
    }
}

void overlay_set_channel_visible(int channel, bool visible)
{
    if (channel <= OVERLAY_CHANNEL_DONTFILTER || channel >= OVERLAY_CHANNELS)
        return;

    const uint32_t bit = 1u << channel;

    g_hidden_channels = visible ? (g_hidden_channels & ~bit) : (g_hidden_channels | bit);
}

bool overlay_channel_visible(int channel)
{
    if (channel <= OVERLAY_CHANNEL_DONTFILTER || channel >= OVERLAY_CHANNELS)
        return true;

    return !(g_hidden_channels & (1u << channel));
}

void overlay_set_noprint(bool noprint)
{
    g_noprint = noprint;
}

void overlay_set_console_color(int which, const float* rgba)
{
    if (which < 0 || which >= OVERLAY_COLORS || !rgba)
        return;

    for (int i = 0; i < 4; ++i)
        g_con_colors[which][i] = rgba[i];
}

void overlay_add_chat(const char* text)
{
    lines_add(&g_overlay.chat, text, now_us());
}

void overlay_clear()
{
    lines_clear(&g_overlay.log);
    g_overlay.scroll = 0;
}

void overlay_scroll(int lines)
{
    const int64_t room = (int64_t)lines_count(&g_overlay.log) - g_overlay.visible_lines;
    int64_t next = (int64_t)g_overlay.scroll + lines;

    if (room <= 0 || next < 0)
        next = 0;
    else if (next > room)
        next = room;

    g_overlay.scroll = (int)next;
}

void overlay_set_input(const char* text)
{
    if (text)
        store_text(g_overlay.input, sizeof(g_overlay.input), text);
}

void overlay_set_edit(const char* text, int cursor, bool overwrite)
{
    spin_lock(&g_overlay.text_lock);
    str_copy(g_overlay.input, sizeof(g_overlay.input), text ? text : "");
    g_overlay.input_cursor = cursor;
    g_overlay.input_overwrite = overwrite;
    spin_unlock(&g_overlay.text_lock);
}

void overlay_set_matches(const overlay_matches_t* matches)
{
    spin_lock(&g_overlay.text_lock);

    if (matches)
        memcpy(&g_overlay.matches, matches, sizeof(g_overlay.matches));
    else
        g_overlay.matches.mode = OVERLAY_MATCH_NONE;

    spin_unlock(&g_overlay.text_lock);
}

void overlay_set_chat_input(const char* prompt, const char* text, int cursor, bool overwrite)
{
    spin_lock(&g_overlay.text_lock);
    str_copy(g_overlay.chat_prompt, sizeof(g_overlay.chat_prompt), prompt ? prompt : "");
    str_copy(g_overlay.chat_text, sizeof(g_overlay.chat_text), text ? text : "");
    g_overlay.chat_cursor = cursor;
    g_overlay.chat_overwrite = overwrite;
    g_overlay.chat_input = true;
    spin_unlock(&g_overlay.text_lock);
}

void overlay_hide_chat_input()
{
    spin_lock(&g_overlay.text_lock);
    g_overlay.chat_input = false;
    g_overlay.chat_text[0] = 0;
    spin_unlock(&g_overlay.text_lock);
}

void overlay_set_chat_native(bool native)
{
    g_overlay.chat_native = native;
}

void overlay_set_chat_native_input(bool native)
{
    g_overlay.chat_native_input = native;
}

bool overlay_chat_input_state(char* prompt, size_t prompt_size, char* text, size_t text_size, int* cursor, bool* overwrite)
{
    spin_lock(&g_overlay.text_lock);

    const bool active = g_overlay.chat_input;

    str_copy(prompt, prompt_size, g_overlay.chat_prompt);
    str_copy(text, text_size, g_overlay.chat_text);
    *cursor = g_overlay.chat_cursor;
    *overwrite = g_overlay.chat_overwrite;
    spin_unlock(&g_overlay.text_lock);

    return active;
}

void overlay_set_prompt(const char* prompt)
{
    if (prompt)
        store_text(g_overlay.prompt, sizeof(g_overlay.prompt), prompt);
}

void overlay_set_hint(const char* hint)
{
    if (hint)
        store_text(g_overlay.hint, sizeof(g_overlay.hint), hint);
}

void overlay_set_visible(bool visible)
{
    g_overlay.visible = visible;
}

void overlay_set_log_visible(bool visible)
{
    g_overlay.log_visible = visible;
}

void overlay_set_fps_visible(bool visible)
{
    g_overlay.fps_visible = visible;
}

bool overlay_visible()
{
    return g_overlay.visible;
}

bool overlay_log_visible()
{
    return g_overlay.log_visible;
}

bool overlay_fps_visible()
{
    return g_overlay.fps_visible;
}

float overlay_fps()
{
    return g_overlay.fps_value;
}

void overlay_set_clock(overlay_clock_t clock)
{
    g_overlay.clock = clock;
}

void overlay_reset()
{
    memset((void*)&g_overlay, 0, sizeof(g_overlay));
}
