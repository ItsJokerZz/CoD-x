#include "includes.hpp"
#include "SHARED/game/engine.hpp"
#include "SHARED/input/keys.hpp"
#include "SHARED/console/binds.hpp"

static constexpr size_t PLAYER_BINDS = 300;
static constexpr size_t BIND_SIZE = 12;
static constexpr int COMMAND_MAX = 1024;
static constexpr int FRAMES_BETWEEN_POLLS = 60;
static constexpr int FRAMES_AFTER_LOAD = 300;
static constexpr char BINDS_HEADER[] = "unbindall\n";

static bool g_loaded = false;
static int g_wait = 0;
static int g_frames = 0;
static std::string* g_saved = nullptr;

static bool build_text(std::string& out)
{
    const uintptr_t base = (uintptr_t)get_base_address();
    const uintptr_t players = iw_player_keys(base);

    if (!players || !readable(players + PLAYER_BINDS, (size_t)IW_KEY_COUNT * BIND_SIZE))
        return false;

    if (!iw_keys_ready())
        return false;

    const uintptr_t commands = base + g_iw->bindCommands;

    out = g_iw->binds_keep_defaults ? "" : BINDS_HEADER;

    for (int key = 0; key < IW_KEY_COUNT; ++key)
    {
        const int32_t command = *(const int32_t*)(players + PLAYER_BINDS + (size_t)key * BIND_SIZE);

        if (command <= 0 || command >= COMMAND_MAX || !readable(commands + (size_t)command * sizeof(uintptr_t), sizeof(uintptr_t)))
            continue;

        const char* const text = *(const char* const*)(commands + (size_t)command * sizeof(uintptr_t));

        if (!text || !readable((uintptr_t)text, 1) || !text[0])
            continue;

        char name[32];

        iw_key_name(key, name, sizeof(name));

        out += std::string("bind ") + name + " \"" + text + "\"\n";
    }

    for (int part = 0; part < iw_keys_parts(); ++part)
    {
        char name[32];

        iw_keys_dvar(part, name, sizeof(name));
        out += std::string("set ") + name + " \"" + iw_keys_part(part) + "\"\n";
    }

    return true;
}

void iw_binds_load()
{
    char path[256];

    g_loaded = true;
    g_wait = 0;

    if (iw_user_file(IW_BINDS_FILE, path, sizeof(path)))
        console_config_load(path);
}

void iw_binds_frame()
{
    if (!g_loaded || console_pending())
        return;

    if (g_wait < FRAMES_AFTER_LOAD)
    {
        ++g_wait;
        return;
    }

    if (++g_frames < FRAMES_BETWEEN_POLLS)
        return;

    g_frames = 0;

    std::string text;

    if (!build_text(text) || (g_saved && text == *g_saved))
        return;

    char path[256];

    if (!iw_user_file(IW_BINDS_FILE, path, sizeof(path)))
        return;

    if (!file_write(path, text.data(), text.size()))
        return;

    if (!g_saved)
        g_saved = new std::string;

    *g_saved = text;
}
