#include "TITLES/IW6/includes.hpp"

using cbuf_add_text_t = void (*)(int client, const char* text);
using register_bool_t = uintptr_t (*)(const char* name, uint8_t value, uint32_t flags);

struct toggle_t
{
    const char* name;
    const char* dvar;
};

static const toggle_t TOGGLES[IW6_UNLOCK_COUNT] = {
    { "purchases", "cg_unlockall_purchases" },
    { "weapons_mp", "cg_unlockall_weapons_mp" },
    { "attachments_mp", "cg_unlockall_attachments_mp" },
    { "camos_mp", "cg_unlockall_camos_mp" },
    { "reticles_mp", "cg_unlockall_reticles_mp" },
    { "killstreaks_mp", "cg_unlockall_killstreaks_mp" },
    { "perks_mp", "cg_unlockall_perks_mp" },
    { "class_slots_mp", "cg_unlockall_class_slots_mp" },
    { "items_mp", "cg_unlockall_items_mp" },
    { "challenges_mp", "cg_unlockall_challenges_mp" },
    { "upgrades_alien", "cg_unlockall_upgrades_alien" },
    { "abilities_alien", "cg_unlockall_abilities_alien" },
};

struct dlc_dvar_t
{
    const char*  name;
    const char*  value;
    iw6_unlock_t toggle;
};

static const dlc_dvar_t DLC_DVARS[] = {
    { "xblive_privatematch_solo", "1", IW6_UNLOCK_COUNT },
    { "party_minplayers", "1", IW6_UNLOCK_COUNT },
    { "sv_checkMinPlayers", "0", IW6_UNLOCK_COUNT },
    { "extinction_map_selection_enabled", "1", IW6_UNLOCK_COUNT },
    { "extendedLoadoutsEnable", "1", IW6_UNLOCK_COUNT },
    { "igs_announcer", "4095", IW6_UNLOCK_COUNT },
    { "igs_swp", "1", IW6_UNLOCK_COUNT },
    { "igs_shp", "1", IW6_UNLOCK_COUNT },
    { "igs_svp", "1", IW6_UNLOCK_COUNT },
    { "igs_sve", "1", IW6_UNLOCK_COUNT },
    { "igs_svs", "1", IW6_UNLOCK_COUNT },
    { "igs_svr", "1", IW6_UNLOCK_COUNT },
    { "igs_swap", "1", IW6_UNLOCK_COUNT },
    { "igs_fo", "1", IW6_UNLOCK_COUNT },
    { "igs_td", "1", IW6_UNLOCK_COUNT },
    { "igs_sripper", "1", IW6_UNLOCK_COUNT },
    { "igs_smappacks", "1", IW6_UNLOCK_COUNT },
    { "igs_sosp", "1", IW6_UNLOCK_COUNT },
    { "igs_s1", "1", IW6_UNLOCK_COUNT },
    { "igs_crossgame", "1", IW6_UNLOCK_COUNT },
};

static constexpr int DLC_COUNT = (int)(sizeof(DLC_DVARS) / sizeof(DLC_DVARS[0]));
static constexpr int DLC_GIVE_UP_FRAMES = 600;
static constexpr int USERS = 4;
static constexpr size_t ELITE_STRIDE = 7148;
static constexpr size_t ELITE_CLAN_LEVEL = 0x2B8;
static constexpr int32_t ELITE_LEVEL = 25;
static constexpr char UNLOCK_NAMES[] = "unlock: purchases, weapons_mp, attachments_mp, camos_mp, reticles_mp, killstreaks_mp, perks_mp, class_slots_mp, items_mp, challenges_mp, upgrades_alien, abilities_alien";
static constexpr char REQUEST_PREFIX[] = "codx_unlock_set_";
static constexpr int REQUEST_FRAMES = 15;

static uintptr_t g_dvars[IW6_UNLOCK_COUNT] = {};
static volatile bool g_ready = false;
static bool g_dlc_set[DLC_COUNT] = {};
static int g_dlc_frames = 0;
static bool g_dlc_reported = false;
static int g_request_frames = 0;

static uintptr_t base()
{
    return (uintptr_t)get_base_address();
}

bool iw6_unlock_ready()
{
    return g_ready;
}

bool iw6_unlock_on(iw6_unlock_t toggle)
{
    const uintptr_t dvar = toggle >= 0 && toggle < IW6_UNLOCK_COUNT ? g_dvars[toggle] : 0;

    return dvar && *(const uint8_t*)(dvar + IW6_DVAR_CURRENT) != 0;
}

static void register_toggles()
{
    if (g_ready || !iw6_console_ready())
        return;

    const register_bool_t register_bool = (register_bool_t)(base() + iw6_addr::console::Dvar_RegisterBool);

    for (int i = 0; i < IW6_UNLOCK_COUNT; ++i)
        if (!g_dvars[i])
            g_dvars[i] = iw6_dvar_find(TOGGLES[i].dvar) ? iw6_dvar_find(TOGGLES[i].dvar) : register_bool(TOGGLES[i].dvar, 0, 0);

    __sync_synchronize();
    g_ready = true;
}

static void report(const bool* states)
{
    char text[512];
    int length = snprintf(text, sizeof(text), "unlock:");

    for (int i = 0; i < IW6_UNLOCK_COUNT && length > 0 && (size_t)length < sizeof(text); ++i)
        length += snprintf(text + length, sizeof(text) - (size_t)length, " %s %s%s", TOGGLES[i].name, states[i] ? "on" : "off", i + 1 < IW6_UNLOCK_COUNT ? "," : "");

    printf("[unlock] %s\n", text);
    overlay_add_line(text);
}

static void current_states(bool* states)
{
    for (int i = 0; i < IW6_UNLOCK_COUNT; ++i)
        states[i] = iw6_unlock_on((iw6_unlock_t)i);
}

static void apply(const bool* states)
{
    const cbuf_add_text_t add_text = (cbuf_add_text_t)(base() + iw6_addr::console::Cbuf_AddText);
    char path[256];
    const bool saved_path = iw6_user_config(path, sizeof(path));
    const char* keys[IW6_UNLOCK_COUNT];
    const char* lines[IW6_UNLOCK_COUNT];
    char texts[IW6_UNLOCK_COUNT][64];

    for (int i = 0; i < IW6_UNLOCK_COUNT; ++i)
    {
        snprintf(texts[i], sizeof(texts[i]), "%s %d", TOGGLES[i].dvar, states[i] ? 1 : 0);
        keys[i] = TOGGLES[i].dvar;
        lines[i] = texts[i];

        char command[80];

        snprintf(command, sizeof(command), "%s\n", texts[i]);
        add_text(0, command);

        if (states[i])
            for (int d = 0; d < DLC_COUNT; ++d)
                if (DLC_DVARS[d].toggle == i)
                    g_dlc_set[d] = false;
    }

    g_dlc_frames = 0;
    g_dlc_reported = false;

    if (!saved_path || !console_config_set_many_in(path, keys, lines, IW6_UNLOCK_COUNT))
        printf("[unlock] the toggles could not be saved to the player's config.cfg\n");

    report(states);
}

static bool usable()
{
    if (g_ready)
        return true;

    console_error("unlock", "the game is still starting, try again in a moment");
    return false;
}

static void unlockall_command(const console_args_t& args)
{
    if (!usable())
        return;

    const char* const value = console_arg(args, 1);
    const bool on = !value[0] || parse_bool_or(value, true);
    bool states[IW6_UNLOCK_COUNT];

    for (int i = 0; i < IW6_UNLOCK_COUNT; ++i)
        states[i] = on;

    apply(states);
}

static void unlock_command(const console_args_t& args)
{
    if (!usable())
        return;

    const char* const name = console_arg(args, 1);
    bool states[IW6_UNLOCK_COUNT];

    current_states(states);

    if (!name[0])
    {
        report(states);
        return;
    }

    for (int i = 0; i < IW6_UNLOCK_COUNT; ++i)
    {
        if (strcasecmp(name, TOGGLES[i].name))
            continue;

        const char* const value = console_arg(args, 2);

        states[i] = value[0] ? parse_bool_or(value, states[i]) : !states[i];
        apply(states);
        return;
    }

    overlay_add_line(UNLOCK_NAMES);
}

static void dlc_frame()
{
    if (g_dlc_reported)
        return;

    const cbuf_add_text_t add_text = (cbuf_add_text_t)(base() + iw6_addr::console::Cbuf_AddText);
    int wanted = 0;
    int set = 0;

    for (int i = 0; i < DLC_COUNT; ++i)
    {
        if (DLC_DVARS[i].toggle != IW6_UNLOCK_COUNT && !iw6_unlock_on(DLC_DVARS[i].toggle))
            continue;

        ++wanted;

        if (!g_dlc_set[i] && iw6_dvar_find(DLC_DVARS[i].name))
        {
            char line[96];

            snprintf(line, sizeof(line), "%s %s\n", DLC_DVARS[i].name, DLC_DVARS[i].value);
            add_text(0, line);
            g_dlc_set[i] = true;
        }

        set += g_dlc_set[i] ? 1 : 0;
    }

    if (!wanted || (set < wanted && ++g_dlc_frames < DLC_GIVE_UP_FRAMES))
        return;

    g_dlc_reported = true;
    printf("[unlock] %d of %d DLC and private match dvar(s) (DLC always, the rest per toggle) are set\n", set, wanted);
}

static void elite_frame()
{
    const uintptr_t elite = base() + iw6_addr::content::eliteUsers;

    for (int user = 0; user < USERS; ++user)
    {
        int32_t* const level = (int32_t*)(elite + ELITE_STRIDE * (uintptr_t)user + ELITE_CLAN_LEVEL);

        if (*level < ELITE_LEVEL)
            *level = ELITE_LEVEL;
    }
}

static void request_frame()
{
    if (++g_request_frames < REQUEST_FRAMES)
        return;

    g_request_frames = 0;

    const cbuf_add_text_t add_text = (cbuf_add_text_t)(base() + iw6_addr::console::Cbuf_AddText);
    bool states[IW6_UNLOCK_COUNT];
    bool changed = false;

    current_states(states);

    for (int i = 0; i < IW6_UNLOCK_COUNT; ++i)
    {
        char name[64];
        char value[8];

        snprintf(name, sizeof(name), "%s%s", REQUEST_PREFIX, TOGGLES[i].name);

        const uintptr_t dvar = iw6_dvar_find(name);

        if (!dvar || !iw6_dvar_text(dvar, IW6_DVAR_CURRENT, value, sizeof(value)) || (strcmp(value, "1") && strcmp(value, "0")))
            continue;

        char command[96];

        snprintf(command, sizeof(command), "set %s -1\n", name);
        add_text(0, command);

        const bool on = value[0] == '1';

        if (states[i] == on)
            continue;

        states[i] = on;
        changed = true;
        printf("[unlock] %s is now %s (from the STATS menu)\n", TOGGLES[i].name, on ? "on" : "off");
    }

    if (changed)
        apply(states);
}

void iw6_unlock_install()
{
    console_command("unlockall", unlockall_command);
    console_command("unlock", unlock_command);
}

static constexpr char MAP_EXTRA_ROW_DVAR[] = "accessToSubscriberContent";
static constexpr char MAP_DLC_LIST_DVAR[] = "ui_showDLCMaps";

static constexpr size_t ARENA_NAME_OFFSET = 13876;
static constexpr size_t ARENA_STRIDE = 4508;
static constexpr size_t ARENA_PACK_OFFSET = 2680;
static constexpr int ARENAS_MAX = 128;

static int32_t g_arena_packs[ARENAS_MAX] = {};
static bool g_arenas_merged = false;

static int32_t* arena_pack(int index)
{
    return (int32_t*)(base() + iw6_addr::arena::ui_arenaInfos + ARENA_NAME_OFFSET + ARENA_STRIDE * (size_t)index + ARENA_PACK_OFFSET);
}

static int arena_count()
{
    const int count = *(const int*)(base() + iw6_addr::arena::ui_numArenas);

    return count < 0 ? 0 : count > ARENAS_MAX ? ARENAS_MAX : count;
}

static void merge_arenas(bool merge)
{
    const int count = arena_count();

    if (merge)
    {
        for (int i = 0; i < count; ++i)
        {
            int32_t* const pack = arena_pack(i);

            if (*pack)
            {
                g_arena_packs[i] = *pack;
                *pack = 0;
            }
        }

        g_arenas_merged = true;
        return;
    }

    if (!g_arenas_merged)
        return;

    for (int i = 0; i < count; ++i)
    {
        if (g_arena_packs[i] && !*arena_pack(i))
            *arena_pack(i) = g_arena_packs[i];

        g_arena_packs[i] = 0;
    }

    g_arenas_merged = false;
}

static void map_list_frame()
{
    static uintptr_t extra_row = 0;
    static uintptr_t dlc_list = 0;

    if (!extra_row)
        extra_row = iw6_dvar_find(MAP_EXTRA_ROW_DVAR);

    if (!dlc_list)
        dlc_list = iw6_dvar_find(MAP_DLC_LIST_DVAR);

    if (!extra_row || !dlc_list)
        return;

    const bool aliens = *(const volatile uint8_t*)(base() + iw6_addr::net::aliensMode) != 0;

    merge_arenas(aliens);

    if (aliens)
    {
        *(uint8_t*)(dlc_list + IW6_DVAR_CURRENT) = 0;
        *(uint8_t*)(extra_row + IW6_DVAR_CURRENT) = 0;
        return;
    }

    *(uint8_t*)(extra_row + IW6_DVAR_CURRENT) = *(const uint8_t*)(dlc_list + IW6_DVAR_CURRENT) ? 0 : 1;
}

void iw6_unlock_frame()
{
    register_toggles();

    if (!g_ready)
        return;

    request_frame();
    dlc_frame();
    elite_frame();
    map_list_frame();
}
