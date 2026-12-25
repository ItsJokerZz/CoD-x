#include "TITLES/T7/includes.hpp"

EMBED_TEXT(t7_playlists_txt, "source/data/T7/playlists.txt");

using parse_t = uint64_t (*)(const char*);

static constexpr char OVERRIDE_FILE[] = "playlists.txt";
static constexpr size_t OVERRIDE_MAX = 1024 * 1024;
static constexpr uint64_t RETRY_US = 5ull * 1000 * 1000;
static constexpr int PARSES_MAX = 32;
static constexpr char SETTING_WORD[] = "setdvar";

static uintptr_t g_base = 0;
static char* g_text = nullptr;
static size_t g_length = 0;
static char* g_work = nullptr;
static int g_parses = 0;
static uint64_t g_next = 0;

static bool is_setting(const char* word)
{
    for (size_t i = 0; i < sizeof(SETTING_WORD) - 1; ++i)
    {
        const char c = word[i];

        if ((c >= 'A' && c <= 'Z' ? c + 32 : c) != SETTING_WORD[i])
            return false;
    }

    return word[sizeof(SETTING_WORD) - 1] == ' ' || word[sizeof(SETTING_WORD) - 1] == '\t';
}

static const char* const ALLOWED_SETTINGS[] = { "show_contracts_button", "enable_weapon_contract", "weapon_contract_target_value", "contracts_", "daily_contract_" };

static bool is_allowed(const char* word)
{
    const char* name = word + sizeof(SETTING_WORD) - 1;

    while (*name == ' ' || *name == '\t')
        ++name;

    for (const char* const allowed : ALLOWED_SETTINGS)
    {
        size_t i = 0;

        while (allowed[i] && name[i] == allowed[i])
            ++i;

        if (!allowed[i])
            return true;
    }

    return false;
}

static void quiet_settings(char* text)
{
    for (char* line = text; line && *line;)
    {
        char* word = line;

        while (*word == ' ' || *word == '\t')
            ++word;

        if (is_setting(word) && !is_allowed(word))
        {
            word[0] = '/';
            word[1] = '/';
        }

        line = strchr(line, '\n');

        if (line)
            ++line;
    }
}

static void parse(uint64_t now)
{
    memcpy(g_work, g_text, g_length + 1);

    *(uint8_t*)(g_base + t7_addr::playlists::Playlists_source) = 1;
    ((parse_t)(g_base + t7_addr::playlists::Playlists_Parse))(g_work);
    *(uint8_t*)(g_base + t7_addr::playlists::Playlists_source) = 0;
    *(uint8_t*)(g_base + t7_addr::playlists::Playlists_fetched) = 1;

    ++g_parses;
    g_next = now + RETRY_US;
}

bool t7_playlists_install()
{
    char path[128];
    size_t length = 0;
    char* text = nullptr;

    if (sandbox_title_file(OVERRIDE_FILE, path, sizeof(path)))
        text = (char*)file_read_all(path, OVERRIDE_MAX, &length);

    if (text && length)
    {
        log_info("playlists", "Loading playlists from '%s'", path);
    }
    else
    {
        codx_free(text);
        length = strlen(t7_playlists_txt);
        text = (char*)codx_malloc(length + 1);

        if (!text)
        {
            log_error("playlists", "Out of memory for the playlists.");
            return false;
        }

        memcpy(text, t7_playlists_txt, length + 1);
    }

    quiet_settings(text);

    g_work = (char*)codx_malloc(length + 1);

    if (!g_work)
    {
        codx_free(text);
        log_error("playlists", "Out of memory for the playlists.");
        return false;
    }

    g_text = text;
    g_length = length;
    g_base = (uintptr_t)get_base_address();

    return true;
}

void t7_playlists_frame()
{
    if (!g_base || *(const uint8_t*)(g_base + t7_addr::playlists::Playlists_fetched))
        return;

    const uint64_t now = sceKernelGetProcessTime();

    if (g_parses && now < g_next)
        return;

    if (g_parses >= PARSES_MAX)
        return;

    parse(now);
}
