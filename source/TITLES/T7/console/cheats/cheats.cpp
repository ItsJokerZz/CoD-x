#include "TITLES/T7/includes.hpp"
#include "TITLES/T7/console/command_shared.hpp"

namespace t7_cmd
{
using dvar_reset_t = void (*)(uintptr_t, uint32_t);

static constexpr char CHEATED_DVAR[] = "codx_cheated";
static constexpr uint32_t DVAR_CHEAT_FLAG = 0x100;
static constexpr uint32_t DVAR_READ_ONLY_FLAG = 0x20;
static constexpr uint32_t DVAR_WRITE_PROTECTED_FLAG = 0x80;
static constexpr int TYPED_CHEAT_MAX = 256;
static const size_t VALUE_SLOTS[] = { T7_DVAR_CURRENT, T7_DVAR_LATCHED, T7_DVAR_RESET };
static const uintptr_t DVAR_GLOBALS[] = { t7_addr::console::sv_cheats, t7_addr::console::dvar_cheats };

static constexpr char TEXT_CHEATS_OFF[] = "Cheats are not enabled on this server.";
static constexpr char TEXT_MUST_BE_ALIVE[] = "You must be alive to use this command.";

volatile bool g_cheats = false;
volatile bool g_cheat_used = false;
volatile bool g_reset_cheat_dvars = false;

static bool g_cheats_kept = false;
static char g_cheat_map[64] = "";
static bool g_cheated = false;
static bool g_hosted_match = false;
static uintptr_t g_typed_cheat[TYPED_CHEAT_MAX] = {};
static int g_typed_cheat_count = 0;

int force_cheats(uint32_t value)
{
    int changed = -1;

    for (const uintptr_t global : DVAR_GLOBALS)
    {
        uint8_t* dvar = dvar_at(global);

        if (!dvar)
            continue;

        if (changed < 0)
            changed = 0;

        for (const size_t slot : VALUE_SLOTS)
        {
            uint32_t* word = (uint32_t*)(dvar + slot);

            if (*word != value)
            {
                *word = value;
                ++changed;
            }
        }
    }

    return changed;
}

bool cheats_on()
{
    if (g_cheats)
        return true;

    const uint8_t* const dvar = dvar_at(t7_addr::console::sv_cheats);

    return dvar && *(const uint32_t*)(dvar + T7_DVAR_CURRENT) != 0;
}

bool cheated_now()
{
    return g_cheated && server_running();
}

bool cheated_match()
{
    if (!server_running())
    {
        g_cheated = false;
        g_cheat_used = false;
        g_cheat_map[0] = 0;
        return false;
    }

    const uintptr_t dvar = t7_dvar_find("mapname");
    const char* const map = dvar ? t7_dvar_string(dvar) : nullptr;

    if (map && strncmp(map, g_cheat_map, sizeof(g_cheat_map) - 1))
    {
        snprintf(g_cheat_map, sizeof(g_cheat_map), "%s", map);
        g_cheated = false;
        g_cheat_used = false;
    }

    if (g_cheat_used && !g_cheated)
    {
        g_cheated = true;
        log_info("cheats", "Cheats were used on %s, stats and XP are not saved until the next map.", g_cheat_map);
    }

    return g_cheated;
}

bool cheats_ok(const char* tag, int* entity, uintptr_t* client)
{
    if (!hosting(tag))
        return false;

    const int number = command_player();

    if (!cheats_on())
    {
        game_message(number, tag, TEXT_CHEATS_OFF);
        return false;
    }

    const uintptr_t found = entity_client(number);

    if (!found || number >= CLIENT_SLOTS)
    {
        log_info(tag, "Player %d is not in the match.", number + 1);
        return false;
    }

    if (*health_of(number) <= 0)
    {
        game_message(number, tag, TEXT_MUST_BE_ALIVE);
        return false;
    }

    *entity = number;
    *client = found;
    g_cheat_used = true;
    return true;
}

void reset_cheat_dvars()
{
    if (!g_reset_cheat_dvars)
        return;

    g_reset_cheat_dvars = false;

    if (cheats_on())
        return;

    for (int i = 0; i < g_typed_cheat_count; ++i)
    {
        const uintptr_t dvar = g_typed_cheat[i];

        if (*(const uint32_t*)(dvar + T7_DVAR_FLAGS) & DVAR_CHEAT_FLAG)
            ((dvar_reset_t)game_offset(t7_addr::console::Dvar_Reset))(dvar, 0);
    }

    g_typed_cheat_count = 0;
}

bool cheat_refused(const char* command)
{
    console_args_t args;

    if (!command || !console_tokenize(command, &args) || args.argc < 2)
        return false;

    const char* const verb = args.argv[0];
    int target = console_set_target(args);

    if (!target && (str_equals_nocase(verb, "toggle") || str_equals_nocase(verb, "togglep")))
        target = 1;

    const char* const name = console_arg(args, target);
    const uintptr_t dvar = name[0] ? t7_dvar_find(name) : 0;

    if (!dvar)
        return false;

    const uint32_t flags = *(const uint32_t*)(dvar + T7_DVAR_FLAGS);
    const char* reason = nullptr;

    if (flags & DVAR_WRITE_PROTECTED_FLAG)
        reason = "is write protected";
    else if (flags & DVAR_READ_ONLY_FLAG)
        reason = "is read only";
    else if ((flags & DVAR_CHEAT_FLAG) && !cheats_on())
        reason = "is cheat protected";

    if (!reason)
        return false;

    log_error("dvar", "%s %s", name, reason);
    return true;
}

void note_typed_dvar(const char* name)
{
    const uintptr_t dvar = name && name[0] ? t7_dvar_find(name) : 0;

    if (!dvar || !(*(const uint32_t*)(dvar + T7_DVAR_FLAGS) & DVAR_CHEAT_FLAG))
        return;

    for (int i = 0; i < g_typed_cheat_count; ++i)
        if (g_typed_cheat[i] == dvar)
            return;

    if (g_typed_cheat_count < TYPED_CHEAT_MAX)
        g_typed_cheat[g_typed_cheat_count++] = dvar;
}

bool on_frontend()
{
    const uintptr_t map = game_offset(t7_addr::client::currentMap);

    return readable(map, sizeof(FRONTEND_MAP)) && !strcmp((const char*)map, FRONTEND_MAP);
}

void match_exit_tick()
{
    const bool frontend = on_frontend();

    if (!frontend)
    {
        g_hosted_match = true;
        return;
    }

    if (!g_hosted_match)
        return;

    g_hosted_match = false;

    if ((g_cheats || cheats_on()) && !g_cheats_kept)
    {
        g_cheats = false;
        force_cheats(0);
        log_info("cheats", "%s is 0", CHEATS_NAME);
    }
}

static void save_cheats(bool on)
{
    char path[256];
    char line[32];

    snprintf(line, sizeof(line), "%s %d", CHEATS_NAME, on ? 1 : 0);

    if (!t7_user_config(path, sizeof(path)) || !console_config_set_in(path, CHEATS_NAME, line))
        log_warning("cheats", "%s could not be saved to config.cfg.", CHEATS_NAME);
}

void set_cheats(bool on)
{
    g_cheats = on;
    g_cheats_kept = on;
    save_cheats(on);
    force_cheats(on ? 1 : 0);
    log_info("cheats", "%s is %d", CHEATS_NAME, on ? 1 : 0);
}

void publish_cheated()
{
    static int s_published = -1;
    const int cheated = cheated_match() ? 1 : 0;

    if (cheated == s_published)
        return;

    s_published = cheated;
    t7_dvar_set(CHEATED_DVAR, cheated ? "1" : "0");
}
}
