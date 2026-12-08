#include "TITLES/IW6/includes.hpp"

static constexpr size_t PLAYER_BINDS = 300;
static constexpr size_t BIND_SIZE = 12;
static constexpr int COMMAND_MAX = 1024;
static constexpr size_t TEXT_MAX = 8192;
static constexpr int FRAMES_BETWEEN_POLLS = 60;
static constexpr int FRAMES_AFTER_LOAD = 300;
static constexpr char BINDS_HEADER[] = "unbindall\n";
static constexpr char KBM_LINE[] = "set codx_kbm_binds \"%s\"\n";

static bool g_loaded = false;
static int g_wait = 0;
static int g_frames = 0;
static char g_text[TEXT_MAX];
static char g_saved[TEXT_MAX];
static bool g_saved_valid = false;

static bool build_text()
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uintptr_t players = *(const uintptr_t*)(base + iw6_addr::console::playerKeys);

    if (!players || !readable(players + PLAYER_BINDS, (size_t)IW6_KEY_COUNT * BIND_SIZE))
        return false;

    const uintptr_t commands = base + iw6_addr::console::bindCommands;
    size_t used = snprintf(g_text, sizeof(g_text), "%s", BINDS_HEADER);

    for (int key = 0; key < IW6_KEY_COUNT; ++key)
    {
        const int32_t command = *(const int32_t*)(players + PLAYER_BINDS + (size_t)key * BIND_SIZE);

        if (command <= 0 || command >= COMMAND_MAX || !readable(commands + (size_t)command * sizeof(uintptr_t), sizeof(uintptr_t)))
            continue;

        const char* const text = *(const char* const*)(commands + (size_t)command * sizeof(uintptr_t));

        if (!text || !readable((uintptr_t)text, 1) || !text[0])
            continue;

        char name[32];

        iw6_key_name(key, name, sizeof(name));

        const int written = snprintf(g_text + used, sizeof(g_text) - used, "bind %s \"%s\"\n", name, text);

        if (written < 0 || (size_t)written >= sizeof(g_text) - used)
            return false;

        used += (size_t)written;
    }

    const char* const kbm = iw6_keys_text();

    if (!kbm)
        return false;

    const int written = snprintf(g_text + used, sizeof(g_text) - used, KBM_LINE, kbm);

    return written >= 0 && (size_t)written < sizeof(g_text) - used;
}

void iw6_binds_load()
{
    char path[256];
    int queued = 0;

    g_loaded = true;
    g_wait = 0;

    if (!iw6_user_file(IW6_BINDS_FILE, path, sizeof(path)))
        return;

    if (console_config_load(path, &queued))
        printf("[binds] %d bind command(s) queued from %s\n", queued, IW6_BINDS_FILE);
}

void iw6_binds_frame()
{
    if (!g_loaded)
        return;

    if (g_wait < FRAMES_AFTER_LOAD)
    {
        ++g_wait;
        return;
    }

    if (++g_frames < FRAMES_BETWEEN_POLLS)
        return;

    g_frames = 0;

    if (!build_text() || (g_saved_valid && !strcmp(g_text, g_saved)))
        return;

    char path[256];

    if (!iw6_user_file(IW6_BINDS_FILE, path, sizeof(path)))
        return;

    if (file_write(path, g_text, strlen(g_text)))
    {
        printf("[binds] %s %s\n", g_saved_valid ? "binds changed, saved to" : "binds written to", IW6_BINDS_FILE);
        str_copy(g_saved, sizeof(g_saved), g_text);
        g_saved_valid = true;
    }
}
