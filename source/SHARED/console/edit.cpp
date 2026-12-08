#include "includes.hpp"
#include <libime.h>

static constexpr uint16_t HID_LETTER_A = 0x04;
static constexpr uint16_t HID_LETTER_Z = 0x1D;
static constexpr uint16_t HID_DIGIT_1 = 0x1E;
static constexpr uint16_t HID_DIGIT_0 = 0x27;
static constexpr uint16_t HID_ENTER = 0x28;
static constexpr uint16_t HID_ESCAPE = 0x29;
static constexpr uint16_t HID_BACKSPACE = 0x2A;
static constexpr uint16_t HID_TAB = 0x2B;
static constexpr uint16_t HID_GRAVE = 0x35;
static constexpr uint16_t HID_F1 = 0x3A;
static constexpr uint16_t HID_F12 = 0x45;
static constexpr uint16_t HID_INSERT = 0x49;
static constexpr uint16_t HID_HOME = 0x4A;
static constexpr uint16_t HID_PAGE_UP = 0x4B;
static constexpr uint16_t HID_DELETE = 0x4C;
static constexpr uint16_t HID_END = 0x4D;
static constexpr uint16_t HID_PAGE_DOWN = 0x4E;
static constexpr uint16_t HID_RIGHT = 0x4F;
static constexpr uint16_t HID_LEFT = 0x50;
static constexpr uint16_t HID_DOWN = 0x51;
static constexpr uint16_t HID_UP = 0x52;
static constexpr uint16_t HID_KP_ENTER = 0x58;
static constexpr uint16_t HID_KP_1 = 0x59;
static constexpr uint16_t HID_KP_0 = 0x62;
static constexpr uint16_t HID_KP_DOT = 0x63;
static constexpr uint16_t HID_MODIFIER_FIRST = 0xE0;
static constexpr uint16_t HID_CODES = 0x100;
static constexpr uint32_t CTRL_KEYS = SCE_IME_KEYCODE_STATE_MODIFIER_L_CTRL | SCE_IME_KEYCODE_STATE_MODIFIER_R_CTRL;
static constexpr uint32_t ALT_KEYS = SCE_IME_KEYCODE_STATE_MODIFIER_L_ALT | SCE_IME_KEYCODE_STATE_MODIFIER_R_ALT;
static constexpr uint32_t SHIFT_KEYS = SCE_IME_KEYCODE_STATE_MODIFIER_L_SHIFT | SCE_IME_KEYCODE_STATE_MODIFIER_R_SHIFT;
static constexpr uint32_t SCREEN_KEYBOARD = SCE_IME_KEYCODE_STATE_FROM_OSK | SCE_IME_KEYCODE_STATE_FROM_OSK_SHORTCUT;
static constexpr uint32_t FIRST_PRINTABLE = 0x20;
static constexpr uint32_t LAST_PRINTABLE = 0x7E;
static constexpr int HISTORY_MAX = 32;
static constexpr int CYCLE_MAX = 64;
static constexpr int VALUE_REFRESH_FRAMES = 30;
static constexpr size_t COMMAND_WORD = 16;
static constexpr char CHAT_LINE_FORMAT[] = "%s \"%s\"";
static constexpr char HIGHLIGHT_ON[] = "^2";
static constexpr char HIGHLIGHT_OFF[] = "^7";
static const char* const DVAR_COMMANDS[] = { "set", "seta", "sets", "reset", "toggle", "togglep" };

struct us_key_t
{
    uint16_t hid;
    char     plain;
    char     shifted;
};

static const us_key_t US_KEYS[] = {
    { 0x2C, ' ', ' ' }, { 0x2D, '-', '_' }, { 0x2E, '=', '+' }, { 0x2F, '[', '{' }, { 0x30, ']', '}' },
    { 0x31, '\\', '|' }, { 0x33, ';', ':' }, { 0x34, '\'', '"' }, { 0x35, '`', '~' }, { 0x36, ',', '<' },
    { 0x37, '.', '>' }, { 0x38, '/', '?' }, { 0x54, '/', '/' }, { 0x55, '*', '*' }, { 0x56, '-', '-' },
    { 0x57, '+', '+' }
};

static const char DIGITS[] = "1234567890";
static const char DIGITS_SHIFTED[] = "!@#$%^&*()";
static const char KEYPAD_DIGITS[] = "1234567890";

struct keypad_move_t
{
    uint16_t hid;
    uint16_t move;
};

static const keypad_move_t KEYPAD_MOVES[] = {
    { 0x59, HID_END }, { 0x5A, HID_DOWN }, { 0x5B, HID_PAGE_DOWN }, { 0x5C, HID_LEFT }, { 0x5E, HID_RIGHT },
    { 0x5F, HID_HOME }, { 0x60, HID_UP }, { 0x61, HID_PAGE_UP }, { 0x62, HID_INSERT }, { 0x63, HID_DELETE }
};

struct line_t
{
    char text[OVERLAY_INPUT_LEN];
    int  length;
    int  cursor;
    int  limit;
    bool overwrite;
};

struct token_t
{
    int  start;
    int  end;
    bool dvars_only;
    char text[CONSOLE_INSPECT_NAME];
};

struct match_pass_t
{
    const char*        text;
    size_t             length;
    bool               substring;
    bool               dvars_only;
    int                count;
    bool               exact;
    bool               exact_command;
    bool               first_command;
    char               exact_name[CONSOLE_INSPECT_NAME];
    char               first_name[CONSOLE_INSPECT_NAME];
    char               shared[CONSOLE_INSPECT_NAME];
    overlay_matches_t* rows;
    int                names_used;
    char               names[CYCLE_MAX][CONSOLE_INSPECT_NAME];
    bool               commands[CYCLE_MAX];
};

static line_t g_line = { {}, 0, 0, (int)OVERLAY_INPUT_LEN - 1, false };
static line_t g_chat_line = { {}, 0, 0, (int)EDIT_CHAT_MAX, false };
static char g_history[HISTORY_MAX][OVERLAY_INPUT_LEN];
static int g_history_count = 0;
static int g_history_at = -1;
static char g_draft[OVERLAY_INPUT_LEN];
static char g_cycle[CYCLE_MAX][CONSOLE_INSPECT_NAME];
static int g_cycle_count = 0;
static int g_cycle_at = -1;
static int g_cycle_start = 0;
static char g_cycle_stem[CONSOLE_INSPECT_NAME];
static bool g_cycling = false;
static bool g_chat = false;
static bool g_text_field = false;
static volatile int g_text_result = EDIT_TEXT_NONE;
static char g_text_out[OVERLAY_INPUT_LEN];
static char g_chat_command[COMMAND_WORD];
static char g_chat_prompt[OVERLAY_LABEL_LEN];
static int g_chat_player = 0;
static bool g_consumed[HID_CODES];
static bool g_dirty = true;
static bool g_was_visible = false;
static bool g_matches_shown = false;
static int g_refresh = 0;
static volatile int g_mail_lock = 0;
static bool g_mail_waiting = false;
static char g_mail[OVERLAY_INPUT_LEN];
static char g_published[OVERLAY_INPUT_LEN];
static match_pass_t g_pass;
static overlay_matches_t g_matches;

static bool has(uint32_t status, uint32_t mask)
{
    return (status & mask) != 0;
}

static char fold(char c)
{
    return c >= 'A' && c <= 'Z' ? (char)(c - 'A' + 'a') : c;
}

static char us_char(uint16_t hid, uint32_t status)
{
    const bool shift = has(status, SHIFT_KEYS);

    if (hid >= HID_LETTER_A && hid <= HID_LETTER_Z)
    {
        const char letter = (char)('a' + (hid - HID_LETTER_A));

        return shift != has(status, SCE_IME_KEYCODE_STATE_LED_CAPS_LOCK) ? (char)(letter - 'a' + 'A') : letter;
    }

    if (hid >= HID_DIGIT_1 && hid <= HID_DIGIT_0)
        return shift ? DIGITS_SHIFTED[hid - HID_DIGIT_1] : DIGITS[hid - HID_DIGIT_1];

    if (hid >= HID_KP_1 && hid <= HID_KP_0)
        return has(status, SCE_IME_KEYCODE_STATE_LED_NUM_LOCK) ? KEYPAD_DIGITS[hid - HID_KP_1] : 0;

    if (hid == HID_KP_DOT)
        return has(status, SCE_IME_KEYCODE_STATE_LED_NUM_LOCK) ? '.' : 0;

    for (const us_key_t& key : US_KEYS)
        if (key.hid == hid)
            return shift ? key.shifted : key.plain;

    return 0;
}

static char typed_char(uint16_t hid, uint32_t character, uint32_t status)
{
    if (has(status, CTRL_KEYS) && !has(status, ALT_KEYS))
        return 0;

    if (has(status, SCE_IME_KEYCODE_STATE_CHARACTER_VALID))
        return character >= FIRST_PRINTABLE && character <= LAST_PRINTABLE ? (char)character : 0;

    return us_char(hid, status);
}

static uint16_t keypad_move(uint16_t hid, uint32_t status)
{
    if (has(status, SCE_IME_KEYCODE_STATE_LED_NUM_LOCK))
        return hid;

    for (const keypad_move_t& entry : KEYPAD_MOVES)
        if (entry.hid == hid)
            return entry.move;

    return hid;
}

static void line_set(line_t& line, const char* text)
{
    str_copy(line.text, (size_t)line.limit + 1 < sizeof(line.text) ? (size_t)line.limit + 1 : sizeof(line.text), text ? text : "");
    line.length = (int)strlen(line.text);
    line.cursor = line.length;
}

static void line_clear(line_t& line)
{
    line.text[0] = 0;
    line.length = 0;
    line.cursor = 0;
}

static bool line_insert(line_t& line, char c)
{
    if (line.overwrite && line.cursor < line.length)
    {
        line.text[line.cursor++] = c;
        return true;
    }

    if (line.length >= line.limit)
        return false;

    memmove(line.text + line.cursor + 1, line.text + line.cursor, (size_t)(line.length - line.cursor) + 1);
    line.text[line.cursor] = c;
    ++line.cursor;
    ++line.length;

    return true;
}

static void line_erase(line_t& line, int from, int to)
{
    if (from < 0)
        from = 0;

    if (to > line.length)
        to = line.length;

    if (to <= from)
        return;

    memmove(line.text + from, line.text + to, (size_t)(line.length - to) + 1);
    line.length -= to - from;
    line.cursor = from;
}

static void line_replace(line_t& line, int from, int to, const char* text)
{
    const bool overwrite = line.overwrite;

    line.overwrite = false;
    line_erase(line, from, to);

    for (const char* p = text; *p; ++p)
        if (!line_insert(line, *p))
            break;

    line.overwrite = overwrite;
}

static int word_left(const line_t& line)
{
    int at = line.cursor;

    while (at > 0 && line.text[at - 1] == ' ')
        --at;

    while (at > 0 && line.text[at - 1] != ' ')
        --at;

    return at;
}

static int word_right(const line_t& line)
{
    int at = line.cursor;

    while (at < line.length && line.text[at] != ' ')
        ++at;

    while (at < line.length && line.text[at] == ' ')
        ++at;

    return at;
}

static bool line_edit(line_t& line, uint16_t hid, bool ctrl)
{
    switch (hid)
    {
    case HID_BACKSPACE:
        line_erase(line, ctrl ? word_left(line) : line.cursor - 1, line.cursor);
        return true;
    case HID_DELETE:
        line_erase(line, line.cursor, ctrl ? word_right(line) : line.cursor + 1);
        return true;
    case HID_LEFT:
        line.cursor = ctrl ? word_left(line) : line.cursor > 0 ? line.cursor - 1 : 0;
        return true;
    case HID_RIGHT:
        line.cursor = ctrl ? word_right(line) : line.cursor < line.length ? line.cursor + 1 : line.length;
        return true;
    case HID_HOME:
        line.cursor = 0;
        return true;
    case HID_END:
        line.cursor = line.length;
        return true;
    case HID_INSERT:
        line.overwrite = !line.overwrite;
        return true;
    default:
        return false;
    }
}

static const char* find_nocase(const char* text, const char* word)
{
    const size_t length = strlen(word);

    if (!length)
        return nullptr;

    for (const char* at = text; *at; ++at)
        if (!strncasecmp(at, word, length))
            return at;

    return nullptr;
}

static void publish_console()
{
    char shown[OVERLAY_INPUT_LEN + sizeof(HIGHLIGHT_ON) + sizeof(HIGHLIGHT_OFF)];
    int cursor = g_line.cursor;

    str_copy(shown, sizeof(shown), g_line.text);

    if (g_cycling && g_cycle_at >= 0 && g_cycle_at < g_cycle_count)
    {
        const char* const choice = g_cycle[g_cycle_at];
        const char* const found = find_nocase(choice, g_cycle_stem);

        if (found)
        {
            const int stem = (int)strlen(g_cycle_stem);
            const int at = g_cycle_start + (int)(found - choice);

            if (at + stem <= g_line.length)
            {
                snprintf(shown, sizeof(shown), "%.*s%s%.*s%s%s", at, g_line.text, HIGHLIGHT_ON, stem, g_line.text + at, HIGHLIGHT_OFF, g_line.text + at + stem);

                if (cursor > at)
                    cursor += (int)(sizeof(HIGHLIGHT_ON) - 1);

                if (cursor > at + stem + (int)(sizeof(HIGHLIGHT_ON) - 1))
                    cursor += (int)(sizeof(HIGHLIGHT_OFF) - 1);
            }
        }
    }

    overlay_set_edit(shown, cursor, g_line.overwrite);

    spin_lock(&g_mail_lock);
    str_copy(g_published, sizeof(g_published), g_line.text);
    spin_unlock(&g_mail_lock);

    g_dirty = true;
}

static volatile bool g_text_dirty = false;

static void publish_chat()
{
    if (g_text_field)
    {
        g_text_dirty = true;
        return;
    }

    overlay_set_chat_input(g_chat_prompt, g_chat_line.text, g_chat_line.cursor, g_chat_line.overwrite);
}

static bool dvar_command(const char* word)
{
    for (const char* verb : DVAR_COMMANDS)
        if (str_equals_nocase(word, verb))
            return true;

    return false;
}

static bool next_word(const line_t& line, int* at, int* start, int* end)
{
    int p = *at;

    while (p < line.length && line.text[p] == ' ')
        ++p;

    if (p >= line.length)
        return false;

    *start = p;

    while (p < line.length && line.text[p] != ' ')
        ++p;

    *end = p;
    *at = p;

    return true;
}

static bool find_token(const line_t& line, token_t* out)
{
    int at = 0;
    int start = 0;
    int end = 0;

    if (!next_word(line, &at, &start, &end))
        return false;

    if (line.text[start] == '/' || line.text[start] == '\\')
        ++start;

    char first[CONSOLE_INSPECT_NAME];
    const int first_length = end - start < (int)sizeof(first) - 1 ? end - start : (int)sizeof(first) - 1;

    memcpy(first, line.text + start, (size_t)(first_length > 0 ? first_length : 0));
    first[first_length > 0 ? first_length : 0] = 0;

    int second_start = 0;
    int second_end = 0;

    out->dvars_only = false;

    if (dvar_command(first) && next_word(line, &at, &second_start, &second_end))
    {
        out->dvars_only = true;
        start = second_start;
        end = second_end;
    }

    const int length = end - start < (int)sizeof(out->text) - 1 ? end - start : (int)sizeof(out->text) - 1;

    if (length <= 0)
        return false;

    memcpy(out->text, line.text + start, (size_t)length);
    out->text[length] = 0;
    out->start = start;
    out->end = end;

    return true;
}

static bool space_after_command(const line_t& line)
{
    int at = 0;

    while (at < line.length && line.text[at] == ' ')
        ++at;

    for (; at < line.length; ++at)
        if (line.text[at] == ' ')
            return true;

    return false;
}

static bool g_prefix_only = true;

void edit_set_prefix_only(bool prefix_only)
{
    g_prefix_only = prefix_only;
}

static bool fuzzy_match(const char* name, const char* text, size_t length)
{
    size_t matched = 0;

    for (const char* p = name; *p && matched < length; ++p)
        if (fold(*p) == fold(text[matched]))
            ++matched;

    return matched == length;
}

static bool pc_match(const char* name, const char* text, size_t length, bool substring)
{
    if (!g_prefix_only)
        return fuzzy_match(name, text, length);

    if (!substring)
        return !strncasecmp(name, text, length);

    size_t matched = 0;
    char want = fold(text[0]);

    for (const char* p = name; *p; ++p)
    {
        if (fold(*p) == want)
        {
            if (++matched == length)
                return true;

            want = fold(text[matched]);
        }
        else if (matched)
        {
            matched = 0;
            want = fold(text[0]);
        }
    }

    return false;
}

static void shrink_shared(char* shared, const char* name)
{
    size_t same = 0;

    while (shared[same] && name[same] && fold(shared[same]) == fold(name[same]))
        ++same;

    shared[same] = 0;
}

static void pass_entry(const char* name, bool command, void* user)
{
    match_pass_t* const pass = (match_pass_t*)user;

    if ((command && pass->dvars_only) || !pc_match(name, pass->text, pass->length, pass->substring))
        return;

    if (!name[pass->length] && !pass->exact)
    {
        pass->exact = true;
        pass->exact_command = command;
        str_copy(pass->exact_name, sizeof(pass->exact_name), name);
    }

    if (!pass->count)
    {
        pass->first_command = command;
        str_copy(pass->first_name, sizeof(pass->first_name), name);
        str_copy(pass->shared, sizeof(pass->shared), name);
    }
    else
    {
        shrink_shared(pass->shared, name);
    }

    if (pass->rows && pass->count < OVERLAY_MATCHES_MAX)
    {
        overlay_match_t& row = pass->rows->rows[pass->count];

        str_copy(row.name, sizeof(row.name), name);
        row.value[0] = 0;
        row.command = command;
    }

    if (pass->names_used < CYCLE_MAX)
    {
        str_copy(pass->names[pass->names_used], sizeof(pass->names[pass->names_used]), name);
        pass->commands[pass->names_used] = command;
        ++pass->names_used;
    }

    ++pass->count;
}

static void count_pass(match_pass_t* pass, bool substring)
{
    pass->substring = substring;
    pass->count = 0;
    pass->exact = false;
    pass->names_used = 0;
    pass->shared[0] = 0;
    console_enumerate(pass_entry, pass);
}

static bool listed_before(bool command_a, const char* name_a, bool command_b, const char* name_b)
{
    if (command_a != command_b)
        return !command_a;

    return !command_a && strcasecmp(name_a, name_b) < 0;
}

static void order_pass(match_pass_t* pass)
{
    for (int i = 1; i < pass->names_used; ++i)
        for (int j = i; j > 0 && listed_before(pass->commands[j], pass->names[j], pass->commands[j - 1], pass->names[j - 1]); --j)
        {
            char name[CONSOLE_INSPECT_NAME];
            const bool command = pass->commands[j];

            str_copy(name, sizeof(name), pass->names[j]);
            str_copy(pass->names[j], sizeof(pass->names[j]), pass->names[j - 1]);
            str_copy(pass->names[j - 1], sizeof(pass->names[j - 1]), name);
            pass->commands[j] = pass->commands[j - 1];
            pass->commands[j - 1] = command;
        }

    if (!pass->rows)
        return;

    const int count = pass->count < OVERLAY_MATCHES_MAX ? pass->count : OVERLAY_MATCHES_MAX;
    overlay_match_t* const rows = pass->rows->rows;

    for (int i = 1; i < count; ++i)
        for (int j = i; j > 0 && listed_before(rows[j].command, rows[j].name, rows[j - 1].command, rows[j - 1].name); --j)
        {
            const overlay_match_t row = rows[j];

            rows[j] = rows[j - 1];
            rows[j - 1] = row;
        }
}

static void find_matches(match_pass_t* pass, const token_t& token, overlay_matches_t* rows)
{
    pass->text = token.text;
    pass->length = strlen(token.text);
    pass->dvars_only = token.dvars_only;
    pass->rows = rows;

    count_pass(pass, true);

    if (pass->count > OVERLAY_MATCHES_MAX)
    {
        count_pass(pass, false);

        if (!pass->count)
            count_pass(pass, true);
    }

    order_pass(pass);
}

static void value_of(const char* name, char* out, size_t size)
{
    char value[CONSOLE_INSPECT_VALUE];

    if (console_inspect(name, value, sizeof(value)))
        str_copy(out, size, value);
    else
        out[0] = 0;
}

static void hide_matches()
{
    if (!g_matches_shown)
        return;

    overlay_set_matches(nullptr);
    g_matches_shown = false;
}

static constexpr char ENUM_HEADER[] = "Domain is one of the following:";
static constexpr int ENUM_SHOWN_MAX = 16;

static bool typed_value(char* out, size_t size)
{
    int at = 0;

    while (at < g_line.length && g_line.text[at] == ' ')
        ++at;

    while (at < g_line.length && g_line.text[at] != ' ')
        ++at;

    while (at < g_line.length && g_line.text[at] == ' ')
        ++at;

    if (at >= g_line.length)
        return false;

    str_copy(out, size, g_line.text + at);

    return out[0] != 0;
}

static void filter_enum(char* domain, size_t size)
{
    char typed[CONSOLE_INSPECT_VALUE];

    if (strncmp(domain, ENUM_HEADER, sizeof(ENUM_HEADER) - 1) || !typed_value(typed, sizeof(typed)))
        return;

    char kept[ENUM_SHOWN_MAX][CONSOLE_INSPECT_NAME];
    int count = 0;
    char copy[CONSOLE_DOMAIN_MAX];

    str_copy(copy, sizeof(copy), domain);

    for (char* line = strchr(copy, '\n'); line && count < ENUM_SHOWN_MAX;)
    {
        *line++ = 0;
        char* const next = strchr(line, '\n');

        if (next)
            *next = 0;

        const char* const colon = strchr(line, ':');
        const char* const value = colon ? colon + 2 : line;

        if (find_nocase(value, typed))
            str_copy(kept[count++], sizeof(kept[0]), line);

        if (next)
            *next = '\n';

        line = next;
    }

    for (int i = 1; i < count; ++i)
        for (int j = i; j > 0 && strcasecmp(strchr(kept[j], ':') ? strchr(kept[j], ':') : kept[j], strchr(kept[j - 1], ':') ? strchr(kept[j - 1], ':') : kept[j - 1]) < 0; --j)
        {
            char swap[CONSOLE_INSPECT_NAME];

            str_copy(swap, sizeof(swap), kept[j]);
            str_copy(kept[j], sizeof(kept[j]), kept[j - 1]);
            str_copy(kept[j - 1], sizeof(kept[j - 1]), swap);
        }

    size_t used = (size_t)snprintf(domain, size, "%s", ENUM_HEADER);

    for (int i = 0; i < count && used < size; ++i)
    {
        const int wrote = snprintf(domain + used, size - used, "\n%s", kept[i]);

        if (wrote <= 0)
            break;

        used += (size_t)wrote;
    }
}

static void show_detail(const char* name, bool command)
{
    memset(&g_matches, 0, sizeof(g_matches));
    str_copy(g_matches.rows[0].name, sizeof(g_matches.rows[0].name), name);
    g_matches.rows[0].command = command;
    g_matches.count = 1;

    console_detail_t detail;

    if (command || !console_describe(name, &detail))
    {
        g_matches.mode = command ? OVERLAY_MATCH_COMMAND : OVERLAY_MATCH_LIST;

        if (!command)
            value_of(name, g_matches.rows[0].value, sizeof(g_matches.rows[0].value));

        return;
    }

    g_matches.mode = OVERLAY_MATCH_DVAR;
    filter_enum(detail.domain, sizeof(detail.domain));
    str_copy(g_matches.rows[0].value, sizeof(g_matches.rows[0].value), detail.value);
    str_copy(g_matches.latched, sizeof(g_matches.latched), detail.latched);
    str_copy(g_matches.reset, sizeof(g_matches.reset), detail.reset);
    str_copy(g_matches.domain, sizeof(g_matches.domain), detail.domain);
    g_matches.has_latched = detail.has_latched;
}

static void show_matches()
{
    token_t token;

    if (!find_token(g_line, &token))
    {
        hide_matches();
        return;
    }

    memset(&g_matches, 0, sizeof(g_matches));
    find_matches(&g_pass, token, &g_matches);
    str_copy(g_matches.stem, sizeof(g_matches.stem), token.text);
    g_matches.fuzzy = !g_prefix_only;

    if (!g_pass.count)
    {
        hide_matches();
        return;
    }

    if (g_pass.count > OVERLAY_MATCHES_MAX)
    {
        memset(&g_matches, 0, sizeof(g_matches));
        g_matches.mode = OVERLAY_MATCH_TOO_MANY;
        g_matches.count = g_pass.count;
    }
    else if (g_pass.count == 1 || (g_pass.exact && space_after_command(g_line)))
    {
        if (g_pass.exact)
            show_detail(g_pass.exact_name, g_pass.exact_command);
        else
            show_detail(g_pass.first_name, g_pass.first_command);
    }
    else
    {
        g_matches.mode = OVERLAY_MATCH_LIST;
        g_matches.count = g_pass.count;

        for (int i = 0; i < g_pass.count; ++i)
            if (!g_matches.rows[i].command)
                value_of(g_matches.rows[i].name, g_matches.rows[i].value, sizeof(g_matches.rows[i].value));
    }

    overlay_set_matches(&g_matches);
    g_matches_shown = true;
}

static void stop_cycling()
{
    g_cycling = false;
    g_cycle_count = 0;
    g_cycle_at = -1;
}

static void changed()
{
    stop_cycling();
    publish_console();
}

static void finish_word(const char* name, int start, int end)
{
    line_replace(g_line, start, end, name);

    if (g_line.cursor < g_line.length && g_line.text[g_line.cursor] == ' ')
        ++g_line.cursor;
    else
        line_insert(g_line, ' ');
}

static void print_match(const char* name, bool command, void* user)
{
    match_pass_t* const pass = (match_pass_t*)user;

    if ((command && pass->dvars_only) || !pc_match(name, pass->text, pass->length, pass->substring))
        return;

    char line[LINES_LEN];

    snprintf(line, sizeof(line), "    %s", name);
    printf("[con] %s\n", line);
    overlay_add_line(line);
}

static void complete(bool backwards)
{
    if (g_cycling && g_cycle_count > 0)
    {
        g_cycle_at = (g_cycle_at + (backwards ? g_cycle_count - 1 : 1)) % g_cycle_count;

        int end = g_cycle_start;

        while (end < g_line.length && g_line.text[end] != ' ')
            ++end;

        line_replace(g_line, g_cycle_start, end, g_cycle[g_cycle_at]);
        publish_console();

        return;
    }

    token_t token;

    if (!find_token(g_line, &token) || g_line.cursor < token.start || g_line.cursor > token.end)
        return;

    find_matches(&g_pass, token, nullptr);

    if (!g_pass.count)
        return;

    if (g_pass.count == 1)
    {
        finish_word(g_pass.first_name, token.start, token.end);
        changed();

        return;
    }

    const size_t typed = strlen(token.text);

    if (strlen(g_pass.shared) > typed && !strncasecmp(g_pass.shared, token.text, typed))
    {
        line_replace(g_line, token.start, token.end, g_pass.shared);
        changed();

        return;
    }

    if (g_pass.count >= OVERLAY_MATCHES_MAX)
    {
        char echo[LINES_LEN];

        snprintf(echo, sizeof(echo), "]%s", g_line.text);
        printf("[con] %s\n", echo);
        overlay_add_line(echo);
        console_enumerate(print_match, &g_pass);

        return;
    }

    g_cycle_count = g_pass.names_used;
    g_cycle_at = backwards ? g_cycle_count - 1 : 0;
    g_cycle_start = token.start;
    g_cycling = true;
    str_copy(g_cycle_stem, sizeof(g_cycle_stem), token.text);

    for (int i = 0; i < g_cycle_count; ++i)
        str_copy(g_cycle[i], sizeof(g_cycle[i]), g_pass.names[i]);

    line_replace(g_line, token.start, token.end, g_cycle[g_cycle_at]);
    publish_console();
}

static void history_add(const char* text)
{
    if (!text[0])
        return;

    if (g_history_count == HISTORY_MAX)
    {
        memmove(g_history[0], g_history[1], sizeof(g_history[0]) * (HISTORY_MAX - 1));
        --g_history_count;
    }

    str_copy(g_history[g_history_count++], sizeof(g_history[0]), text);
}

static void history_step(int direction);

bool edit_cancel_selection()
{
    if (!g_cycling || g_cycle_count <= 0)
        return false;

    int end = g_cycle_start;

    while (end < g_line.length && g_line.text[end] != ' ')
        ++end;

    line_replace(g_line, g_cycle_start, end, g_cycle_stem);
    changed();

    return true;
}

void edit_history_browse(int direction)
{
    history_step(direction);
}

void edit_history_clear()
{
    g_history_count = 0;
    g_history_at = -1;
}

static void history_step(int direction)
{
    if (!g_history_count)
        return;

    if (direction < 0)
    {
        if (g_history_at < 0)
        {
            str_copy(g_draft, sizeof(g_draft), g_line.text);
            g_history_at = g_history_count - 1;
        }
        else if (g_history_at > 0)
        {
            --g_history_at;
        }

        line_set(g_line, g_history[g_history_at]);
    }
    else
    {
        if (g_history_at < 0)
            return;

        if (g_history_at < g_history_count - 1)
        {
            ++g_history_at;
            line_set(g_line, g_history[g_history_at]);
        }
        else
        {
            g_history_at = -1;
            line_set(g_line, g_draft);
        }
    }

    changed();
}

static void submit_console()
{
    if (g_cycling && g_cycle_count > 0)
    {
        int end = g_cycle_start;

        while (end < g_line.length && g_line.text[end] != ' ')
            ++end;

        finish_word(g_cycle[g_cycle_at], g_cycle_start, end);
        changed();

        return;
    }

    if (!g_line.length)
        return;

    history_add(g_line.text);
    console_push(g_line.text);
    line_clear(g_line);
    g_history_at = -1;
    changed();
}

static bool ctrl_key(uint16_t hid)
{
    switch (hid)
    {
    case HID_LETTER_A:
        g_line.cursor = 0;
        break;
    case HID_LETTER_A + ('e' - 'a'):
        g_line.cursor = g_line.length;
        break;
    case HID_LETTER_A + ('c' - 'a'):
        line_clear(g_line);
        break;
    case HID_LETTER_A + ('h' - 'a'):
        line_erase(g_line, g_line.cursor - 1, g_line.cursor);
        break;
    case HID_LETTER_A + ('l' - 'a'):
        console_push("clear");
        return true;
    case HID_LETTER_A + ('p' - 'a'):
        history_step(-1);
        return true;
    case HID_LETTER_A + ('n' - 'a'):
        history_step(1);
        return true;
    case HID_UP:
        complete(true);
        return true;
    case HID_DOWN:
        complete(false);
        return true;
    default:
        return false;
    }

    changed();

    return true;
}

static bool console_key(uint16_t hid, uint32_t character, uint32_t status)
{
    if (hid >= HID_MODIFIER_FIRST || hid == HID_GRAVE || hid == HID_ESCAPE || (hid >= HID_F1 && hid <= HID_F12))
        return false;

    hid = keypad_move(hid, status);

    if (hid == HID_PAGE_UP || hid == HID_PAGE_DOWN)
        return false;

    if (has(status, CTRL_KEYS) && !has(status, ALT_KEYS) && ctrl_key(hid))
        return true;

    switch (hid)
    {
    case HID_ENTER:
    case HID_KP_ENTER:
        submit_console();
        return true;
    case HID_TAB:
        complete(has(status, SHIFT_KEYS));
        return true;
    case HID_UP:
        history_step(-1);
        return true;
    case HID_DOWN:
        history_step(1);
        return true;
    case HID_DELETE:
        if (edit_cancel_selection())
            return true;
        break;
    default:
        break;
    }

    if (line_edit(g_line, hid, has(status, CTRL_KEYS)))
    {
        changed();
        return true;
    }

    const char c = typed_char(hid, character, status);

    if (c && line_insert(g_line, c))
        changed();

    return true;
}

static void finish_text(int result)
{
    if (result == EDIT_TEXT_SUBMITTED)
        str_copy(g_text_out, sizeof(g_text_out), g_chat_line.text);
    else
        g_text_out[0] = 0;

    __sync_synchronize();
    g_text_result = result;
    g_text_field = false;
    g_chat = false;
    g_text_dirty = false;
    line_clear(g_chat_line);
    g_chat_line.limit = (int)EDIT_CHAT_MAX;
}

static void submit_chat()
{
    if (g_text_field)
    {
        finish_text(EDIT_TEXT_SUBMITTED);
        return;
    }

    char text[EDIT_CHAT_MAX + 1];
    size_t used = 0;

    for (const char* p = g_chat_line.text; *p && used + 1 < sizeof(text); ++p)
        if (*p != '"')
            text[used++] = *p;

    while (used && text[used - 1] == ' ')
        --used;

    text[used] = 0;

    const char* start = text;

    while (*start == ' ')
        ++start;

    if (*start)
    {
        char line[EDIT_CHAT_MAX + COMMAND_WORD + 8];

        snprintf(line, sizeof(line), CHAT_LINE_FORMAT, g_chat_command, start);
        console_push_player(line, g_chat_player);
    }

    edit_chat_close();
}

static bool chat_key(uint16_t hid, uint32_t character, uint32_t status)
{
    if (hid >= HID_MODIFIER_FIRST)
        return false;

    if (hid == HID_GRAVE && !g_text_field)
    {
        edit_chat_close();
        return false;
    }

    hid = keypad_move(hid, status);

    switch (hid)
    {
    case HID_ESCAPE:
        if (g_text_field)
            return false;

        edit_chat_close();
        return true;
    case HID_ENTER:
    case HID_KP_ENTER:
        if (g_text_field)
            return false;

        submit_chat();
        return true;
    default:
        break;
    }

    if (line_edit(g_chat_line, hid, has(status, CTRL_KEYS)))
    {
        publish_chat();
        return true;
    }

    const char c = typed_char(hid, character, status);

    if (c && line_insert(g_chat_line, c))
        publish_chat();

    return true;
}

bool edit_key(uint16_t hid, uint32_t character, uint32_t status, bool down, bool repeat)
{
    if (hid >= HID_CODES || has(status, SCREEN_KEYBOARD))
        return false;

    if (!down)
    {
        const bool consumed = g_consumed[hid];

        g_consumed[hid] = false;

        return consumed;
    }

    if (repeat && !g_consumed[hid])
        return false;

    bool handled = repeat;

    if (overlay_visible())
        handled = console_key(hid, character, status);
    else if (g_chat)
        handled = chat_key(hid, character, status);

    if (!repeat)
        g_consumed[hid] = handled;

    return handled;
}

void edit_chat_open(const char* command, const char* prompt, int player)
{
    str_copy(g_chat_command, sizeof(g_chat_command), command ? command : "say");
    str_copy(g_chat_prompt, sizeof(g_chat_prompt), prompt ? prompt : "");
    g_chat_player = player;
    line_clear(g_chat_line);
    g_chat = true;
    publish_chat();
}

void edit_text_open(const char* prompt, const char* initial, int limit, int player)
{
    str_copy(g_chat_prompt, sizeof(g_chat_prompt), prompt ? prompt : "");
    g_chat_player = player;
    line_clear(g_chat_line);
    g_chat_line.limit = limit > 0 && limit < (int)OVERLAY_INPUT_LEN ? limit : (int)OVERLAY_INPUT_LEN - 1;
    line_set(g_chat_line, initial ? initial : "");
    g_text_result = EDIT_TEXT_NONE;
    g_text_field = true;
    g_chat = true;
    g_text_dirty = true;
}

int edit_text_take(char* out, size_t size)
{
    const int result = g_text_result;

    if (result == EDIT_TEXT_NONE)
        return EDIT_TEXT_NONE;

    __sync_synchronize();
    str_copy(out, size, g_text_out);
    g_text_result = EDIT_TEXT_NONE;
    return result;
}

bool edit_text_active()
{
    return g_text_field;
}

bool edit_text_changed(char* out, size_t size, int* cursor, bool* overwrite)
{
    if (!g_text_field || !g_text_dirty)
        return false;

    g_text_dirty = false;
    str_copy(out, size, g_chat_line.text);
    *cursor = g_chat_line.cursor;
    *overwrite = g_chat_line.overwrite;
    return true;
}

void edit_text_finish(bool submitted)
{
    if (g_text_field)
        finish_text(submitted ? EDIT_TEXT_SUBMITTED : EDIT_TEXT_CANCELLED);
}

void edit_chat_close()
{
    if (g_text_field)
    {
        finish_text(EDIT_TEXT_CANCELLED);
        return;
    }

    g_chat = false;
    line_clear(g_chat_line);
    overlay_hide_chat_input();
}

bool edit_chat_active()
{
    return g_chat;
}

int edit_chat_player()
{
    return g_chat ? g_chat_player : -1;
}

void edit_console_text(char* out, size_t size)
{
    spin_lock(&g_mail_lock);
    str_copy(out, size, g_published);
    spin_unlock(&g_mail_lock);
}

void edit_console_submit(const char* text)
{
    spin_lock(&g_mail_lock);
    str_copy(g_mail, sizeof(g_mail), text ? text : "");
    g_mail_waiting = true;
    spin_unlock(&g_mail_lock);
}

void edit_keyboard_lost()
{
    memset(g_consumed, 0, sizeof(g_consumed));
    line_clear(g_line);
    g_history_at = -1;
    changed();
    hide_matches();

    if (g_chat)
        edit_chat_close();
}

void edit_frame()
{
    if (g_mail_waiting)
    {
        char typed[OVERLAY_INPUT_LEN];

        spin_lock(&g_mail_lock);
        str_copy(typed, sizeof(typed), g_mail);
        g_mail_waiting = false;
        spin_unlock(&g_mail_lock);

        line_set(g_line, typed);
        submit_console();
    }

    const bool visible = overlay_visible();

    if (visible != g_was_visible)
    {
        g_was_visible = visible;
        stop_cycling();

        if (visible)
            publish_console();
    }

    if (!visible)
    {
        hide_matches();
        return;
    }

    if (!g_dirty && ++g_refresh < VALUE_REFRESH_FRAMES)
        return;

    g_refresh = 0;
    g_dirty = false;
    show_matches();
}
