#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/console/dvars.hpp"
#include "SHARED/ui/draw.hpp"
#include "SHARED/ui/chat.hpp"

static constexpr size_t CHAT_LINE = 256;
static constexpr uint8_t LOCALIZE_START = 0x1E;
static constexpr uint8_t LOCALIZE_END = 0x1F;
static constexpr size_t LOCALIZE_KEY = 64;
static constexpr int CHAT_SLOTS = 8;
static constexpr size_t CHAT_ROW = 160;
static constexpr int WRAP_CHARS = 52;
static constexpr char DEFAULT_COLOR = '7';
static constexpr int TEXT_SHADOWED = 3;
static constexpr size_t SERVER_COMMAND_SIZE = 1024;
static constexpr float VIRTUAL_HEIGHT = 480.0f;
static constexpr float ROW_VIRTUAL = 10.0f;
static constexpr float FADE_MS = 200.0f;
static constexpr float SHADE_TINT = 0.25f;
static constexpr float SHADE_ALPHA = 0.6f;
static constexpr float BAR_PADDING = 24.0f;
static constexpr char TEAM_ONLY_DVAR[] = "cg_teamChatsOnly";
static constexpr char SAY_KEY[] = "EXE_SAY";
static constexpr char SAY_TEAM_KEY[] = "EXE_SAYTEAM";
static constexpr char SAY_FALLBACK[] = "Say";
static constexpr char SAY_TEAM_FALLBACK[] = "Say Team";
static constexpr char TEAM_MARK[] = "Team";
static constexpr uint64_t CARET_BLINK_MS = 250;
static constexpr float CARET_WIDTH = 2.0f;
static constexpr size_t SAY_TEXT_MAX = 512;
static constexpr int COLOR_CODES = 10;
static constexpr int DEFAULT_CHAT_MS = 12000;
static constexpr int DEFAULT_CHAT_ROWS = 4;
static constexpr float DEFAULT_CHAT_X = 5.0f;
static constexpr float DEFAULT_CHAT_Y = 200.0f;
static constexpr uint64_t MICROSECONDS_PER_MS = 1000;

using find_asset_t = uint64_t (*)(uint32_t type, const char* name, int32_t flags);

static volatile int g_lock = 0;
static char g_rows[CHAT_SLOTS][CHAT_ROW];
static uint64_t g_row_time[CHAT_SLOTS];
static int g_row_next = 0;
static int g_row_first = 0;
static void* g_font = nullptr;
static uintptr_t g_time_dvar = 0;
static uintptr_t g_rows_dvar = 0;
static uintptr_t g_position_dvar = 0;

static void draw_say(float x, float top, float scale, float row_height);

static uint64_t now_ms()
{
    return sceKernelGetProcessTime() / MICROSECONDS_PER_MS;
}

static void push_row(const char* text, uint64_t at)
{
    const int slot = g_row_next % CHAT_SLOTS;

    strncpy(g_rows[slot], text, CHAT_ROW - 1);
    g_rows[slot][CHAT_ROW - 1] = 0;
    g_row_time[slot] = at;
    ++g_row_next;

    if (g_row_next - g_row_first > CHAT_SLOTS)
        g_row_first = g_row_next - CHAT_SLOTS;
}

static bool color_code(const char* p)
{
    return p[0] == '^' && p[1] && p[1] != '^' && (uint8_t)(p[1] - '0') <= 11;
}

static void add_rows(const char* line)
{
    const uint64_t at = now_ms();
    char row[CHAT_ROW];
    size_t used = 0;
    size_t space = 0;
    const char* space_source = nullptr;
    char color = DEFAULT_COLOR;
    int visible = 0;

    spin_lock(&g_lock);

    for (const char* p = line; *p;)
    {
        if (visible > WRAP_CHARS)
        {
            const char* resume = p;

            if (space_source)
            {
                used = space;
                resume = space_source + 1;
            }

            row[used] = 0;
            push_row(row, at);

            row[0] = '^';
            row[1] = color;
            used = 2;
            visible = 0;
            space_source = nullptr;
            p = resume;
            continue;
        }

        if (color_code(p))
        {
            color = p[1];

            if (used + 2 < sizeof(row))
            {
                row[used++] = p[0];
                row[used++] = p[1];
            }

            p += 2;
            continue;
        }

        if (*p == ' ')
        {
            space = used;
            space_source = p;
        }

        if (used + 1 < sizeof(row))
            row[used++] = *p;

        ++visible;
        ++p;
    }

    row[used] = 0;
    push_row(row, at);

    spin_unlock(&g_lock);
}

static float dvar_float(uintptr_t dvar, size_t offset, float fallback)
{
    return dvar ? *(const float*)(dvar + IW_DVAR_CURRENT + offset) : fallback;
}

static int dvar_int(uintptr_t dvar, int fallback)
{
    return dvar ? *(const int32_t*)(dvar + IW_DVAR_CURRENT) : fallback;
}

static void line_tint(const char* row, float* rgb)
{
    rgb[0] = rgb[1] = rgb[2] = 1.0f;

    if (!color_code(row) || row[1] - '0' >= COLOR_CODES)
        return;

    const uint32_t packed = *(const uint32_t*)((uintptr_t)get_base_address() + g_iw->colorTable + sizeof(uint32_t) * (size_t)(row[1] - '0'));

    for (int i = 0; i < 3; ++i)
        rgb[i] = (float)((packed >> (8 * i)) & 0xFF) / 255.0f;
}

void iw_chat_draw()
{
    if (!g_font)
    {
        g_font = iw_draw_font(g_iw->chat_font, g_iw->chat_font_size);

        if (!g_font)
            return;
    }

    if (!g_time_dvar)
        g_time_dvar = iw_dvar_find("cg_chatTime");

    if (!g_rows_dvar)
        g_rows_dvar = iw_dvar_find("cg_chatHeight");

    if (!g_position_dvar)
        g_position_dvar = iw_dvar_find("cg_hudChatPosition");

    overlay_set_chat_native_input(true);

    const int life = dvar_int(g_time_dvar, DEFAULT_CHAT_MS);
    int rows = dvar_int(g_rows_dvar, DEFAULT_CHAT_ROWS);

    if (rows <= 0 || life <= 0)
        return;

    if (rows > CHAT_SLOTS)
        rows = CHAT_SLOTS;

    const float sy = IW_SCREEN_HEIGHT / VIRTUAL_HEIGHT;
    const float sx = sy;
    const float x = dvar_float(g_position_dvar, 0, DEFAULT_CHAT_X) * sx;
    const float bottom = dvar_float(g_position_dvar, sizeof(float), DEFAULT_CHAT_Y) * sy;
    const float row_height = ROW_VIRTUAL * sy;
    const uint64_t now = now_ms();

    spin_lock(&g_lock);

    int first = g_row_first;

    if (g_row_next - first > rows)
        first = g_row_next - rows;

    for (int index = g_row_next - 1; index >= first; --index)
    {
        const int slot = index % CHAT_SLOTS;
        const float left = (float)life - (float)(now - g_row_time[slot]);

        if (left <= 0.0f)
        {
            if (index >= g_row_first)
                g_row_first = index + 1;

            break;
        }

        const float fade = left > FADE_MS ? 1.0f : left / FADE_MS;
        const float top = bottom - (float)(g_row_next - index) * row_height;
        float tint[3];

        line_tint(g_rows[slot], tint);

        const float shade[4] = { tint[0] * SHADE_TINT, tint[1] * SHADE_TINT, tint[2] * SHADE_TINT, SHADE_ALPHA * fade };
        const float white[4] = { 1.0f, 1.0f, 1.0f, fade };
        const float width = iw_draw_font_width(g_font, g_rows[slot], row_height);

        iw_draw_rect(0.0f, top, x + width + BAR_PADDING, row_height, shade);
        iw_draw_font_text(g_font, g_rows[slot], x, top + row_height - sy, row_height, white, g_iw->chat_text_style ? g_iw->chat_text_style : TEXT_SHADOWED);
    }

    spin_unlock(&g_lock);

    draw_say(x, bottom, sy, row_height);
}

static const char* localized(const char* key)
{
    const uint64_t header = ((find_asset_t)((uintptr_t)get_base_address() + g_iw->DB_FindXAssetHeader))(g_iw->asset_localize, key, 0);
    const char* const value = header ? *(const char* const*)header : nullptr;

    return value && value[0] ? value : key;
}

static void append(char* line, size_t size, size_t& used, const char* text)
{
    for (; *text && used + 1 < size; ++text)
        line[used++] = (uint8_t)*text < 0x20 ? ' ' : *text;
}

void iw_chat_receive(const char* text)
{
    const char* p = text;

    while (*p == ' ')
        ++p;

    if (*p == '"')
        ++p;

    char line[CHAT_LINE];
    size_t used = 0;

    while (*p && used + 1 < sizeof(line))
    {
        const uint8_t c = (uint8_t)*p;

        if (c == LOCALIZE_START)
        {
            char key[LOCALIZE_KEY];
            size_t length = 0;

            for (++p; *p && (uint8_t)*p != LOCALIZE_END; ++p)
                if (length + 1 < sizeof(key))
                    key[length++] = *p;

            key[length] = 0;

            if (*p)
                ++p;

            if (key[0])
                append(line, sizeof(line), used, localized(key));

            continue;
        }

        if (c >= 0x20)
            line[used++] = (char)c;

        ++p;
    }

    while (used && (line[used - 1] == '"' || line[used - 1] == ' '))
        --used;

    line[used] = 0;

    if (!line[0])
        return;

    const console_reply_t reply;

    log_info("chat", "%s", line);
    add_rows(line);
}

bool iw_chat_wanted(const char* command)
{
    if (!command || !command[0] || (command[1] && command[1] != ' '))
        return false;

    if (command[0] == 'U')
        return true;

    return command[0] == 'T' && !iw_dvar_on(TEAM_ONLY_DVAR, false);
}

static const char* say_label(const char* key, const char* fallback)
{
    const char* const value = localized(key);

    return value == key ? fallback : value;
}

static void draw_say(float x, float top, float scale, float row_height)
{
    char prompt[64];
    char text[SAY_TEXT_MAX];
    int cursor = 0;
    bool overwrite = false;

    if (!overlay_chat_input_state(prompt, sizeof(prompt), text, sizeof(text), &cursor, &overwrite))
        return;

    const bool team = strstr(prompt, TEAM_MARK) != nullptr;
    char label[128];

    snprintf(label, sizeof(label), "%s: ", team ? say_label(SAY_TEAM_KEY, SAY_TEAM_FALLBACK) : say_label(SAY_KEY, SAY_FALLBACK));

    const float baseline = top + row_height - scale;
    const float white[4] = { 1.0f, 1.0f, 1.0f, 1.0f };
    const int style = g_iw->chat_text_style ? g_iw->chat_text_style : TEXT_SHADOWED;
    const float label_width = iw_draw_font_width(g_font, label, row_height);

    iw_draw_font_text(g_font, label, x, baseline, row_height, white, style);

    if (text[0])
        iw_draw_font_text(g_font, text, x + label_width, baseline, row_height, white, style);

    if ((now_ms() / CARET_BLINK_MS) & 1)
        return;

    const int length = (int)strlen(text);

    if (cursor < 0 || cursor > length)
        cursor = length;

    char before[SAY_TEXT_MAX];

    str_copy(before, sizeof(before), text);
    before[cursor] = 0;

    const float at = x + label_width + iw_draw_font_width(g_font, before, row_height);

    iw_draw_rect(at, top, overwrite ? row_height * 0.5f : CARET_WIDTH, row_height, white);
}

using server_command_t = uint64_t (*)(uint32_t local_client);

static void* CG_DeployServerCommand_s = nullptr;

static uint64_t CG_DeployServerCommand_d(uint32_t local_client)
{
    const uintptr_t args = (uintptr_t)get_base_address() + g_iw->cmd_args;
    const char* const command = iw_command_arg(args, 0);

    if (iw_chat_wanted(command))
    {
        const char* const text = iw_command_arg(args, 1);

        if (text && strnlen(text, SERVER_COMMAND_SIZE) < SERVER_COMMAND_SIZE)
            iw_chat_receive(text);
    }

    return ((server_command_t)CG_DeployServerCommand_s)(local_client);
}

bool iw_chat_install()
{
    const bool hooked = HOOK(CG_DeployServerCommand, (uintptr_t)get_base_address() + g_iw->CG_DeployServerCommand);

    if (!hooked)
        log_warning("chat", "server chat is not shown, the server command could not be hooked");

    return hooked;
}
