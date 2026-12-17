#pragma once

inline constexpr int OVERLAY_CHAT_LINES = 6;
inline constexpr uint64_t OVERLAY_CHAT_HOLD_US = 15000000;
inline constexpr uint64_t OVERLAY_CHAT_FADE_US = 500000;
inline constexpr uint64_t OVERLAY_FPS_WINDOW_US = 500000;
inline constexpr float OVERLAY_CHAT_SCREEN = 720.0f;
inline constexpr float OVERLAY_CHAT_TOP = 288.5f;
inline constexpr float OVERLAY_CHAT_LOWERED_BOTTOM = 681.5f;
inline constexpr float OVERLAY_CHAT_ROW = 18.0f;
inline constexpr float OVERLAY_CHAT_WIDTH = 342.0f;
inline constexpr float OVERLAY_CHAT_TEXT = 16.0f;
inline constexpr float OVERLAY_CHAT_INDENT = 2.0f;
inline constexpr float OVERLAY_CHAT_SHADE = 0.4f;
inline constexpr float OVERLAY_CHAT_INPUT_SHADE = 0.6f;
inline constexpr float OVERLAY_FPS_SCREEN = 1080.0f;
inline constexpr float OVERLAY_FPS_GLYPH = 64.0f;
inline constexpr float OVERLAY_FPS_BASELINE = 74.0f;
inline constexpr float OVERLAY_FPS_INSET = 6.0f;
inline constexpr float OVERLAY_WATERMARK_X = 4.0f;
inline constexpr char OVERLAY_WATERMARK[] = "CoD-x v" CODX_VERSION " build " CODX_STR(CODX_BUILD) " " CODX_HASH;
inline constexpr char OVERLAY_VERSION[] = "v" CODX_VERSION;
inline constexpr char OVERLAY_PROMPT[] = "CoD-x: v" CODX_VERSION "> ";
inline constexpr char OVERLAY_BUILD_LINE[] = "v" CODX_VERSION " build " CODX_STR(CODX_BUILD) " " CODX_HASH " orbis";
inline constexpr size_t OVERLAY_INPUT_LEN = 256;
inline constexpr size_t OVERLAY_LABEL_LEN = 96;
inline constexpr int OVERLAY_MATCHES_MAX = 24;
inline constexpr size_t OVERLAY_MATCH_NAME = 65;
inline constexpr size_t OVERLAY_MATCH_VALUE = 41;
inline constexpr size_t OVERLAY_DOMAIN_LEN = 1024;

enum overlay_match_mode_t : int
{
    OVERLAY_MATCH_NONE,
    OVERLAY_MATCH_LIST,
    OVERLAY_MATCH_TOO_MANY,
    OVERLAY_MATCH_DVAR,
    OVERLAY_MATCH_COMMAND
};

struct overlay_match_t
{
    char name[OVERLAY_MATCH_NAME];
    char value[OVERLAY_MATCH_VALUE];
    bool command;
};

struct overlay_matches_t
{
    int             mode;
    int             count;
    overlay_match_t rows[OVERLAY_MATCHES_MAX];
    bool            has_latched;
    char            latched[OVERLAY_MATCH_VALUE];
    char            reset[OVERLAY_MATCH_VALUE];
    char            domain[OVERLAY_DOMAIN_LEN];
    char            stem[OVERLAY_MATCH_NAME];
    bool            fuzzy;
};

struct overlay_metrics_t
{
    float width;
    float height;
    float font_height;
};

struct overlay_backend_t
{
    void* user;
    bool  (*ready)(void* user);
    bool  (*metrics)(void* user, overlay_metrics_t* out);
    void  (*rect)(void* user, float x, float y, float w, float h, const float* color);
    void  (*text)(void* user, const char* text, float x, float baseline, const float* color);
    float (*width)(void* user, const char* text);
    void  (*shade)(void* user, float x, float y, float w, float h, const float* color);
    void  (*sized)(void* user, const char* text, float x, float baseline, float glyph, float max_width, const float* color);
    float (*sized_width)(void* user, const char* text, float glyph);
    bool  (*chat_visible)(void* user);
    bool  (*in_game)(void* user);
    void  (*display)(void* user, const char* text, float x, float baseline, float glyph, const float* color);
    float (*display_width)(void* user, const char* text, float glyph);
    bool  (*chat_lowered)(void* user);
};

using overlay_clock_t = uint64_t (*)();

void overlay_frame(const overlay_backend_t& backend);
uint32_t overlay_frames();

inline constexpr int OVERLAY_CHANNELS = 26;
inline constexpr int OVERLAY_CHANNEL_DONTFILTER = 0;
inline constexpr int OVERLAY_CHANNEL_ERROR = 1;
inline constexpr int OVERLAY_CHANNEL_SCRIPT = 24;
inline constexpr int OVERLAY_COLOR_INPUT = 0;
inline constexpr int OVERLAY_COLOR_HINT = 1;
inline constexpr int OVERLAY_COLOR_OUTPUT = 2;
inline constexpr int OVERLAY_COLOR_BAR = 3;
inline constexpr int OVERLAY_COLOR_SLIDER = 4;
inline constexpr int OVERLAY_COLORS = 5;

void overlay_add_line(const char* text);
void overlay_add_line_channel(const char* text, int channel);
void overlay_set_channel_visible(int channel, bool visible);
bool overlay_channel_visible(int channel);
void overlay_set_noprint(bool noprint);
void overlay_set_console_color(int which, const float* rgba);
void overlay_add_chat(const char* text);
void overlay_clear();
void overlay_scroll(int lines);
void overlay_set_input(const char* text);
void overlay_set_edit(const char* text, int cursor, bool overwrite);
void overlay_set_matches(const overlay_matches_t* matches);
void overlay_set_chat_input(const char* prompt, const char* text, int cursor, bool overwrite);
void overlay_hide_chat_input();
void overlay_set_chat_native(bool native);
void overlay_set_chat_native_input(bool native);
bool overlay_chat_input_state(char* prompt, size_t prompt_size, char* text, size_t text_size, int* cursor, bool* overwrite);
void overlay_set_prompt(const char* prompt);
void overlay_set_hint(const char* hint);

void overlay_set_visible(bool visible);
void overlay_set_log_visible(bool visible);
void overlay_set_fps_visible(bool visible);
bool overlay_visible();
bool overlay_log_visible();
bool overlay_fps_visible();
float overlay_fps();

void overlay_set_clock(overlay_clock_t clock);
void overlay_reset();
